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

#include "flasher.h"
#include "fw_file.h"
#include "help_ui.h"
#include "hub_ui.h"
#include "inspector_fonts.h"
#include "sdcard.h"
#include "ui.h"
#include "ui_presentation.h"

namespace hub {

static constexpr const char *HUB_HOST = "https://thefirmwarehub.com";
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

static const uint16_t CAT_COLORS[CAT_COUNT] = {
    ui::CYAN, 0x3E7F, ui::GREEN, ui::ORANGE, 0xF81F, ui::YELLOW,
};

// In-memory catalog cache (used ONLY when no SD card is inserted)
static HubEntry *ram_entries = nullptr;
static int ram_count = 0;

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

static int read_ascii_key(bool *is_enter = nullptr, bool *is_bs = nullptr, bool *is_esc = nullptr) {
    if (is_enter) *is_enter = false;
    if (is_bs) *is_bs = false;
    if (is_esc) *is_esc = false;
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

static bool prompt_text(const char *title, const char *subtitle, char *out, size_t maxlen, bool mask) {
    size_t len = strlen(out);
    auto redraw = [&]() {
        lcd.startWrite();
        lcd.fillScreen(TFT_BLACK);
        lcd.setFont(&fonts::Font0);
        lcd.setTextSize(2);
        lcd.setTextColor(ui::CYAN, TFT_BLACK);
        lcd.setCursor(4, 4);
        lcd.print(title);
        lcd.setTextSize(1);
        lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
        lcd.setCursor(4, 28);
        lcd.print(subtitle);
        lcd.drawRoundRect(4, 48, 232, 24, 4, ui::CYAN);
        lcd.fillRect(6, 50, 228, 20, TFT_BLACK);
        lcd.setTextColor(TFT_WHITE, TFT_BLACK);
        lcd.setCursor(8, 56);
        if (mask) {
            for (size_t i = 0; i < len && i < 35; i++) lcd.print('*');
        } else {
            lcd.print(len > 35 ? out + len - 35 : out);
        }
        lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
        lcd.setCursor(4, 124);
        lcd.print("ENTER confirm  DEL erase  ` cancel");
        lcd.endWrite();
    };
    redraw();
    ui::wait_released();
    for (;;) {
        bool ent = false, bs = false, esc = false;
        int c = read_ascii_key(&ent, &bs, &esc);
        if (!c) {
            delay(15);
            continue;
        }
        if (esc) {
            ui::wait_released();
            return false;
        }
        if (ent) {
            ui::wait_released();
            return true;
        }
        if (bs) {
            if (len > 0) {
                out[--len] = 0;
                redraw();
            }
        } else if (c >= 32 && c < 127 && len + 1 < maxlen) {
            out[len++] = (char)c;
            out[len] = 0;
            redraw();
        }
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
    ui::console("Wi-Fi", ui::CYAN);
    ulog("Connecting to: %s", ssid);
    ui::status("W: pick other SSID   ESC: cancel");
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
            return false;
        }
        int k = ui::read_key();
        if (k == 27) {
            ulog("Cancelled.");
            wifi_off();
            return false;
        }
        if (k == 'w') {
            if (want_scan) *want_scan = true;
            WiFi.disconnect();
            return false;
        }
        delay(100);
    }
    ulog("Connected! IP: %s", WiFi.localIP().toString().c_str());
    ulog("GW: %s  DNS: %s", WiFi.gatewayIP().toString().c_str(), WiFi.dnsIP(0).toString().c_str());
    return true;
}

static bool wifi_setup_ui() {
    for (;;) {
        ui::clear_log();
        ui::console("Scanning Wi-Fi", ui::CYAN);
        ulog("Scanning 2.4 GHz networks...");
        ui::status("Please wait (~2s)...");
        WiFi.mode(WIFI_STA);
        delay(100);
        int n = WiFi.scanNetworks(false, false, false, 300);
        if (n <= 0) {
            ui::clear_log();
            ui::console("No Wi-Fi Found", ui::ORANGE);
            ulog("No 2.4 GHz networks detected.");
            ulog("Press R to rescan, T to type SSID,");
            ulog("or ESC to go back.");
            ui::status("R: rescan   T: type SSID   ESC: back");
            ui::wait_released();
            for (;;) {
                int k = ui::read_key();
                if (k == 27) {
                    wifi_off();
                    return false;
                }
                if (k == 'r' || k == '\n') break;
                if (k == 't') {
                    char ssid[64] = "", pass[64] = "";
                    if (!prompt_text("Wi-Fi SSID", "Enter 2.4GHz SSID:", ssid, sizeof(ssid), false)) {
                        wifi_off();
                        return false;
                    }
                    if (!prompt_text("Wi-Fi Password", ssid, pass, sizeof(pass), true)) {
                        wifi_off();
                        return false;
                    }
                    if (connect_wifi_with(ssid, pass)) {
                        save_wifi_creds(ssid, pass);
                        return true;
                    }
                    break;
                }
                delay(20);
            }
            continue;
        }

        int count = n > 24 ? 24 : n;
        int sel = 0, scroll = 0;
        static constexpr int VISIBLE = 8;
        auto draw = [&]() {
            lcd.startWrite();
            lcd.fillScreen(TFT_BLACK);
            lcd.setFont(&fonts::Font0);
            lcd.setTextSize(2);
            lcd.setTextColor(ui::CYAN, TFT_BLACK);
            lcd.setCursor(4, 2);
            lcd.print("Select Wi-Fi");
            lcd.setTextSize(1);
            for (int i = 0; i < VISIBLE && scroll + i < count; i++) {
                int idx = scroll + i;
                int y = 24 + i * 12;
                if (idx == sel) {
                    lcd.fillRect(0, y - 1, 240, 11, 0x0210);
                    lcd.setTextColor(TFT_WHITE, 0x0210);
                } else {
                    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
                }
                String s = WiFi.SSID(idx);
                if (s.isEmpty()) s = "<Hidden SSID>";
                char line[41];
                snprintf(line, sizeof(line), "%c%-30.30s %4lddB", idx == sel ? '>' : ' ', s.c_str(),
                         (long)WiFi.RSSI(idx));
                lcd.setCursor(2, y);
                lcd.print(line);
            }
            lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
            lcd.setCursor(2, 124);
            lcd.print(";/ . move  ENTER ok  R scan  T type");
            lcd.endWrite();
        };
        draw();
        ui::wait_released();

        bool rescan = false;
        while (!rescan) {
            int k = ui::read_key();
            if (!k) {
                delay(15);
                continue;
            }
            if (k == 27) {
                WiFi.scanDelete();
                wifi_off();
                return false;
            }
            if (k == 'r') {
                WiFi.scanDelete();
                rescan = true;
            } else if (k == ';' || k == 'w' || k == 'k' || k == ',') {
                if (sel > 0) sel--;
                if (sel < scroll) scroll = sel;
                draw();
            } else if (k == '.' || k == 's' || k == 'j' || k == '/') {
                if (sel + 1 < count) sel++;
                if (sel >= scroll + VISIBLE) scroll = sel - VISIBLE + 1;
                draw();
            } else if (k == 't') {
                char ssid[64] = "", pass[64] = "";
                WiFi.scanDelete();
                if (!prompt_text("Wi-Fi SSID", "Enter SSID:", ssid, sizeof(ssid), false)) {
                    rescan = true;
                    break;
                }
                if (!prompt_text("Wi-Fi Password", ssid, pass, sizeof(pass), true)) {
                    rescan = true;
                    break;
                }
                if (connect_wifi_with(ssid, pass)) {
                    save_wifi_creds(ssid, pass);
                    return true;
                }
                rescan = true;
            } else if (k == '\n') {
                char ssid[64] = "", pass[64] = "";
                snprintf(ssid, sizeof(ssid), "%s", WiFi.SSID(sel).c_str());
                bool open_net = (WiFi.encryptionType(sel) == WIFI_AUTH_OPEN);
                WiFi.scanDelete();
                if (!open_net) {
                    if (!prompt_text("Wi-Fi Password", ssid, pass, sizeof(pass), true)) {
                        rescan = true;
                        break;
                    }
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
    if (use_sd) {
        free_ram_buf();
    } else if (!ensure_ram_buf()) {
        return false;
    }
    if (!ensure_wifi()) return false;

    ui::clear_log();
    ui::console("Updating Hub", ui::CYAN);
    ulog("Source: thefirmwarehub.com");
    ulog("GW: %s DNS: %s", WiFi.gatewayIP().toString().c_str(), WiFi.dnsIP(0).toString().c_str());
    IPAddress host_ip;
    int dns_rc = Network.hostByName("thefirmwarehub.com", host_ip);
    ulog("Host IP: %s (dns=%d)", host_ip.toString().c_str(), dns_rc);
    ulog("Fetching catalog.json...");

    WiFiClientSecure client;
    client.setInsecure();
    client.setTimeout(25000);
    client.setHandshakeTimeout(20);
    HTTPClient http;
    http.useHTTP10(true);
    http.setReuse(false);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    http.setConnectTimeout(25000);
    http.setTimeout(25000);
    if (!http.begin(client, CATALOG_URL)) {
        ulog("HTTP begin failed.");
        return false;
    }
    int code = http.GET();
    if (code != HTTP_CODE_OK) {
        ulog("HTTP error: %d (%s)", code, http.errorToString(code).c_str());
        http.end();
        ui::status("Any key: continue");
        ui::wait_released();
        while (!ui::read_key()) delay(20);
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

// Crisp vector preview artwork for each firmware category inside (x, y, w, h)
static void draw_cat_preview(CatId cat, int x, int y, int w, int h, uint16_t col, bool mini = false) {
    lcd.fillRoundRect(x, y, w, h, 4, 0x0841);
    lcd.drawRoundRect(x, y, w, h, 4, col);
    int cx = x + w / 2;
    int cy = y + h / 2;

    if (cat == CAT_SYNTH) {
        // Mini piano keys + sawtooth waveform
        int kw = w - 10, kx = x + 5, ky = y + h - (mini ? 12 : 18);
        int kh = mini ? 8 : 13;
        int nkeys = mini ? 5 : 7;
        int step = kw / nkeys;
        for (int i = 0; i < nkeys; i++) {
            lcd.fillRect(kx + i * step, ky, step - 1, kh, TFT_WHITE);
            if (i != 2 && i != 6 && i + 1 < nkeys) {
                lcd.fillRect(kx + i * step + step - 2, ky, 3, kh / 2 + 1, TFT_BLACK);
            }
        }
        int wy = y + (mini ? 8 : 13);
        int amp = mini ? 5 : 8;
        lcd.drawLine(x + 6, wy + amp, cx - 6, wy - amp, col);
        lcd.drawLine(cx - 6, wy - amp, cx - 6, wy + amp, col);
        lcd.drawLine(cx - 6, wy + amp, cx + 8, wy - amp, col);
        lcd.drawLine(cx + 8, wy - amp, cx + 8, wy + amp, col);
        lcd.drawLine(cx + 8, wy + amp, x + w - 6, wy - amp, col);
    } else if (cat == CAT_GROOVE) {
        // 4x2 (mini) or 4x3 (full) step sequencer pad grid
        int rows = mini ? 2 : 3;
        int cols = 4;
        int pw = (w - 14) / cols;
        int ph = (h - 10) / rows;
        int sx = x + (w - cols * pw) / 2 + 1;
        int sy = y + (h - rows * ph) / 2 + 1;
        static const uint8_t PAT[12] = {1, 0, 1, 1, 0, 1, 0, 1, 1, 1, 0, 1};
        for (int r = 0; r < rows; r++) {
            for (int c = 0; c < cols; c++) {
                bool on = PAT[(r * cols + c) % 12];
                uint16_t pc = on ? (c == 0 ? TFT_WHITE : col) : 0x2104;
                lcd.fillRoundRect(sx + c * pw, sy + r * ph, pw - 2, ph - 2, 2, pc);
            }
        }
    } else if (cat == CAT_DRUMS) {
        // Drum pads + kick circle
        lcd.drawCircle(cx - (mini ? 8 : 12), cy, mini ? 7 : 12, col);
        lcd.fillCircle(cx - (mini ? 8 : 12), cy, mini ? 3 : 5, col);
        int px = cx + (mini ? 2 : 4);
        int sz = mini ? 7 : 11;
        lcd.fillRoundRect(px, cy - sz - 1, sz, sz, 2, TFT_WHITE);
        lcd.fillRoundRect(px + sz + 2, cy - sz - 1, sz, sz, 2, col);
        lcd.fillRoundRect(px, cy + 2, sz, sz, 2, col);
        lcd.fillRoundRect(px + sz + 2, cy + 2, sz, sz, 2, 0x3186);
    } else if (cat == CAT_TRACKER) {
        // Tracker pattern columns
        int rows = mini ? 4 : 6;
        int sy = y + 5;
        int rh = (h - 10) / rows;
        for (int r = 0; r < rows; r++) {
            int ry = sy + r * rh;
            uint16_t rc = (r == 1) ? TFT_WHITE : col;
            lcd.fillRect(x + 5, ry, 8, rh - 2, rc);
            lcd.fillRect(x + 16, ry, (w - 28) / 2, rh - 2, (r % 2 == 0) ? col : 0x2104);
            lcd.fillRect(x + 19 + (w - 28) / 2, ry, (w - 28) / 2, rh - 2, (r % 2 == 1) ? col : 0x2104);
        }
    } else if (cat == CAT_OTHER) {
        // Chords / Tools: 3 stacked harmonic bars + FM-1 badge
        int bw = w - 16;
        int bh = mini ? 4 : 6;
        lcd.fillRoundRect(x + 8, y + 6, bw, bh, 2, col);
        lcd.fillRoundRect(x + 8, y + 6 + bh + 3, bw - 8, bh, 2, TFT_WHITE);
        lcd.fillRoundRect(x + 8, y + 6 + (bh + 3) * 2, bw - 4, bh, 2, col);
    } else {
        // ALL: Globe / Hub signal arcs + grid
        lcd.drawCircle(cx, cy, mini ? 9 : 14, col);
        lcd.drawFastHLine(cx - (mini ? 9 : 14), cy, mini ? 18 : 28, col);
        lcd.drawFastVLine(cx, cy - (mini ? 9 : 14), mini ? 18 : 28, col);
        lcd.drawEllipse(cx, cy, mini ? 5 : 7, mini ? 9 : 14, col);
    }
}

static void draw_category_menu(int sel) {
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_BG);
    lcd.setFont(&fonts::Font0);
    lcd.setTextSize(1);
    lcd.setTextColor(ui::CYAN, TFT_BLACK);
    lcd.setCursor(4, 3);
    lcd.print("thefirmwarehub.com");
    lcd.setTextDatum(top_right);
    lcd.setTextColor(filter_new_only ? ui::GREEN : ui::ORANGE, TFT_BLACK);
    lcd.drawString(filter_new_only ? "[NEW 0xB36014]" : "[ALL CHIPS]", 236, 3);
    lcd.setTextDatum(top_left);
    lcd.drawFastHLine(0, 14, 240, 0x2104);

    // 2 rows x 3 cols of category cards
    for (int i = 0; i < CAT_COUNT; i++) {
        int col = i % 3;
        int row = i / 3;
        int x = 4 + col * 78;
        int y = 18 + row * 47;
        int w = 74, h = 43;
        bool active = (i == sel);
        uint16_t ac = CAT_COLORS[i];
        uint16_t bg = active ? ui_present::COLOR_SELECTED : ui_present::COLOR_BG;
        if (active) {
            lcd.fillRoundRect(x, y, w, h, 5, bg);
            lcd.drawRoundRect(x, y, w, h, 5, ac);
            lcd.drawRoundRect(x + 1, y + 1, w - 2, h - 2, 4, ac);
        } else {
            lcd.drawRoundRect(x, y, w, h, 5, ui_present::COLOR_SEPARATOR);
        }
        draw_cat_preview((CatId)i, x + 5, y + 4, 20, 16, active ? ac : ui::GREY, true);
        char count[8];
        snprintf(count, sizeof count, "%d", cat_counts[i]);
        ui_present::text_right(inspector_fonts::Barlow15, x + w - 5, y + 2, count,
                               active ? ui_present::COLOR_PRIMARY : ui_present::COLOR_MUTED, bg);
        ui_present::fitted_text(inspector_fonts::Barlow15, x + 5, y + 22, w - 10, hub_ui::category_name(i),
                                active ? ac : ui_present::COLOR_PRIMARY, bg);
    }

    ui_present::footer(hub_ui::category_footer_text());
    lcd.endWrite();
}

static void draw_fw_browser(CatId cat, const hub_ui::ListState &state) {
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_BG);
    char status[24];
    if (view_count > 0) {
        snprintf(status, sizeof status, "%s %u/%d", filter_new_only ? "NEW" : "ALL",
                 static_cast<unsigned>(state.selection + 1), view_count);
    } else {
        snprintf(status, sizeof status, "%s 0/0", filter_new_only ? "NEW" : "ALL");
    }
    ui_present::header(hub_ui::category_name(cat), status,
                       filter_new_only ? ui_present::COLOR_SUCCESS : ui_present::COLOR_WARNING);

    if (view_count == 0) {
        ui_present::text(inspector_fonts::Barlow15, 8, 38,
                         total_entries == 0 ? "No catalog loaded." : "No matching firmwares.",
                         ui_present::COLOR_PRIMARY);
        ui_present::text(inspector_fonts::Barlow15, 8, 60, "U updates; C changes chip filter.",
                         ui_present::COLOR_MUTED);
        ui_present::footer(hub_ui::browser_footer_text());
        lcd.endWrite();
        return;
    }

    File idx;
    bool use_sd = sd_ready() && SD.exists(INDEX_PATH);
    if (use_sd) idx = SD.open(INDEX_PATH, FILE_READ);

    static constexpr int ROW_Y = 26;
    static constexpr int ROW_PITCH = 22;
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
        const int y = ROW_Y + i * ROW_PITCH;
        const bool active = state.first_visible + i == state.selection;
        const uint16_t background = active ? ui_present::COLOR_SELECTED : ui_present::COLOR_BG;
        if (active) {
            lcd.fillRect(5, y - 1, 230, 21, background);
            lcd.fillRect(5, y + 4, 3, 12, CAT_COLORS[kind_to_cat(e.kind)]);
        } else {
            lcd.drawFastHLine(9, y + 20, 226, ui_present::COLOR_SEPARATOR);
        }
        ui_present::fitted_text(active ? inspector_fonts::Barlow18 : inspector_fonts::Barlow15,
                                active ? 13 : 10, y, active ? 216 : 220, e.name,
                                active ? ui_present::COLOR_PRIMARY : ui_present::COLOR_MUTED, background);
    }
    if (idx) idx.close();

    if (hub_ui::has_above(state)) {
        lcd.fillTriangle(232, 27, 228, 32, 236, 32, ui_present::COLOR_ACCENT);
    }
    if (hub_ui::has_below(state, view_count)) {
        lcd.fillTriangle(232, 112, 228, 107, 236, 107, ui_present::COLOR_ACCENT);
    }
    ui_present::footer(hub_ui::browser_footer_text());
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
    free_ram_buf();

    if (!ensure_wifi()) return false;
    const char *base = strrchr(e.pkg, '/');
    base = base ? base + 1 : e.pkg;
    snprintf(dst_path, dst_len, "/fm1/firmware/%s", base);

    char url[160];
    snprintf(url, sizeof(url), "%s/%s", HUB_HOST, e.pkg);

    ui::clear_log();
    ui::console("Downloading", ui::CYAN);
    ulog("%s %s", e.name, e.version);
    ulog("By %s", e.author);
    IPAddress host_ip;
    int dns_rc = Network.hostByName("thefirmwarehub.com", host_ip);
    ulog("Host IP: %s (dns=%d)", host_ip.toString().c_str(), dns_rc);

    WiFiClientSecure client;
    client.setInsecure();
    client.setTimeout(25000);
    client.setHandshakeTimeout(20);
    HTTPClient http;
    http.useHTTP10(true);
    http.setReuse(false);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    http.setConnectTimeout(25000);
    http.setTimeout(25000);
    if (!http.begin(client, url)) {
        ulog("HTTP begin failed.");
        return false;
    }
    int code = http.GET();
    if (code < 0) {
        char ssl_err[80] = "";
        int le = client.lastError(ssl_err, sizeof(ssl_err));
        ulog("Retry (err %d, ssl %d, heap %lu)...", code, le, (unsigned long)ESP.getFreeHeap());
        http.end();
        delay(500);
        if (!http.begin(client, url)) {
            ulog("HTTP begin failed.");
            return false;
        }
        code = http.GET();
    }
    if (code != HTTP_CODE_OK) {
        char ssl_err[80] = "";
        int le = client.lastError(ssl_err, sizeof(ssl_err));
        ulog("HTTP err %d (%s)", code, http.errorToString(code).c_str());
        if (le) ulog("SSL err %d: %s", le, ssl_err);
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
    static uint8_t dl_buf[2048];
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
    CatId cat = kind_to_cat(e.kind);
    uint16_t col = CAT_COLORS[cat];
    uint16_t desc_scroll = 0;
    const char *desc = e.what[0] ? e.what : "Open-source FM-1 firmware from thefirmwarehub.com.";
    static constexpr int DESC_WIDTH = 216;
    char kind_size[64];
    char stars[12];
    hub_ui::format_metadata(e.kind, e.size, 0, kind_size, sizeof kind_size);
    snprintf(stars, sizeof stars, "%u", static_cast<unsigned>(e.stars));
    const int chip_width = ui_type::text_width(inspector_fonts::Barlow15, "ANY", 0);
    const int stars_width = 24 + ui_type::text_width(inspector_fonts::Barlow15, stars, 0);
    const bool metadata_two_lines = ui_type::text_width(inspector_fonts::Barlow15, kind_size, 0) + stars_width +
                                        chip_width + 24 >
                                    224;
    const int desc_y = metadata_two_lines ? 79 : 61;
    const uint8_t visible_desc_lines = metadata_two_lines ? 2 : hub_ui::DETAIL_VISIBLE_LINES;
    const uint16_t desc_lines = hub_ui::wrapped_line_count(inspector_fonts::Barlow15, desc, DESC_WIDTH);
    const uint16_t max_scroll = hub_ui::maximum_scroll(desc_lines, visible_desc_lines);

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
        lcd.fillScreen(ui_present::COLOR_BG);
        draw_cat_preview(cat, 6, 3, 34, 24, col, true);
        ui_present::fitted_text(inspector_fonts::Barlow18, 46, 1, 188, e.name, col);

        char identity[72] = "";
        if (e.version[0] && e.author[0]) snprintf(identity, sizeof identity, "v%s by %s", e.version, e.author);
        else if (e.version[0]) snprintf(identity, sizeof identity, "v%s", e.version);
        else if (e.author[0]) snprintf(identity, sizeof identity, "By %s", e.author);
        ui_present::fitted_text(inspector_fonts::Barlow15, 46, 22, 188, identity, ui_present::COLOR_MUTED);

        int metadata_x = 8;
        if (kind_size[0]) {
            metadata_x += ui_present::text(inspector_fonts::Barlow15, metadata_x, 40, kind_size,
                                            ui_present::COLOR_PRIMARY);
        }
        if (kind_size[0]) metadata_x += 11;
        draw_star(metadata_x, 44);
        ui_present::text(inspector_fonts::Barlow15, metadata_x + 13, 40, stars, ui_present::COLOR_WARNING);
        const char *chip = e.chip == CHIP_OLD ? "OLD" : (e.chip == CHIP_NEW ? "NEW" : "ANY");
        ui_present::text_right(inspector_fonts::Barlow15, 232, metadata_two_lines ? 58 : 40, chip,
                               e.chip == CHIP_OLD ? ui_present::COLOR_ERROR : ui_present::COLOR_SUCCESS);
        lcd.drawFastHLine(8, desc_y - 3, 224, ui_present::COLOR_SEPARATOR);

        const ui_type::Rect desc_clip = {8, static_cast<int16_t>(desc_y), DESC_WIDTH,
                                         static_cast<int16_t>(visible_desc_lines * inspector_fonts::Barlow15.line_height)};
        for (uint8_t row = 0; row < visible_desc_lines; row++) {
            char line[hub_ui::WRAP_LINE_CHARS];
            if (!hub_ui::wrapped_line_at(inspector_fonts::Barlow15, desc, DESC_WIDTH, desc_scroll + row,
                                         line, sizeof line)) {
                break;
            }
            ui_present::text(inspector_fonts::Barlow15, 8,
                             desc_y + row * inspector_fonts::Barlow15.line_height, line,
                             ui_present::COLOR_PRIMARY, ui_present::COLOR_BG, 0, &desc_clip);
        }
        if (desc_scroll > 0) {
            lcd.fillTriangle(232, desc_y + 2, 228, desc_y + 7, 236, desc_y + 7, ui_present::COLOR_ACCENT);
        }
        if (desc_scroll < max_scroll) {
            lcd.fillTriangle(232, 112, 228, 107, 236, 107, ui_present::COLOR_ACCENT);
        }
        ui_present::footer(hub_ui::detail_footer_text());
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
    ui::status("ENTER flash FM-1  ESC back");
    ui::wait_released();
    for (;;) {
        int k = ui::read_key();
        if (k == 27) return;
        if (k == '\n') {
            flasher::flash_path(path);
            return;
        }
        delay(20);
    }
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
            filter_new_only = !filter_new_only;
            rebuild_view(cat);
            state = hub_ui::ListState{};
            draw_fw_browser(cat, state);
        } else if (input == hub_ui::INPUT_UPDATE) {
            if (fetch_catalog()) rebuild_view(cat);
            state = hub_ui::ListState{};
            draw_fw_browser(cat, state);
            ui::wait_released();
        } else if (input == hub_ui::INPUT_SEARCH) {
            prompt_text("Search Hub", "Name / Author / Desc (empty=all):", search_q, sizeof(search_q), false);
            rebuild_view(cat);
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

void debug_test() {
    ulog("=== HUB DEBUG TEST ===");
    ulog("Free heap: %lu, MaxAlloc: %lu", (unsigned long)ESP.getFreeHeap(), (unsigned long)ESP.getMaxAllocHeap());
    char ssid[64] = "", pass[64] = "";
    if (!load_wifi_creds(ssid, sizeof(ssid), pass, sizeof(pass))) {
        ulog("No saved Wi-Fi creds in NVS/SD.");
        return;
    }
    ulog("Loaded SSID: %s", ssid);
    if (!ensure_wifi()) {
        ulog("ensure_wifi() failed");
        return;
    }
    ulog("After WiFi heap: %lu, MaxAlloc: %lu", (unsigned long)ESP.getFreeHeap(), (unsigned long)ESP.getMaxAllocHeap());
    if (!fetch_catalog()) {
        ulog("fetch_catalog() failed");
    } else {
        rebuild_view(CAT_ALL);
        ulog("fetch_catalog() OK: total=%d", total_entries);
    }
    HubEntry test_e{};
    snprintf(test_e.name, sizeof(test_e.name), "Hortator");
    snprintf(test_e.version, sizeof(test_e.version), "1.0.1");
    snprintf(test_e.author, sizeof(test_e.author), "DEADACTIVE");
    snprintf(test_e.pkg, sizeof(test_e.pkg), "fw/hortator-1.0.1.fwsc");
    test_e.size = 609649;
    char dst[128];
    bool ok = download_firmware(test_e, dst, sizeof(dst));
    ulog("download_firmware() => %s", ok ? "OK" : "FAIL");
    wifi_off();
}

void run() {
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
            wifi_off();
            ui::wait_released();
            return;
        }
        if (input == hub_ui::INPUT_HELP) {
            help_ui::run(hub_ui::help_topic(hub_ui::CONTEXT_CATEGORIES));
            draw_category_menu(cat_sel);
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
            filter_new_only = !filter_new_only;
            rebuild_view((CatId)cat_sel);
            draw_category_menu(cat_sel);
        } else if (input == hub_ui::INPUT_UPDATE) {
            if (fetch_catalog()) rebuild_view((CatId)cat_sel);
            draw_category_menu(cat_sel);
            ui::wait_released();
        } else if (input == hub_ui::INPUT_WIFI) {
            if (wifi_setup_ui() && fetch_catalog()) rebuild_view((CatId)cat_sel);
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
