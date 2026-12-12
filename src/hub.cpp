#include "hub.h"

#include <HTTPClient.h>
#include <M5Cardputer.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <ctype.h>
#include <mbedtls/sha256.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

#include "flasher.h"
#include "fw_file.h"
#include "help_ui.h"
#include "hub_security.h"
#include "hub_ui.h"
#include "inspector_fonts.h"
#include "search_ui.h"
#include "sdcard.h"
#include "system_time.h"
#include "ui.h"
#include "ui_presentation.h"
#include "wifi_ui.h"

namespace hub {

static constexpr const char *CATALOG_URL = "https://thefirmwarehub.com/catalog.json";
static constexpr const char *INDEX_PATH = "/fm1/hub_index.dat";
static constexpr const char *WIFI_PATH = "/fm1/wifi.txt";
static constexpr uint32_t INDEX_MAGIC = 0x48554232;  // "HUB2"
static constexpr int MAX_ENTRIES = 256;
static constexpr int MAX_RAM_ENTRIES = 60;

enum ChipCompat : uint8_t { CHIP_OLD = 0, CHIP_NEW = 1, CHIP_ANY = 2 };

struct __attribute__((packed)) HubEntry {
    char name[32];
    char author[36];
    char version[24];
    char pkg[88];
    char sha256[65];
    char kind[16];
    char what[220];
    uint32_t size;
    uint16_t stars;
    uint8_t chip;
};

struct IndexHeader {
    uint32_t magic;
    uint32_t count;
};

enum CatId : uint8_t {
    CAT_ALL = 0,
    CAT_SYNTH = 1,
    CAT_GROOVE = 2,
    CAT_DRUMS = 3,
    CAT_TRACKER = 4,
    CAT_OTHER = 5,
    CAT_COUNT = 6,
};

// In-memory catalog cache (used ONLY when no SD card is inserted)
static HubEntry *ram_entries = nullptr;
static int ram_count = 0;
static HubEntry selected_download_entry;
static bool selected_download_entry_valid = false;
static bool sntp_configured = false;

// Filtered view indices for the active category
static uint16_t view_idx[MAX_ENTRIES];
static int total_entries = 0;
static int view_count = 0;
static int cat_counts[CAT_COUNT];
static bool filter_new_only = true;
static char search_q[24] = "";

static void free_ram_buf() {
    if (ram_entries) {
        free(ram_entries);
        ram_entries = nullptr;
    }
    ram_count = 0;
}

static bool ensure_ram_buf() {
    if (!ram_entries) {
        ram_entries = (HubEntry *)calloc(MAX_RAM_ENTRIES, sizeof(HubEntry));
    }
    return ram_entries != nullptr;
}

static void wifi_off() {
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
}

static void log_https_error(const char *operation, int http_code,
                            WiFiClientSecure &client, HTTPClient &http) {
    char ssl_error[128] = {};
    const int ssl_code = client.lastError(ssl_error, sizeof(ssl_error));
    const unsigned long free_heap = ESP.getFreeHeap();
    const unsigned long largest_block = ESP.getMaxAllocHeap();

    ulog("%s failed: HTTP %d (%s)", operation, http_code,
         http.errorToString(http_code).c_str());
    if (ssl_code || ssl_error[0]) ulog("SSL %d: %s", ssl_code, ssl_error);
    ulog("Memory: %lu free, %lu largest", free_heap, largest_block);
    Serial.printf("[HUB] %s HTTP=%d SSL=%d (%s) Heap=%lu MaxBlock=%lu\n",
                  operation, http_code, ssl_code, ssl_error,
                  free_heap, largest_block);
}

static void report_https_failure(const char *operation, int http_code,
                                 WiFiClientSecure &client, HTTPClient &http) {
    char ssl_error[128] = {};
    const int ssl_code = client.lastError(ssl_error, sizeof(ssl_error));
    log_https_error(operation, http_code, client, http);
    if (hub_security::certificate_error(ssl_code, ssl_error)) {
        ulog("Unable to verify Firmware Hub.");
        ulog("Download cancelled.");
    } else if (hub_security::memory_error(http_code, ssl_error)) {
        ulog("Not enough memory for a secure connection.");
        ulog("Download cancelled.");
    } else {
        ulog("Unable to connect to Firmware Hub.");
        ulog("Please check your Wi-Fi connection.");
    }
}

static bool ensure_network_time() {
    if (!sntp_configured) {
        configTime(0, 0, "time.cloudflare.com", "time.google.com", "pool.ntp.org");
        sntp_configured = true;
    }
    if (!system_time::synchronization_required(time(nullptr))) return true;

    ui::clear_log();
    ui::console("Setting Network Time", ui::CYAN);
    ulog("Contacting network time servers...");
    ui::status("Please wait   ESC: cancel");
    const uint32_t started = millis();
    while (system_time::synchronization_required(time(nullptr))) {
        if (system_time::sync_timed_out(millis() - started)) {
            ulog("Unable to set network time.");
            ulog("Please check your Wi-Fi connection.");
            return false;
        }
        if (ui::read_key() == 27) {
            ulog("Network time cancelled.");
            return false;
        }
        delay(50);
    }
    backup_metadata::DateTime utc = system_time::current_utc();
    ulog("Network time set: %04d-%02d-%02d %02d:%02d UTC",
         utc.year, utc.month, utc.day, utc.hour, utc.minute);
    return true;
}

static void configure_secure_http(HTTPClient &http) {
    http.useHTTP10(true);
    http.setReuse(false);
    http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    http.setRedirectLimit(0);
    http.setConnectTimeout(25000);
    http.setTimeout(25000);
}

static int authenticated_get(WiFiClientSecure &client, HTTPClient &http,
                             const char *initial_url) {
    if (!hub_security::allowed_https_url(initial_url)) {
        ulog("Blocked non-Hub or non-HTTPS download URL.");
        return HTTPC_ERROR_NO_HTTP_SERVER;
    }
    char url[192];
    snprintf(url, sizeof url, "%s", initial_url);
    for (uint8_t redirects = 0;; ++redirects) {
        configure_secure_http(http);
        if (!http.begin(client, url)) return HTTPC_ERROR_NO_HTTP_SERVER;
        const int code = http.GET();
        if (!hub_security::redirect_status(code)) return code;
        if (redirects >= hub_security::MAX_REDIRECTS) {
            ulog("Firmware Hub redirect limit exceeded.");
            return code;
        }
        const String location = http.getLocation();
        char next_url[sizeof url];
        if (!hub_security::redirect_url(location.c_str(), next_url, sizeof next_url)) {
            ulog("Blocked unsafe Firmware Hub redirect.");
            return code;
        }
        ulog("Following authenticated HTTPS redirect.");
        http.end();
        snprintf(url, sizeof url, "%s", next_url);
    }
}

static int read_ascii_key(bool *is_enter = nullptr, bool *is_bs = nullptr,
                          bool *is_esc = nullptr, bool *is_clear = nullptr) {
    if (is_enter) *is_enter = false;
    if (is_bs) *is_bs = false;
    if (is_esc) *is_esc = false;
    if (is_clear) *is_clear = false;
    if (ui::g0_pressed()) {
        if (is_enter) *is_enter = true;
        return '\n';
    }
    M5Cardputer.update();
    auto &kb = M5Cardputer.Keyboard;
    if (!kb.isChange() || !kb.isPressed()) return 0;
    auto st = kb.keysState();
    if (st.enter) {
        if (is_enter) *is_enter = true;
        return '\n';
    }
    if (st.del) {
        if (st.fn && is_clear) *is_clear = true;
        if (is_bs) *is_bs = true;
        return 8;
    }
    if (!st.word.empty()) {
        char c = st.word[0];
        if (c == '`') {
            if (is_esc) *is_esc = true;
            return 27;
        }
        return (unsigned char)c;
    }
    return 0;
}

static bool prompt_text(const char *title, const char *subtitle, const char *submit_label,
                        char *out, size_t maxlen, bool mask) {
    search_ui::State state = search_ui::initial_state(out, maxlen);
    auto redraw = [&]() {
        lcd.startWrite();
        lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
        ui_present::instrument_header(title, mask ? "SECURE" :
                                      (strcmp(submit_label, "SEARCH") == 0 ? "SEARCH" : "EDIT"));
        ui_present::fitted_text(inspector_fonts::Barlow15, 8, 27, 224, subtitle,
                                ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);
        lcd.fillRoundRect(6, 51, 228, 31, 2, ui_present::COLOR_INSTRUMENT_SELECTED);
        lcd.drawRoundRect(6, 51, 228, 31, 2, ui_present::COLOR_PALE_TEAL);
        char shown[64];
        if (mask) {
            wifi_ui::mask_password(state.length, shown, sizeof shown);
        } else {
            ui_type::ellipsize(inspector_fonts::BarlowMedium18, out, 214, shown, sizeof shown);
        }
        char visible[64];
        ui_type::ellipsize(inspector_fonts::BarlowMedium18, shown, 210, visible, sizeof visible);
        ui_present::fitted_text(inspector_fonts::BarlowMedium18, 12, 55, 210, visible,
                                ui_present::COLOR_SELECTED_TEXT, ui_present::COLOR_INSTRUMENT_SELECTED);
        int cursor_x = 12 + ui_type::text_width(inspector_fonts::BarlowMedium18, visible);
        if (cursor_x > 222) cursor_x = 222;
        lcd.drawFastVLine(cursor_x, 57, 18, ui_present::COLOR_DARK_ORANGE);
        ui_present::fitted_text(inspector_fonts::Barlow15, 8, 87, 224,
                                "Fn+DEL clears the whole field",
                                ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);
        char submit[32];
        snprintf(submit, sizeof submit, "ENTER %s", submit_label);
        ui_present::instrument_input_bar("ESC BACK", submit);
        lcd.endWrite();
    };
    redraw();
    ui::wait_released();
    for (;;) {
        bool ent = false, bs = false, esc = false, clear = false;
        int c = read_ascii_key(&ent, &bs, &esc, &clear);
        if (!c) {
            delay(15);
            continue;
        }
        const search_ui::Effect effect = search_ui::apply_key(&state, c, ent, bs, esc, clear);
        if (effect == search_ui::EFFECT_CANCEL) {
            ui::wait_released();
            return false;
        }
        if (effect == search_ui::EFFECT_ACCEPT) {
            ui::wait_released();
            return true;
        }
        if (effect == search_ui::EFFECT_REDRAW) redraw();
    }
}

static bool load_wifi_creds(char *ssid, size_t slen, char *pass, size_t plen) {
    Preferences prefs;
    if (prefs.begin("fm1hub", true)) {
        String s = prefs.getString("ssid", "");
        String p = prefs.getString("pass", "");
        prefs.end();
        if (!s.isEmpty()) {
            snprintf(ssid, slen, "%s", s.c_str());
            snprintf(pass, plen, "%s", p.c_str());
            return true;
        }
    }
    if (!sd_ready() || !SD.exists(WIFI_PATH)) return false;
    File f = SD.open(WIFI_PATH, FILE_READ);
    if (!f) return false;
    String s = f.readStringUntil('\n');
    String p = f.readStringUntil('\n');
    f.close();
    s.trim();
    p.trim();
    if (s.isEmpty()) return false;
    snprintf(ssid, slen, "%s", s.c_str());
    snprintf(pass, plen, "%s", p.c_str());
    return true;
}

static void save_wifi_creds(const char *ssid, const char *pass) {
    Preferences prefs;
    if (prefs.begin("fm1hub", false)) {
        prefs.putString("ssid", ssid);
        prefs.putString("pass", pass);
        prefs.end();
    }
    if (sd_ready()) {
        File f = SD.open(WIFI_PATH, FILE_WRITE);
        if (f) {
            f.printf("%s\n%s\n", ssid, pass);
            f.close();
        }
    }
}

static bool connect_wifi_with(const char *ssid, const char *pass, bool *want_scan = nullptr) {
    if (want_scan) *want_scan = false;
    ui::clear_log();
    ulog("Connecting to: %s", ssid);
    auto draw_status = [&](const char *title, const char *message, const char *state,
                           const contextual_ui::Actions &actions) {
        lcd.startWrite();
        lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
        ui_present::instrument_header(title, state);
        ui_present::instrument_body_line(42, message);
        ui_present::fitted_text(inspector_fonts::Barlow15, 8, 69, 224, ssid,
                                ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);
        ui_present::instrument_action_bar(actions);
        lcd.endWrite();
    };
    static const contextual_ui::Actions CONNECT_ACTIONS{"BACK", "OTHER", nullptr};
    draw_status("Wi-Fi", "Connecting to Wi-Fi...", "CONNECTING", CONNECT_ACTIONS);
    WiFi.mode(WIFI_STA);
    if (strcasecmp(ssid, "office2") == 0) {
        IPAddress ip(192, 168, 5, 218);
        IPAddress gw(192, 168, 5, 3);
        IPAddress mask(255, 255, 255, 0);
        WiFi.config(ip, gw, mask, gw, gw);
        ulog("Static IP: 192.168.5.218");
        ulog("GW & DNS:  192.168.5.3");
    } else {
        WiFi.config(INADDR_NONE, INADDR_NONE, INADDR_NONE);
    }
    delay(50);
    WiFi.begin(ssid, pass);
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED) {
        if (millis() - t0 > 15000) {
            ulog("Wi-Fi connection timed out.");
            wifi_off();
            static const contextual_ui::Actions NO_ACTIONS{};
            draw_status("Wi-Fi", "Unable to connect.", "FAILED", NO_ACTIONS);
            lcd.startWrite();
            ui_present::fitted_text(inspector_fonts::Barlow15, 8, 88, 224,
                                    "Check the password and try again.",
                                    ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);
            lcd.endWrite();
            delay(900);
            return false;
        }
        int k = ui::read_key();
        if (k == 27 || k == '4') {
            ulog("Cancelled.");
            wifi_off();
            return false;
        }
        if (k == 'w' || k == '5') {
            if (want_scan) *want_scan = true;
            WiFi.disconnect();
            return false;
        }
        delay(100);
    }
    ulog("Connected! IP: %s", WiFi.localIP().toString().c_str());
    ulog("GW: %s  DNS: %s", WiFi.gatewayIP().toString().c_str(), WiFi.dnsIP(0).toString().c_str());
    static const contextual_ui::Actions NO_ACTIONS{};
    draw_status("Wi-Fi", "Wi-Fi connected.", "CONNECTED", NO_ACTIONS);
    delay(600);
    return true;
}

static bool wifi_setup_ui() {
    auto enter_manual = []() {
        char ssid[64] = "", pass[64] = "";
        if (!prompt_text("Wi-Fi Network", "Enter 2.4 GHz network name", "NEXT",
                         ssid, sizeof ssid, false)) return false;
        if (!prompt_text("Wi-Fi Password", ssid, "CONNECT",
                         pass, sizeof pass, true)) return false;
        if (!connect_wifi_with(ssid, pass)) return false;
        save_wifi_creds(ssid, pass);
        return true;
    };

    for (;;) {
        ui::clear_log();
        ulog("Scanning 2.4 GHz networks...");
        lcd.startWrite();
        lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
        ui_present::instrument_header("Wi-Fi Settings", "SCANNING");
        ui_present::instrument_body_line(43, "Scanning for networks...");
        ui_present::fitted_text(inspector_fonts::Barlow15, 8, 70, 224,
                                "2.4 GHz networks", ui_present::COLOR_PALE_TEAL,
                                ui_present::COLOR_DARK_TEAL);
        ui_present::instrument_action_bar({});
        lcd.endWrite();
        WiFi.mode(WIFI_STA);
        delay(100);
        const int scanned = WiFi.scanNetworks(false, false, false, 300);
        if (scanned <= 0) {
            ulog("No 2.4 GHz networks detected.");
            auto draw_empty = []() {
                lcd.startWrite();
                lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
                ui_present::instrument_header("Wi-Fi Settings", "NO NETWORKS");
                ui_present::instrument_body_line(36, "No networks found.");
                ui_present::fitted_text(inspector_fonts::Barlow15, 8, 63, 224,
                                        "T: enter a network name manually",
                                        ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);
                ui_present::instrument_action_bar({"BACK", "RESCAN", nullptr});
                lcd.endWrite();
            };
            draw_empty();
            ui::wait_released();
            for (;;) {
                const wifi_ui::Input input = wifi_ui::map_key(ui::read_key());
                if (input == wifi_ui::INPUT_BACK) {
                    wifi_off();
                    return false;
                }
                if (input == wifi_ui::INPUT_RESCAN || input == wifi_ui::INPUT_SELECT) break;
                if (input == wifi_ui::INPUT_MANUAL) {
                    if (enter_manual()) return true;
                    draw_empty();
                    ui::wait_released();
                }
                delay(15);
            }
            continue;
        }

        const int count = scanned > 24 ? 24 : scanned;
        wifi_ui::ListState state;
        auto draw = [&]() {
            lcd.startWrite();
            lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
            ui_present::instrument_header("Select Wi-Fi", "2.4 GHz");
            ui_present::fitted_text(inspector_fonts::Barlow15, 8, 23, 224,
                                    "T: manual network entry", ui_present::COLOR_PALE_TEAL,
                                    ui_present::COLOR_DARK_TEAL);
            for (int row = 0; row < wifi_ui::VISIBLE_ROWS && state.first_visible + row < count; ++row) {
                const int index = state.first_visible + row;
                const int y = wifi_ui::LIST_Y + row * (wifi_ui::ROW_HEIGHT + wifi_ui::ROW_GAP);
                String ssid = WiFi.SSID(index);
                if (ssid.isEmpty()) ssid = "<Hidden network>";
                char meta[20];
                wifi_ui::format_network_meta(WiFi.RSSI(index),
                                             WiFi.encryptionType(index) == WIFI_AUTH_OPEN,
                                             meta, sizeof meta);
                const bool selected = index == state.selection;
                ui_present::list_row(5, y, 230, wifi_ui::ROW_HEIGHT, ssid.c_str(), selected,
                                     ui_present::ICON_NONE, meta);
                if (!selected) lcd.drawFastHLine(10, y + wifi_ui::ROW_HEIGHT - 1, 220,
                                                ui_present::COLOR_TEAL_DIVIDER);
            }
            if (wifi_ui::has_above(state)) {
                lcd.fillTriangle(237, 33, 233, 38, 239, 38, ui_present::COLOR_PALE_ORANGE);
            }
            if (wifi_ui::has_below(state, count)) {
                lcd.fillTriangle(237, 104, 233, 99, 239, 99, ui_present::COLOR_PALE_ORANGE);
            }
            ui_present::instrument_action_bar({"BACK", "RESCAN", "SELECT"});
            lcd.endWrite();
        };
        draw();
        ui::wait_released();

        bool rescan = false;
        while (!rescan) {
            const int key = ui::read_key();
            if (!key) {
                delay(15);
                continue;
            }
            const wifi_ui::Input input = wifi_ui::map_key(key);
            if (input == wifi_ui::INPUT_BACK) {
                WiFi.scanDelete();
                wifi_off();
                return false;
            }
            if (input == wifi_ui::INPUT_RESCAN) {
                WiFi.scanDelete();
                rescan = true;
            } else if (input == wifi_ui::INPUT_UP && wifi_ui::move(&state, count, -1)) {
                draw();
            } else if (input == wifi_ui::INPUT_DOWN && wifi_ui::move(&state, count, 1)) {
                draw();
            } else if (input == wifi_ui::INPUT_MANUAL) {
                WiFi.scanDelete();
                if (enter_manual()) return true;
                rescan = true;
            } else if (input == wifi_ui::INPUT_SELECT) {
                char ssid[64] = "", pass[64] = "";
                snprintf(ssid, sizeof ssid, "%s", WiFi.SSID(state.selection).c_str());
                const bool open_network = WiFi.encryptionType(state.selection) == WIFI_AUTH_OPEN;
                WiFi.scanDelete();
                if (!open_network &&
                    !prompt_text("Wi-Fi Password", ssid, "CONNECT", pass, sizeof pass, true)) {
                    rescan = true;
                    continue;
                }
                if (connect_wifi_with(ssid, pass)) {
                    save_wifi_creds(ssid, pass);
                    return true;
                }
                rescan = true;
            }
        }
    }
}

static bool ensure_wifi() {
    if (WiFi.status() == WL_CONNECTED) return true;
    char ssid[64] = "", pass[64] = "";
    if (load_wifi_creds(ssid, sizeof(ssid), pass, sizeof(pass))) {
        bool want_scan = false;
        if (connect_wifi_with(ssid, pass, &want_scan)) return true;
    }
    return wifi_setup_ui();
}

static bool ensure_secure_network() {
    return ensure_wifi() && ensure_network_time();
}

// Extracts `"key": "val"` from a single line of pretty-printed catalog.json,
// cleaning simple JSON escapes (\u2014 -> '-', etc.) for Font0 ASCII display.
static bool parse_json_str(const char *line, const char *key, char *out, size_t maxlen) {
    char pat[32];
    snprintf(pat, sizeof(pat), "\"%s\": \"", key);
    const char *p = strstr(line, pat);
    if (!p) return false;
    p += strlen(pat);
    size_t i = 0;
    while (*p && *p != '"' && i + 1 < maxlen) {
        if (*p == '\\' && p[1]) {
            p++;
            if (*p == 'u' && p[1] && p[2] && p[3] && p[4]) {
                char hex[5] = {p[1], p[2], p[3], p[4], 0};
                unsigned long cp = strtoul(hex, nullptr, 16);
                p += 5;
                if (cp == 0x2013 || cp == 0x2014) out[i++] = '-';
                else if (cp == 0x2018 || cp == 0x2019) out[i++] = '\'';
                else if (cp == 0x201C || cp == 0x201D) out[i++] = '"';
                else if (cp == 0x00FC || cp == 0x00FB) out[i++] = 'u';
                else if (cp == 0x00E9 || cp == 0x00E8) out[i++] = 'e';
                else if (cp >= 32 && cp < 127) out[i++] = (char)cp;
                continue;
            }
        }
        unsigned char c = (unsigned char)*p++;
        out[i++] = (c >= 32 && c < 127) ? (char)c : ' ';
    }
    out[i] = 0;
    return true;
}

static bool parse_json_u32(const char *line, const char *key, uint32_t *out) {
    char pat[32];
    snprintf(pat, sizeof(pat), "\"%s\": ", key);
    const char *p = strstr(line, pat);
    if (!p) return false;
    p += strlen(pat);
    if (!isdigit((unsigned char)*p)) return false;
    *out = (uint32_t)strtoul(p, nullptr, 10);
    return true;
}

static CatId kind_to_cat(const char *kind) {
    if (strcasecmp(kind, "synth") == 0) return CAT_SYNTH;
    if (strcasecmp(kind, "groove") == 0) return CAT_GROOVE;
    if (strcasecmp(kind, "drums") == 0) return CAT_DRUMS;
    if (strcasecmp(kind, "tracker") == 0) return CAT_TRACKER;
    return CAT_OTHER;  // chords, other, dev
}

static bool fetch_catalog() {
    bool use_sd = sd_ready();
    // The no-SD catalogue cache is 60 packed HubEntry records (29,280 bytes).
    // Do not retain or allocate it until after TLS has secured its contiguous
    // handshake memory. Package downloads follow the same rule below.
    free_ram_buf();
    if (!ensure_secure_network()) return false;

    ui::clear_log();
    ui::console("Updating Hub", ui::CYAN);
    ulog("Source: thefirmwarehub.com");
    ulog("GW: %s DNS: %s", WiFi.gatewayIP().toString().c_str(), WiFi.dnsIP(0).toString().c_str());
    IPAddress host_ip;
    int dns_rc = Network.hostByName("thefirmwarehub.com", host_ip);
    ulog("Host IP: %s (dns=%d)", host_ip.toString().c_str(), dns_rc);
    ulog("Fetching catalog.json...");

    WiFiClientSecure client;
    client.useBuiltinCACertBundle();
    client.setTimeout(25000);
    client.setHandshakeTimeout(20);
    HTTPClient http;
    int code = authenticated_get(client, http, CATALOG_URL);
    if (code != HTTP_CODE_OK) {
        report_https_failure("Catalog GET", code, client, http);
        http.end();
        ui::status("Any key: continue");
        ui::wait_released();
        while (!ui::read_key()) delay(20);
        return false;
    }
    if (!use_sd && !ensure_ram_buf()) {
        ulog("Not enough memory for the no-SD catalog cache.");
        http.end();
        return false;
    }

    File idx;
    bool has_sd_idx = false;
    if (use_sd) {
        idx = SD.open(INDEX_PATH, FILE_WRITE);
        if (idx) {
            IndexHeader hdr{INDEX_MAGIC, 0};
            idx.write((const uint8_t *)&hdr, sizeof(hdr));
            has_sd_idx = true;
        }
    }

    int parsed_count = 0;
    ram_count = 0;
    WiFiClient *stream = http.getStreamPtr();
    int total_len = http.getSize();
    int bytes_read = 0;

    bool in_firmwares = false;
    bool done_firmwares = false;
    bool in_entry = false;
    bool in_kind_arr = false;
    HubEntry cur{};
    char line[1024];
    uint8_t net_buf[1024];
    size_t lpos = 0;

    auto process_line = [&](const char *ln) {
        if (done_firmwares) return;
        if (!in_firmwares) {
            if (strstr(ln, "\"firmwares\": [")) in_firmwares = true;
            return;
        }
        if (strncmp(ln, " ],", 3) == 0 || strcmp(ln, " ]") == 0) {
            in_firmwares = false;
            done_firmwares = true;
            return;
        }
        if (strcmp(ln, "  {") == 0) {
            memset(&cur, 0, sizeof(cur));
            in_entry = true;
            in_kind_arr = false;
            return;
        }
        if (strcmp(ln, "  },") == 0 || strcmp(ln, "  }") == 0) {
            if (in_entry && cur.pkg[0] && parsed_count < MAX_ENTRIES) {
                parsed_count++;
                if (has_sd_idx) {
                    idx.write((const uint8_t *)&cur, sizeof(cur));
                } else if (ram_entries && ram_count < MAX_RAM_ENTRIES) {
                    ram_entries[ram_count++] = cur;
                }
            }
            in_entry = false;
            in_kind_arr = false;
            return;
        }
        if (!in_entry) return;
        if (in_kind_arr) {
            if (strncmp(ln, "   ]", 4) == 0) {
                in_kind_arr = false;
            } else if (!cur.kind[0]) {
                const char *q1 = strchr(ln, '"');
                if (q1) {
                    q1++;
                    const char *q2 = strchr(q1, '"');
                    if (q2 && q2 > q1) {
                        size_t len = (size_t)(q2 - q1);
                        if (len >= sizeof(cur.kind)) len = sizeof(cur.kind) - 1;
                        memcpy(cur.kind, q1, len);
                        cur.kind[len] = 0;
                    }
                }
            }
            return;
        }
        if (strncmp(ln, "   \"kind\": [", 12) == 0) {
            in_kind_arr = true;
            return;
        }
        if (strncmp(ln, "   \"", 4) == 0) {
            parse_json_str(ln, "name", cur.name, sizeof(cur.name));
            parse_json_str(ln, "author", cur.author, sizeof(cur.author));
            parse_json_str(ln, "version", cur.version, sizeof(cur.version));
            parse_json_str(ln, "pkg", cur.pkg, sizeof(cur.pkg));
            parse_json_str(ln, "sha256", cur.sha256, sizeof(cur.sha256));
            parse_json_str(ln, "kind", cur.kind, sizeof(cur.kind));
            parse_json_str(ln, "what", cur.what, sizeof(cur.what));
            uint32_t v = 0;
            if (parse_json_u32(ln, "size", &v)) cur.size = v;
            if (parse_json_u32(ln, "stars", &v)) cur.stars = (uint16_t)(v > 65535 ? 65535 : v);
            char chip_s[16];
            if (parse_json_str(ln, "chip", chip_s, sizeof(chip_s))) {
                if (strcmp(chip_s, "new") == 0) cur.chip = CHIP_NEW;
                else if (strcmp(chip_s, "any") == 0) cur.chip = CHIP_ANY;
                else cur.chip = CHIP_OLD;
            }
        }
    };

    uint32_t last_ui = 0;
    uint32_t last_data = millis();
    while (!done_firmwares && (http.connected() || stream->available() > 0) &&
           (total_len <= 0 || bytes_read < total_len)) {
        int avail = stream->available();
        if (avail <= 0) {
            if (millis() - last_data > 15000) break;
            delay(5);
            continue;
        }
        last_data = millis();
        int n = stream->read(net_buf, sizeof(net_buf));
        if (n <= 0) {
            delay(2);
            continue;
        }
        bytes_read += n;
        for (int i = 0; i < n; i++) {
            char c = (char)net_buf[i];
            if (c == '\n') {
                line[lpos] = 0;
                process_line(line);
                lpos = 0;
                if (done_firmwares) break;
            } else if (c != '\r' && lpos + 1 < sizeof(line)) {
                line[lpos++] = c;
            }
        }
        if (millis() - last_ui > 250) {
            last_ui = millis();
            ui::status("Parsed %d fw (%d KB)", parsed_count, bytes_read / 1024);
        }
    }
    if (!done_firmwares && lpos > 0) {
        line[lpos] = 0;
        process_line(line);
    }

    if (has_sd_idx) {
        IndexHeader hdr{INDEX_MAGIC, (uint32_t)parsed_count};
        idx.seek(0);
        idx.write((const uint8_t *)&hdr, sizeof(hdr));
        idx.close();
    }
    http.end();

    ulog("Indexed %d firmwares!", parsed_count);
    return parsed_count > 0;
}

static bool ci_contains(const char *hay, const char *needle) {
    if (!needle[0]) return true;
    size_t nl = strlen(needle);
    for (size_t i = 0; hay[i]; i++) {
        size_t j = 0;
        while (j < nl && hay[i + j] && tolower((unsigned char)hay[i + j]) == tolower((unsigned char)needle[j])) j++;
        if (j == nl) return true;
    }
    return false;
}

static bool entry_matches(const HubEntry &e, CatId cat) {
    if (filter_new_only && e.chip == CHIP_OLD) return false;
    if (cat != CAT_ALL && kind_to_cat(e.kind) != cat) return false;
    if (search_q[0] && !ci_contains(e.name, search_q) && !ci_contains(e.author, search_q) &&
        !ci_contains(e.kind, search_q) && !ci_contains(e.what, search_q)) {
        return false;
    }
    return true;
}

static void rebuild_view(CatId cat) {
    total_entries = 0;
    view_count = 0;
    memset(cat_counts, 0, sizeof(cat_counts));

    auto tally = [&](const HubEntry &e, int idx) {
        if (filter_new_only && e.chip == CHIP_OLD) return;
        if (search_q[0] && !ci_contains(e.name, search_q) && !ci_contains(e.author, search_q) &&
            !ci_contains(e.kind, search_q) && !ci_contains(e.what, search_q)) {
            return;
        }
        cat_counts[CAT_ALL]++;
        cat_counts[kind_to_cat(e.kind)]++;
        if (cat == CAT_ALL || kind_to_cat(e.kind) == cat) {
            if (view_count < MAX_ENTRIES) view_idx[view_count++] = (uint16_t)idx;
        }
    };

    if (sd_ready() && SD.exists(INDEX_PATH)) {
        free_ram_buf();
        File idx = SD.open(INDEX_PATH, FILE_READ);
        if (!idx) return;
        IndexHeader hdr{};
        if (idx.read((uint8_t *)&hdr, sizeof(hdr)) == sizeof(hdr) && hdr.magic == INDEX_MAGIC) {
            total_entries = hdr.count > MAX_ENTRIES ? MAX_ENTRIES : (int)hdr.count;
            for (int i = 0; i < total_entries; i++) {
                HubEntry e;
                if (idx.read((uint8_t *)&e, sizeof(e)) != sizeof(e)) break;
                tally(e, i);
            }
        }
        idx.close();
        return;
    }
    if (!ram_entries) return;
    total_entries = ram_count;
    for (int i = 0; i < total_entries; i++) {
        tally(ram_entries[i], i);
    }
}

static bool read_entry(int raw_idx, HubEntry *out) {
    if (sd_ready() && SD.exists(INDEX_PATH)) {
        File idx = SD.open(INDEX_PATH, FILE_READ);
        if (!idx) return false;
        uint32_t off = sizeof(IndexHeader) + (uint32_t)raw_idx * sizeof(HubEntry);
        bool ok = idx.seek(off) && idx.read((uint8_t *)out, sizeof(HubEntry)) == sizeof(HubEntry);
        idx.close();
        return ok;
    }
    if (!ram_entries || raw_idx < 0 || raw_idx >= ram_count) return false;
    *out = ram_entries[raw_idx];
    return true;
}

bool lookup_package_identity(const char *sha256, backup_metadata::Identity *identity) {
    if (identity) *identity = backup_metadata::Identity{};
    if (!identity || !sha256 || strlen(sha256) != 64) return false;
    if (sd_ready() && SD.exists(INDEX_PATH)) {
        File idx = SD.open(INDEX_PATH, FILE_READ);
        IndexHeader header{};
        if (!idx || idx.read(reinterpret_cast<uint8_t *>(&header), sizeof header) != sizeof header ||
            header.magic != INDEX_MAGIC || header.count > MAX_ENTRIES) {
            if (idx) idx.close();
            return false;
        }
        for (uint32_t i = 0; i < header.count; ++i) {
            HubEntry entry{};
            if (idx.read(reinterpret_cast<uint8_t *>(&entry), sizeof entry) != sizeof entry) break;
            if (strcasecmp(entry.sha256, sha256) != 0) continue;
            identity->known = entry.name[0] != 0;
            identity->version_known = entry.version[0] != 0;
            snprintf(identity->name, sizeof identity->name, "%s", entry.name);
            snprintf(identity->version, sizeof identity->version, "%s", entry.version);
            idx.close();
            return identity->known;
        }
        idx.close();
    }
    for (int i = 0; ram_entries && i < ram_count; ++i) {
        if (strcasecmp(ram_entries[i].sha256, sha256) != 0) continue;
        identity->known = ram_entries[i].name[0] != 0;
        identity->version_known = ram_entries[i].version[0] != 0;
        snprintf(identity->name, sizeof identity->name, "%s", ram_entries[i].name);
        snprintf(identity->version, sizeof identity->version, "%s", ram_entries[i].version);
        return identity->known;
    }
    if (selected_download_entry_valid &&
        strcasecmp(selected_download_entry.sha256, sha256) == 0) {
        identity->known = selected_download_entry.name[0] != 0;
        identity->version_known = selected_download_entry.version[0] != 0;
        snprintf(identity->name, sizeof identity->name, "%s", selected_download_entry.name);
        snprintf(identity->version, sizeof identity->version, "%s", selected_download_entry.version);
        return identity->known;
    }
    return false;
}

static void draw_category_menu(int sel) {
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    char title[64];
    hub_ui::format_hub_title(search_q, title, sizeof title);
    ui_present::instrument_header(title, filter_new_only ? "NEW" : "ALL");

    for (int i = 0; i < CAT_COUNT; i++) {
        int col = i % 3;
        int row = i / 3;
        int x = hub_ui::CATEGORY_TILE_X + col * (hub_ui::CATEGORY_TILE_WIDTH + hub_ui::CATEGORY_TILE_X_GAP);
        int y = hub_ui::CATEGORY_TILE_Y + row * (hub_ui::CATEGORY_TILE_HEIGHT + hub_ui::CATEGORY_TILE_Y_GAP);
        char count[8];
        snprintf(count, sizeof count, "%d", cat_counts[i]);
        ui_present::instrument_tile(x, y, hub_ui::CATEGORY_TILE_WIDTH, hub_ui::CATEGORY_TILE_HEIGHT,
                                    hub_ui::category_name(i), count, i == sel);
    }

    ui_present::instrument_action_bar(hub_ui::actions(hub_ui::CONTEXT_CATEGORIES));
    lcd.endWrite();
}

static void draw_options_menu(const hub_ui::OptionsState &state) {
    const bool search_active = search_q[0] != 0;
    const uint8_t item_count = hub_ui::options_item_count(search_active);
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    ui_present::instrument_header("Hub Options", filter_new_only ? "NEW" : "ALL");
    for (uint8_t row = 0; row < hub_ui::OPTIONS_VISIBLE_ROWS; ++row) {
        const uint8_t item = state.first_visible + row;
        if (item >= item_count) break;
        const int y = hub_ui::BROWSER_LIST_Y +
                      row * (hub_ui::BROWSER_ROW_HEIGHT + hub_ui::BROWSER_ROW_GAP);
        const bool selected = item == state.selection;
        ui_present::list_row(5, y, 230, hub_ui::BROWSER_ROW_HEIGHT,
                             hub_ui::option_label(item, filter_new_only, search_active), selected);
        if (!selected) lcd.drawFastHLine(10, y + hub_ui::BROWSER_ROW_HEIGHT - 1, 220,
                                        ui_present::COLOR_TEAL_DIVIDER);
    }
    if (hub_ui::options_has_above(state)) {
        lcd.fillTriangle(237, 28, 233, 33, 239, 33, ui_present::COLOR_PALE_ORANGE);
    }
    if (hub_ui::options_has_below(state, search_active)) {
        lcd.fillTriangle(237, 104, 233, 99, 239, 99, ui_present::COLOR_PALE_ORANGE);
    }
    ui_present::instrument_action_bar(hub_ui::actions(hub_ui::CONTEXT_OPTIONS));
    lcd.endWrite();
}

static void update_catalogue(CatId cat) {
    if (fetch_catalog()) rebuild_view(cat);
}

static bool search_firmware(CatId cat) {
    char editing[sizeof search_q];
    snprintf(editing, sizeof editing, "%s", search_q);
    if (!prompt_text("Search Firmware", "Names, authors and descriptions", "SEARCH",
                     editing, sizeof editing, false)) return false;
    hub_ui::commit_search(search_q, sizeof search_q, editing, true);
    rebuild_view(cat);
    return true;
}

static void clear_search(CatId cat) {
    hub_ui::clear_search(search_q, sizeof search_q);
    rebuild_view(cat);
}

static void toggle_firmware_filter(CatId cat) {
    filter_new_only = !filter_new_only;
    rebuild_view(cat);
}

static void configure_hub_wifi(CatId cat) {
    if (wifi_setup_ui() && fetch_catalog()) rebuild_view(cat);
}

static void show_options(CatId cat) {
    bool search_active = search_q[0] != 0;
    hub_ui::OptionsState state = hub_ui::initial_options_state(search_active);
    draw_options_menu(state);
    ui::wait_released();
    for (;;) {
        const int key = ui::read_key();
        if (!key) {
            delay(15);
            continue;
        }
        hub_ui::OptionAction action = hub_ui::OPTION_ACTION_NONE;
        const hub_ui::OptionEffect effect = hub_ui::options_transition(
            &state, hub_ui::map_key(hub_ui::CONTEXT_OPTIONS, key), search_active, &action);
        if (effect == hub_ui::OPTION_EFFECT_BACK) {
            ui::wait_released();
            return;
        }
        if (effect == hub_ui::OPTION_EFFECT_REDRAW) {
            draw_options_menu(state);
            continue;
        }
        if (effect != hub_ui::OPTION_EFFECT_SELECT) continue;
        if (action == hub_ui::OPTION_ACTION_UPDATE_CATALOGUE) {
            update_catalogue(cat);
        } else if (action == hub_ui::OPTION_ACTION_SEARCH_FIRMWARE) {
            search_firmware(cat);
        } else if (action == hub_ui::OPTION_ACTION_CLEAR_SEARCH) {
            clear_search(cat);
        } else if (action == hub_ui::OPTION_ACTION_EDIT_SEARCH) {
            search_firmware(cat);
        } else if (action == hub_ui::OPTION_ACTION_TOGGLE_FILTER) {
            toggle_firmware_filter(cat);
        } else if (action == hub_ui::OPTION_ACTION_WIFI_SETTINGS) {
            configure_hub_wifi(cat);
        } else if (action == hub_ui::OPTION_ACTION_HELP) {
            help_ui::run(hub_ui::help_topic(hub_ui::CONTEXT_CATEGORIES));
        }
        search_active = search_q[0] != 0;
        state = hub_ui::initial_options_state(search_active, state.selection);
        draw_options_menu(state);
        ui::wait_released();
    }
}

static void draw_fw_browser(CatId cat, const hub_ui::ListState &state) {
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    char status[24];
    if (view_count > 0) {
        snprintf(status, sizeof status, "%s %u/%d", filter_new_only ? "NEW" : "ALL",
                 static_cast<unsigned>(state.selection + 1), view_count);
    } else {
        snprintf(status, sizeof status, "%s 0/0", filter_new_only ? "NEW" : "ALL");
    }
    char title[64];
    if (search_q[0]) hub_ui::format_hub_title(search_q, title, sizeof title);
    else snprintf(title, sizeof title, "%s", hub_ui::category_name(cat));
    ui_present::instrument_header(title, status);

    if (view_count == 0) {
        ui_present::instrument_body_line(38,
            total_entries == 0 ? "No catalog loaded." : "No matching firmwares.");
        ui_present::instrument_body_line(64, "U updates; C changes filter.", ui_present::COLOR_PALE_TEAL);
        ui_present::instrument_action_bar(hub_ui::actions(hub_ui::CONTEXT_BROWSER));
        lcd.endWrite();
        return;
    }

    File idx;
    bool use_sd = sd_ready() && SD.exists(INDEX_PATH);
    if (use_sd) idx = SD.open(INDEX_PATH, FILE_READ);

    for (int i = 0; i < hub_ui::BROWSER_VISIBLE_ROWS && state.first_visible + i < view_count; i++) {
        HubEntry e{};
        int raw = view_idx[state.first_visible + i];
        if (use_sd && idx) {
            uint32_t off = sizeof(IndexHeader) + (uint32_t)raw * sizeof(HubEntry);
            idx.seek(off);
            idx.read((uint8_t *)&e, sizeof(e));
        } else if (ram_entries && raw < ram_count) {
            e = ram_entries[raw];
        }
        const int y = hub_ui::BROWSER_LIST_Y + i * (hub_ui::BROWSER_ROW_HEIGHT + hub_ui::BROWSER_ROW_GAP);
        const bool active = state.first_visible + i == state.selection;
        ui_present::list_row(5, y, 230, hub_ui::BROWSER_ROW_HEIGHT, e.name, active,
                             ui_present::ICON_NONE, hub_ui::human_kind(e.kind));
        if (!active) lcd.drawFastHLine(10, y + hub_ui::BROWSER_ROW_HEIGHT - 1, 220,
                                      ui_present::COLOR_TEAL_DIVIDER);
    }
    if (idx) idx.close();

    if (hub_ui::has_above(state)) {
        lcd.fillTriangle(237, 28, 233, 33, 239, 33, ui_present::COLOR_PALE_ORANGE);
    }
    if (hub_ui::has_below(state, view_count)) {
        lcd.fillTriangle(237, 104, 233, 99, 239, 99, ui_present::COLOR_PALE_ORANGE);
    }
    ui_present::instrument_action_bar(hub_ui::actions(hub_ui::CONTEXT_BROWSER));
    lcd.endWrite();
}

static bool download_firmware(const HubEntry &e, char *dst_path, size_t dst_len) {
    while (!sd_ready()) {
        ui::clear_log();
        ui::console("SD Card Needed", ui::ORANGE);
        ulog("Insert a FAT32 microSD card to save");
        ulog("%s (%lu KB).", e.name, (unsigned long)(e.size / 1024));
        ui::status("ENTER: retry SD   ESC: cancel");
        ui::wait_released();
        for (;;) {
            int k = ui::read_key();
            if (k == 27) return false;
            if (k == '\n') break;
            delay(20);
        }
    }
    selected_download_entry = e;
    selected_download_entry_valid = e.name[0] && strlen(e.sha256) == 64;
    free_ram_buf();

    if (!ensure_secure_network()) return false;
    const char *base = strrchr(e.pkg, '/');
    base = base ? base + 1 : e.pkg;
    snprintf(dst_path, dst_len, "/fm1/firmware/%s", base);

    char url[160];
    if (!hub_security::package_url(e.pkg, url, sizeof url)) {
        ulog("Firmware Hub supplied an unsafe package path.");
        ulog("Download cancelled.");
        return false;
    }

    ui::clear_log();
    ui::console("Downloading", ui::CYAN);
    ulog("%s %s", e.name, e.version);
    ulog("By %s", e.author);
    IPAddress host_ip;
    int dns_rc = Network.hostByName("thefirmwarehub.com", host_ip);
    ulog("Host IP: %s (dns=%d)", host_ip.toString().c_str(), dns_rc);

    WiFiClientSecure client;
    client.useBuiltinCACertBundle();
    client.setTimeout(25000);
    client.setHandshakeTimeout(20);
    HTTPClient http;
    int code = authenticated_get(client, http, url);
    if (code < 0) {
        char ssl_error[128] = {};
        const int ssl_code = client.lastError(ssl_error, sizeof ssl_error);
        if (!hub_security::certificate_error(ssl_code, ssl_error) &&
            !hub_security::memory_error(code, ssl_error)) {
            log_https_error("Package GET", code, client, http);
            ulog("Retrying package download...");
            http.end();
            delay(500);
            code = authenticated_get(client, http, url);
        }
    }
    if (code != HTTP_CODE_OK) {
        report_https_failure("Package GET", code, client, http);
        http.end();
        return false;
    }

    int len = http.getSize();
    if (len <= 0 && e.size > 0) len = (int)e.size;

    File out = SD.open(dst_path, FILE_WRITE);
    if (!out) {
        ulog("SD write failed.");
        http.end();
        return false;
    }

    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    mbedtls_sha256_starts(&sha, 0);

    WiFiClient *stream = http.getStreamPtr();
    uint8_t dl_buf[2048];
    int done = 0;
    uint32_t last_data = millis(), last_ui = 0;
    while ((http.connected() || stream->available() > 0) && (len <= 0 || done < len)) {
        int avail = stream->available();
        if (avail <= 0) {
            if (millis() - last_data > 15000) break;
            delay(2);
            continue;
        }
        last_data = millis();
        int n = stream->read(dl_buf, sizeof(dl_buf));
        if (n <= 0) {
            delay(2);
            continue;
        }
        if (out.write(dl_buf, n) != (size_t)n) {
            out.close();
            http.end();
            mbedtls_sha256_free(&sha);
            SD.remove(dst_path);
            ulog("SD disk write error.");
            return false;
        }
        mbedtls_sha256_update(&sha, dl_buf, n);
        done += n;
        if (millis() - last_ui > 200) {
            last_ui = millis();
            int pct = len > 0 ? (done * 100 / len) : 0;
            ui::status("%d%% (%d/%d KB)", pct, done / 1024, len / 1024);
        }
    }
    out.close();
    http.end();

    uint8_t digest[32];
    mbedtls_sha256_finish(&sha, digest);
    mbedtls_sha256_free(&sha);

    char hex[65];
    for (int i = 0; i < 32; i++) snprintf(hex + i * 2, 3, "%02x", digest[i]);
    if (e.sha256[0] && strcasecmp(hex, e.sha256) != 0) {
        SD.remove(dst_path);
        ulog("SHA-256 mismatch (%d/%d B)!", done, len);
        return false;
    }

    ulog("Download & SHA-256 OK!");
    return true;
}

static void show_detail(const HubEntry &e) {
    uint16_t desc_scroll = 0;
    const char *desc = e.what[0] ? e.what : "Open-source FM-1 firmware from thefirmwarehub.com.";
    static constexpr int DESC_WIDTH = 216;
    static constexpr int DESC_Y = 65;
    static constexpr uint8_t VISIBLE_DESC_LINES = 2;
    char kind_size[64];
    char stars[12];
    hub_ui::format_metadata(e.kind, e.size, 0, kind_size, sizeof kind_size);
    snprintf(stars, sizeof stars, "%u", static_cast<unsigned>(e.stars));
    const char *chip = e.chip == CHIP_OLD ? "OLD" : (e.chip == CHIP_NEW ? "NEW" : "ANY");
    const uint16_t desc_lines = hub_ui::wrapped_line_count(inspector_fonts::Barlow15, desc, DESC_WIDTH);
    const uint16_t max_scroll = hub_ui::maximum_scroll(desc_lines, VISIBLE_DESC_LINES);

    auto draw_star = [&](int x, int y) {
        lcd.drawLine(x + 4, y, x + 5, y + 3, ui_present::COLOR_WARNING);
        lcd.drawLine(x + 5, y + 3, x + 9, y + 3, ui_present::COLOR_WARNING);
        lcd.drawLine(x + 9, y + 3, x + 6, y + 5, ui_present::COLOR_WARNING);
        lcd.drawLine(x + 6, y + 5, x + 7, y + 9, ui_present::COLOR_WARNING);
        lcd.drawLine(x + 7, y + 9, x + 4, y + 7, ui_present::COLOR_WARNING);
        lcd.drawLine(x + 4, y + 7, x + 1, y + 9, ui_present::COLOR_WARNING);
        lcd.drawLine(x + 1, y + 9, x + 2, y + 5, ui_present::COLOR_WARNING);
        lcd.drawLine(x + 2, y + 5, x, y + 3, ui_present::COLOR_WARNING);
        lcd.drawLine(x, y + 3, x + 3, y + 3, ui_present::COLOR_WARNING);
        lcd.drawLine(x + 3, y + 3, x + 4, y, ui_present::COLOR_WARNING);
    };

    auto draw_detail = [&]() {
        lcd.startWrite();
        lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
        ui_present::instrument_header(e.name, chip);

        char identity[72] = "";
        if (e.version[0] && e.author[0]) snprintf(identity, sizeof identity, "v%s by %s", e.version, e.author);
        else if (e.version[0]) snprintf(identity, sizeof identity, "v%s", e.version);
        else if (e.author[0]) snprintf(identity, sizeof identity, "By %s", e.author);
        ui_present::fitted_text(inspector_fonts::Barlow15, 8, 25, 224, identity,
                                ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);

        if (kind_size[0]) {
            ui_present::fitted_text(inspector_fonts::Barlow15, 8, 43, 150, kind_size,
                                    ui_present::COLOR_PALE_ORANGE, ui_present::COLOR_DARK_TEAL);
        }
        draw_star(177, 47);
        ui_present::text(inspector_fonts::Barlow15, 190, 43, stars, ui_present::COLOR_PALE_TEAL,
                         ui_present::COLOR_DARK_TEAL);
        lcd.drawFastHLine(8, DESC_Y - 3, 224, ui_present::COLOR_TEAL_DIVIDER);

        const ui_type::Rect desc_clip = {8, DESC_Y, DESC_WIDTH,
                                         static_cast<int16_t>(VISIBLE_DESC_LINES * inspector_fonts::Barlow15.line_height)};
        for (uint8_t row = 0; row < VISIBLE_DESC_LINES; row++) {
            char line[hub_ui::WRAP_LINE_CHARS];
            if (!hub_ui::wrapped_line_at(inspector_fonts::Barlow15, desc, DESC_WIDTH, desc_scroll + row,
                                         line, sizeof line)) {
                break;
            }
            ui_present::text(inspector_fonts::Barlow15, 8,
                             DESC_Y + row * inspector_fonts::Barlow15.line_height, line,
                             ui_present::COLOR_PALE_ORANGE, ui_present::COLOR_DARK_TEAL, 0, &desc_clip);
        }
        if (desc_scroll > 0) {
            lcd.fillTriangle(237, DESC_Y + 2, 233, DESC_Y + 7, 239, DESC_Y + 7,
                             ui_present::COLOR_PALE_ORANGE);
        }
        if (desc_scroll < max_scroll) {
            lcd.fillTriangle(237, 104, 233, 99, 239, 99, ui_present::COLOR_PALE_ORANGE);
        }
        ui_present::instrument_action_bar(hub_ui::actions(hub_ui::CONTEXT_DETAIL));
        lcd.endWrite();
    };

    draw_detail();
    ui::wait_released();
    for (;;) {
        int k = ui::read_key();
        if (!k) {
            delay(15);
            continue;
        }
        const hub_ui::Input input = hub_ui::map_key(hub_ui::CONTEXT_DETAIL, k);
        if (input == hub_ui::INPUT_BACK) return;
        if (input == hub_ui::INPUT_HELP) {
            help_ui::run(hub_ui::help_topic(hub_ui::CONTEXT_DETAIL));
            draw_detail();
            continue;
        }
        if (input == hub_ui::INPUT_UP) {
            if (desc_scroll > 0) {
                desc_scroll--;
                draw_detail();
            }
        } else if (input == hub_ui::INPUT_DOWN) {
            if (desc_scroll < max_scroll) {
                desc_scroll++;
                draw_detail();
            }
        } else if (input == hub_ui::INPUT_SELECT) {
            break;
        }
    }

    char path[128];
    if (!download_firmware(e, path, sizeof(path))) {
        ui::status("Any key: back");
        ui::wait_released();
        while (!ui::read_key()) delay(20);
        return;
    }

    // Turn Wi-Fi off before USB Host / flashing to save battery & RAM
    wifi_off();
    // The downloaded FWSC enters the same automatic validation, target check,
    // confirmation and request-driven OTA workflow used by SD selection.
    flasher::flash_path(path, flasher::SOURCE_FIRMWARE_HUB);
}

static void browse_category(CatId cat) {
    rebuild_view(cat);
    hub_ui::ListState state;
    draw_fw_browser(cat, state);
    ui::wait_released();

    for (;;) {
        int k = ui::read_key();
        if (!k) {
            delay(15);
            continue;
        }
        const hub_ui::Input input = hub_ui::map_key(hub_ui::CONTEXT_BROWSER, k);
        if (input == hub_ui::INPUT_BACK) {
            ui::wait_released();
            return;
        }
        if (input == hub_ui::INPUT_HELP) {
            help_ui::run(hub_ui::help_topic(hub_ui::CONTEXT_BROWSER));
            draw_fw_browser(cat, state);
        } else if (input == hub_ui::INPUT_CHIP) {
            toggle_firmware_filter(cat);
            state = hub_ui::ListState{};
            draw_fw_browser(cat, state);
        } else if (input == hub_ui::INPUT_UPDATE) {
            update_catalogue(cat);
            state = hub_ui::ListState{};
            draw_fw_browser(cat, state);
            ui::wait_released();
        } else if (input == hub_ui::INPUT_SEARCH) {
            search_firmware(cat);
            state = hub_ui::ListState{};
            draw_fw_browser(cat, state);
            ui::wait_released();
        } else if (view_count > 0) {
            if (input == hub_ui::INPUT_UP && hub_ui::move_list(&state, view_count, -1)) {
                draw_fw_browser(cat, state);
            } else if (input == hub_ui::INPUT_DOWN && hub_ui::move_list(&state, view_count, 1)) {
                draw_fw_browser(cat, state);
            } else if (input == hub_ui::INPUT_SELECT) {
                static HubEntry e;
                if (read_entry(view_idx[state.selection], &e)) {
                    show_detail(e);
                }
                draw_fw_browser(cat, state);
                ui::wait_released();
            }
        }
    }
}

void run() {
    hub_ui::clear_search(search_q, sizeof search_q);
    rebuild_view(CAT_ALL);

    // Always connect Wi-Fi / fetch catalog on first entry if no cache yet
    if (total_entries == 0) {
        if (fetch_catalog()) {
            rebuild_view(CAT_ALL);
        }
    }

    int cat_sel = 0;
    draw_category_menu(cat_sel);
    ui::wait_released();

    for (;;) {
        int k = ui::read_key();
        if (!k) {
            delay(15);
            continue;
        }
        const hub_ui::Input input = hub_ui::map_key(hub_ui::CONTEXT_CATEGORIES, k);
        if (input == hub_ui::INPUT_BACK) {
            hub_ui::clear_search(search_q, sizeof search_q);
            rebuild_view(CAT_ALL);
            wifi_off();
            ui::wait_released();
            return;
        }
        if (input == hub_ui::INPUT_HELP) {
            help_ui::run(hub_ui::help_topic(hub_ui::CONTEXT_CATEGORIES));
            draw_category_menu(cat_sel);
        } else if (input == hub_ui::INPUT_OPTIONS) {
            show_options((CatId)cat_sel);
            draw_category_menu(cat_sel);
            ui::wait_released();
        } else if (input == hub_ui::INPUT_SEARCH) {
            search_firmware((CatId)cat_sel);
            draw_category_menu(cat_sel);
            ui::wait_released();
        } else if (input == hub_ui::INPUT_LEFT) {
            cat_sel = (cat_sel + CAT_COUNT - 1) % CAT_COUNT;
            draw_category_menu(cat_sel);
        } else if (input == hub_ui::INPUT_RIGHT) {
            cat_sel = (cat_sel + 1) % CAT_COUNT;
            draw_category_menu(cat_sel);
        } else if (input == hub_ui::INPUT_UP) {
            cat_sel = (cat_sel + CAT_COUNT - 3) % CAT_COUNT;
            draw_category_menu(cat_sel);
        } else if (input == hub_ui::INPUT_DOWN) {
            cat_sel = (cat_sel + 3) % CAT_COUNT;
            draw_category_menu(cat_sel);
        } else if (input == hub_ui::INPUT_CHIP) {
            toggle_firmware_filter((CatId)cat_sel);
            draw_category_menu(cat_sel);
        } else if (input == hub_ui::INPUT_UPDATE) {
            update_catalogue((CatId)cat_sel);
            draw_category_menu(cat_sel);
            ui::wait_released();
        } else if (input == hub_ui::INPUT_WIFI) {
            configure_hub_wifi((CatId)cat_sel);
            draw_category_menu(cat_sel);
            ui::wait_released();
        } else if (input == hub_ui::INPUT_SELECT) {
            browse_category((CatId)cat_sel);
            rebuild_view((CatId)cat_sel);
            draw_category_menu(cat_sel);
            ui::wait_released();
        }
    }
}

}  // namespace hub
