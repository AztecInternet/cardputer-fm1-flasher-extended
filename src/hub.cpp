#include "hub.h"

#include <HTTPClient.h>
#include <M5Cardputer.h>
#include <Preferences.h>
#include <memory>
#include <new>
#include "firmware_favourites_nvs.h"
#include "firmware_category_ui.h"
#include "sd_category_hints.h"
#include "catalogue_wait_ui.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <mbedtls/sha256.h>
#include <nvs.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

#include "flasher.h"
#include "firmware_delete.h"
#include "fw_file.h"
#include "help_ui.h"
#include "hub_availability.h"
#include "hub_browse_index.h"
#include "hub_cache_promotion.h"
#include "hub_cache_session.h"
#include "hub_cache_validation.h"
#include "hub_catalog.h"
#include "hub_catalog_update.h"
#include "hub_local_time.h"
#include "hub_security.h"
#include "hub_release.h"
#include "hub_sort.h"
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
static constexpr const char *INDEX_TEMP_PATH = "/fm1/hub_index.tmp";
static constexpr const char *INDEX_BACKUP_PATH = "/fm1/hub_index.bak";
static constexpr const char *STRINGS_TEMP_PATH = "/fm1/hub_strings.tmp";
static constexpr const char *WIFI_PATH = "/fm1/wifi.txt";
static constexpr int MAX_ENTRIES = hub_catalog::MAX_ENTRIES;
static constexpr int MAX_RAM_ENTRIES = hub_catalog::MAX_RAM_ENTRIES;
using hub_security::GITHUB_GET_UNSAFE_REDIRECT;
using hub_security::GITHUB_GET_REDIRECT_LIMIT;

using hub_catalog::Hub2Header;
using hub_catalog::Hub3Header;
using hub_catalog::HubEntry;
using hub_catalog::HubMetadata;
using hub_catalog::HubRecord;

enum CatId : uint8_t {
    CAT_ALL = 0,
    CAT_SYNTH = 1,
    CAT_GROOVE = 2,
    CAT_DRUMS = 3,
    CAT_TRACKER = 4,
    CAT_OTHER = 5,
    CAT_COUNT = 6,
};

// In-memory catalog cache (used ONLY when no SD card is inserted).
// 60 fixed HUB3 records use 31,200 bytes. The separately allocated 6 KiB
// normalized-string arena is also deferred until after the TLS handshake.
static HubRecord *ram_entries = nullptr;
static char *ram_strings = nullptr;
static uint16_t ram_strings_used = 0;
static int ram_count = 0;
static HubEntry selected_download_entry;
static bool selected_download_entry_valid = false;
static bool sntp_configured = false;
static char local_zone[hub_local_time::ZONE_CAPACITY] = {};
static uint64_t timezone_attempt = 0;
static bool timezone_loaded = false;

struct DownloadSelection {
    HubEntry entry{};
    HubMetadata metadata{};
    char repository[97]{};
    char tag[97]{};
};

struct HubTransferUi {
    hub_ui::TransferKind kind = hub_ui::TRANSFER_FIRMWARE;
    hub_ui::TransferStage stage = hub_ui::TRANSFER_CONNECTING_HUB;
    const char *name = "Firmware Hub";
    const char *version = "";
    uint32_t downloaded = 0;
    uint32_t total = 0;
    uint8_t animation_phase = 0;
    bool drawn = false;
};

// Filtered view indices for the active category
static uint16_t view_idx[MAX_ENTRIES];
static uint8_t browse_index[MAX_ENTRIES];
static hub_sort::Order sorted_order;
static hub_sort::Mode sort_mode = hub_sort::RECENTLY_UPDATED;
static bool sort_memory_failure = false;
static uint16_t browse_index_count = 0;
static uint32_t browse_index_generation = 0;
static bool browse_index_valid = false;
static bool browse_index_sd = false;
static char browse_index_search[24] = "";
static int total_entries = 0;
static int view_count = 0;
static int cat_counts[CAT_COUNT];
static bool installable_only = hub_availability::DEFAULT_INSTALLABLE_ONLY;
static bool favourites_only = false;
static std::unique_ptr<firmware_favourites::Store> favourites;
static std::unique_ptr<uint8_t[]> favourite_buckets;  // One byte per raw record, Hub session only.

static bool entry_favourite(const HubEntry &entry) {
    return favourites && favourites->has_hex(entry.size, entry.sha256);
}
static char search_q[24] = "";

static void invalidate_browse_index() {
    sorted_order.invalidate();
    sort_memory_failure = false;
    browse_index_count = 0;
    browse_index_generation = 0;
    browse_index_valid = false;
    browse_index_search[0] = 0;
}

static void release_ram_storage() {
    if (ram_entries) {
        free(ram_entries);
        ram_entries = nullptr;
    }
    if (ram_strings) {
        free(ram_strings);
        ram_strings = nullptr;
    }
    ram_strings_used = 0;
    ram_count = 0;
}

static void free_ram_buf() {
    release_ram_storage();
    if (!browse_index_sd) invalidate_browse_index();
}

static void draw_transfer_bar(uint8_t animation_phase,
                              const hub_ui::TransferPresentation &view) {
    lcd.fillRect(hub_ui::PROGRESS_X, hub_ui::PROGRESS_Y,
                 hub_ui::PROGRESS_WIDTH, hub_ui::PROGRESS_HEIGHT,
                 ui_present::COLOR_TEAL_DIVIDER);
    if (view.measured) {
        lcd.fillRect(hub_ui::PROGRESS_X, hub_ui::PROGRESS_Y,
                     hub_ui::measured_progress_width(view.percent),
                     hub_ui::PROGRESS_HEIGHT, ui_present::COLOR_INSTRUMENT_SELECTED);
    } else {
        lcd.fillRect(hub_ui::indeterminate_progress_x(animation_phase),
                     hub_ui::PROGRESS_Y, hub_ui::PROGRESS_SCANNER_WIDTH,
                     hub_ui::PROGRESS_HEIGHT, ui_present::COLOR_INSTRUMENT_SELECTED);
    }
}

using HubLoadingUi = catalogue_wait_ui::Screen;

static void draw_transfer_dynamic(const HubTransferUi &state) {
    const hub_ui::TransferPresentation view = hub_ui::transfer_presentation(
        state.kind, state.stage, state.downloaded, state.total);
    lcd.fillRect(0, hub_ui::PROGRESS_ACTIVITY_Y, contextual_ui::SCREEN_WIDTH,
                 hub_ui::PROGRESS_Y - hub_ui::PROGRESS_ACTIVITY_Y,
                 ui_present::COLOR_DARK_TEAL);
    const int activity_width = view.show_percent ? 174 : 224;
    ui_present::fitted_text(inspector_fonts::Barlow15, 8, hub_ui::PROGRESS_ACTIVITY_Y,
                            activity_width, view.activity, ui_present::COLOR_PALE_TEAL,
                            ui_present::COLOR_DARK_TEAL);
    if (view.show_percent) {
        char percent[8];
        snprintf(percent, sizeof percent, "%u%%", static_cast<unsigned>(view.percent));
        ui_present::text_right(inspector_fonts::BarlowMedium18, 232,
                               hub_ui::PROGRESS_PERCENT_Y, percent,
                               ui_present::COLOR_PALE_ORANGE,
                               ui_present::COLOR_DARK_TEAL);
    }
    draw_transfer_bar(state.animation_phase, view);
}

static void draw_transfer_screen(HubTransferUi *state) {
    if (!state) return;
    const hub_ui::TransferPresentation view = hub_ui::transfer_presentation(
        state->kind, state->stage, state->downloaded, state->total);
    ui::hide_console();
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    ui_present::instrument_header(view.title);
    ui_present::fitted_text(inspector_fonts::BarlowMedium18, 8, hub_ui::PROGRESS_NAME_Y,
                            224, state->name, ui_present::COLOR_PALE_ORANGE,
                            ui_present::COLOR_DARK_TEAL);
    if (state->version && state->version[0]) {
        ui_present::fitted_text(inspector_fonts::Barlow15, 8, hub_ui::PROGRESS_VERSION_Y,
                                224, state->version, ui_present::COLOR_PALE_TEAL,
                                ui_present::COLOR_DARK_TEAL);
    }
    draw_transfer_dynamic(*state);
    ui_present::instrument_action_bar({});
    ui_present::text_center(inspector_fonts::Barlow15, 120, 111,
                            state->stage == hub_ui::TRANSFER_FAILED ||
                                    state->stage == hub_ui::TRANSFER_CANCELLED
                                ? "ANY KEY: BACK"
                                : "PLEASE WAIT",
                            ui_present::COLOR_BAR_TEXT, ui_present::COLOR_DARK_ORANGE);
    lcd.endWrite();
    state->drawn = true;
}

static void draw_transfer_footer(const HubTransferUi &state) {
    lcd.fillRect(0, contextual_ui::ACTION_Y, contextual_ui::SCREEN_WIDTH,
                 contextual_ui::ACTION_HEIGHT, ui_present::COLOR_DARK_ORANGE);
    ui_present::text_center(inspector_fonts::Barlow15, 120, 111,
                            state.stage == hub_ui::TRANSFER_FAILED ||
                                    state.stage == hub_ui::TRANSFER_CANCELLED
                                ? "ANY KEY: BACK"
                                : "PLEASE WAIT",
                            ui_present::COLOR_BAR_TEXT, ui_present::COLOR_DARK_ORANGE);
}

static void update_transfer_screen(HubTransferUi *state, hub_ui::TransferStage stage,
                                   uint32_t downloaded = 0, uint32_t total = 0) {
    if (!state) return;
    const bool first_draw = !state->drawn;
    const bool stage_changed = state->stage != stage;
    state->stage = stage;
    state->downloaded = downloaded;
    state->total = total;
    if (first_draw) {
        draw_transfer_screen(state);
        return;
    }
    if (stage_changed) state->animation_phase = 0;
    if (!total) {
        state->animation_phase = static_cast<uint8_t>(
            (state->animation_phase + 1) % hub_ui::PROGRESS_SCANNER_PHASES);
    }
    lcd.startWrite();
    draw_transfer_dynamic(*state);
    if (stage_changed && (stage == hub_ui::TRANSFER_COMPLETE ||
                          stage == hub_ui::TRANSFER_CANCELLED ||
                          stage == hub_ui::TRANSFER_FAILED)) {
        draw_transfer_footer(*state);
    }
    lcd.endWrite();
    ui_present::service_header_battery(millis());
}

static void show_transfer_failure(HubTransferUi *state, const char *message) {
    if (!state) return;
    update_transfer_screen(state, hub_ui::TRANSFER_FAILED, state->downloaded, state->total);
    if (message && message[0]) {
        lcd.startWrite();
        // Replace the version, activity and inactive progress bar with a
        // measured error block. Retain the firmware name and Back footer.
        lcd.fillRect(0, hub_ui::PROGRESS_VERSION_Y, contextual_ui::SCREEN_WIDTH,
                     contextual_ui::ACTION_Y - hub_ui::PROGRESS_VERSION_Y,
                     ui_present::COLOR_DARK_TEAL);
        const auto &font = inspector_fonts::Barlow15;
        constexpr int width = hub_ui::PROGRESS_FAILURE_WIDTH;
        const uint16_t lines = hub_ui::wrapped_line_count(font, message, width);
        int y = hub_ui::PROGRESS_VERSION_Y;
        uint8_t rows = hub_ui::PROGRESS_FAILURE_ROWS;
        if (lines < rows) {
            const auto view = hub_ui::transfer_presentation(
                state->kind, state->stage, state->downloaded, state->total);
            ui_present::fitted_text(font, 8, y, width, view.activity,
                                    ui_present::COLOR_WARNING, ui_present::COLOR_DARK_TEAL);
            y += font.line_height;
            --rows;
        }
        for (uint8_t i = 0; i < rows && i < lines; ++i) {
            char line[hub_ui::WRAP_LINE_CHARS];
            if (!hub_ui::wrapped_line_at(font, message, width, i, line, sizeof line)) break;
            ui_present::fitted_text(font, 8, y, width, line,
                                    ui_present::COLOR_WARNING, ui_present::COLOR_DARK_TEAL);
            y += font.line_height;
        }
        lcd.endWrite();
    }
}

static void acknowledge_transfer_failure(HubTransferUi *state, const char *message) {
    show_transfer_failure(state, message);
    if (!state || !hub_ui::transfer_requires_acknowledgement(state->stage)) return;
    ui::wait_released();
    while (!ui::read_key()) delay(20);
}

static const char *https_failure_message(int http_code, WiFiClientSecure &client) {
    char ssl_error[128] = {};
    const int ssl_code = client.lastError(ssl_error, sizeof ssl_error);
    if (hub_security::certificate_error(ssl_code, ssl_error))
        return "Secure connection check failed.";
    if (hub_security::memory_error(http_code, ssl_error))
        return "Not enough memory for a secure connection.";
    return "Check Wi-Fi and try again.";
}

static bool ensure_ram_buf() {
    if (!ram_entries) {
        ram_entries = (HubRecord *)calloc(MAX_RAM_ENTRIES, sizeof(HubRecord));
    }
    if (!ram_strings) {
        ram_strings = (char *)calloc(hub_catalog::RAM_STRING_ARENA_SIZE, 1);
    }
    if (!ram_entries || !ram_strings) {
        free_ram_buf();
        return false;
    }
    return true;
}

static void wifi_off() {
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
}

static void log_https_memory(const char *stage) {
    ulog("TLS memory %s: %lu free, %lu largest", stage,
         static_cast<unsigned long>(ESP.getFreeHeap()),
         static_cast<unsigned long>(ESP.getMaxAllocHeap()));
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
        http.setUserAgent("FM-1-Ninja/" APP_VERSION);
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
            const int key = ui::read_navigation_key();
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

// The local timezone is display-only. Do not change the system UTC clock or
// use geolocation to authorise a firmware or catalogue request.
static void load_local_timezone() {
    if (timezone_loaded) return;
    timezone_loaded = true;
    Preferences prefs;
    if (!prefs.begin("fm1hub", true)) return;
    prefs.getString("timezone", local_zone, sizeof local_zone);
    timezone_attempt = prefs.getULong64("tz_attempt", 0);
    prefs.end();
    local_zone[sizeof local_zone - 1] = 0;
    if (!hub_local_time::known_zone(local_zone)) local_zone[0] = 0;
}

static bool fetch_local_timezone(char *zone, size_t capacity) {
    // Separate connection with a fixed HTTPS origin, no redirects, no cookies
    // and no credentials. The public IP is visible to GeoJS as for any request;
    // do not send an explicit IP or retain the returned location/IP fields.
    WiFiClientSecure client;
    client.useBuiltinCACertBundle();
    client.setTimeout(5000);
    client.setHandshakeTimeout(5);
    HTTPClient http;
    configure_secure_http(http);
    http.setConnectTimeout(5000);
    http.setTimeout(5000);
    if (!http.begin(client, "https://get.geojs.io/v1/ip/geo.json")) return false;
    http.setUserAgent("FM-1-Ninja/" APP_VERSION);
    http.addHeader("Accept", "application/json");
    http.addHeader("Accept-Encoding", "identity");
    const int code = http.GET();
    const int expected = http.getSize();
    bool ok = false;
    if (code == HTTP_CODE_OK && expected != 0 &&
        expected <= static_cast<int>(hub_local_time::RESPONSE_LIMIT)) {
        WiFiClient *stream = http.getStreamPtr();
        char body[hub_local_time::RESPONSE_LIMIT];
        size_t used = 0;
        const uint32_t started = millis();
        bool complete = false;
        while (stream && millis() - started < 5000u) {
            if (expected >= 0 && used == static_cast<size_t>(expected)) {
                complete = true;
                break;
            }
            const int available = stream->available();
            if (available <= 0) {
                if (!http.connected()) { complete = expected < 0; break; }
                delay(5);
                continue;
            }
            size_t count = sizeof body - used;
            if (!count) break;
            if (expected >= 0 && count > static_cast<size_t>(expected) - used)
                count = static_cast<size_t>(expected) - used;
            if (count > static_cast<size_t>(available)) count = static_cast<size_t>(available);
            const int received = stream->read(reinterpret_cast<uint8_t *>(body + used), count);
            if (received <= 0) break;
            used += static_cast<size_t>(received);
        }
        if (complete) ok = hub_local_time::parse_response(body, used, zone, capacity);
    }
    http.end();
    return ok;
}

static void refresh_local_timezone() {
    load_local_timezone();
    const time_t now = time(nullptr);
    // Never connect solely for a clock label or overlap the no-SD catalogue
    // allocation with an additional TLS handshake.
    if (WiFi.status() != WL_CONNECTED || ram_entries || ram_strings ||
        !hub_local_time::refresh_due(timezone_attempt, now)) return;
    Preferences prefs;
    if (!prefs.begin("fm1hub", false)) return;
    const uint64_t attempt = static_cast<uint64_t>(now);
    const bool saved = prefs.putULong64("tz_attempt", attempt) == sizeof(uint64_t);
    prefs.end();
    if (!saved) return;
    timezone_attempt = attempt;

    ui::hide_console();
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    ui_present::instrument_header("Local Time");
    ui_present::text_center(inspector_fonts::BarlowMedium18, 120, 54,
                            "Finding local time...", ui_present::COLOR_PALE_TEAL,
                            ui_present::COLOR_DARK_TEAL);
    ui_present::instrument_action_bar({});
    ui_present::text_center(inspector_fonts::Barlow15, 120, 111, "PLEASE WAIT",
                            ui_present::COLOR_BAR_TEXT, ui_present::COLOR_DARK_ORANGE);
    lcd.endWrite();

    char detected[hub_local_time::ZONE_CAPACITY] = {};
    if (!fetch_local_timezone(detected, sizeof detected)) {
        ulog("Local timezone lookup unavailable; using saved zone or countdown.");
        return;
    }
    if (strcmp(detected, local_zone) != 0) {
        snprintf(local_zone, sizeof local_zone, "%s", detected);
        if (prefs.begin("fm1hub", false)) {
            prefs.putString("timezone", local_zone);
            prefs.end();
        }
    }
    ulog("Local time ready.");
}

static bool ensure_secure_network() {
    if (!ensure_wifi() || !ensure_network_time()) return false;
    refresh_local_timezone();
    return true;
}

static CatId kind_to_cat(const char *kind) {
    if (strcasecmp(kind, "synth") == 0) return CAT_SYNTH;
    if (strcasecmp(kind, "groove") == 0) return CAT_GROOVE;
    if (strcasecmp(kind, "drums") == 0) return CAT_DRUMS;
    if (strcasecmp(kind, "tracker") == 0) return CAT_TRACKER;
    return CAT_OTHER;  // chords, other, dev
}

enum CacheFormat : uint8_t { CACHE_INVALID = 0, CACHE_HUB2, CACHE_HUB3 };

struct CacheInfo {
    CacheFormat format = CACHE_INVALID;
    uint32_t count = 0;
    Hub3Header hub3{};
};

static hub_cache_session::Session<CacheInfo> validated_cache;

static void invalidate_validated_cache() {
    validated_cache.invalidate();
    invalidate_browse_index();
}

static void fail_validated_cache_access() {
    invalidate_validated_cache();
    total_entries = 0;
    view_count = 0;
    memset(cat_counts, 0, sizeof cat_counts);
}

static bool current_validated_cache(const char **path, CacheInfo *info) {
    const uint32_t generation = sd_mount_generation();
    return validated_cache.get(generation, path, info);
}

static bool current_sd_browse_index(const CacheInfo &cache) {
    return browse_index_valid && browse_index_sd &&
           browse_index_generation == sd_mount_generation() &&
           browse_index_count == cache.count;
}

static bool inspect_cache(File &file, CacheInfo *info) {
    if (info) *info = CacheInfo{};
    if (!file || file.size() < sizeof(uint32_t) || !file.seek(0)) return false;
    uint32_t magic = 0;
    if (file.read(reinterpret_cast<uint8_t *>(&magic), sizeof magic) != sizeof magic || !file.seek(0))
        return false;
    CacheInfo result;
    if (magic == hub_catalog::HUB2_MAGIC) {
        Hub2Header header{};
        if (file.read(reinterpret_cast<uint8_t *>(&header), sizeof header) != sizeof header ||
            !hub_catalog::valid_hub2_header(header, file.size())) return false;
        result.format = CACHE_HUB2;
        result.count = header.count;
    } else if (magic == hub_catalog::HUB3_MAGIC) {
        if (file.read(reinterpret_cast<uint8_t *>(&result.hub3), sizeof result.hub3) !=
                sizeof result.hub3 ||
            !hub_catalog::valid_hub3_header(result.hub3, file.size())) return false;
        result.format = CACHE_HUB3;
        result.count = result.hub3.count;
    } else {
        return false;
    }
    if (info) *info = result;
    return true;
}

static bool bounded_text(const char *text, size_t capacity) {
    return text && memchr(text, 0, capacity) != nullptr;
}

static bool valid_core_entry(const HubEntry &entry) {
    return bounded_text(entry.name, sizeof entry.name) && entry.name[0] &&
           bounded_text(entry.author, sizeof entry.author) &&
           bounded_text(entry.version, sizeof entry.version) &&
           bounded_text(entry.pkg, sizeof entry.pkg) && entry.pkg[0] &&
           bounded_text(entry.sha256, sizeof entry.sha256) &&
           hub_catalog::valid_sha256(entry.sha256) &&
           bounded_text(entry.kind, sizeof entry.kind) &&
           bounded_text(entry.what, sizeof entry.what) && entry.size > 0;
}

// Cheap candidate check only. A local package must still pass its complete
// catalogue hash check before the Details screen offers Open.
static bool local_package_candidate(const HubEntry &entry) {
    char path[128];
    if (!hub_availability::local_path(entry, path, sizeof path)) return false;
    File file = SD.open(path, FILE_READ);
    if (!file) return false;
    const bool matches = hub_availability::local_size_matches(entry, file.size(), file.isDirectory());
    file.close();
    return matches;
}

// Scan the actual library once, rather than probing hundreds of absent files.
// If the directory cannot be opened, fall back to the existing exact probes.
static bool collect_local_sizes(hub_availability::LocalSizeFilter &sizes, HubLoadingUi *loading) {
    File directory = SD.open("/fm1/firmware", FILE_READ);
    if (!directory || !directory.isDirectory()) {
        if (directory) directory.close();
        return false;
    }
    for (;;) {
        File child = directory.openNextFile(FILE_READ);
        if (!child) break;
        if (!child.isDirectory()) sizes.add(child.size());
        child.close();
        if (loading) loading->service();
    }
    directory.close();
    return true;
}

static bool validate_cache_records(File &file, const CacheInfo &info,
                                   uint8_t *record_flags = nullptr, HubLoadingUi *loading = nullptr) {
    if (!file) return false;
    if (info.format == CACHE_HUB2) {
        if (!file.seek(sizeof(Hub2Header))) return false;
        for (uint32_t i = 0; i < info.count; ++i) {
            HubEntry entry{};
            if (file.read(reinterpret_cast<uint8_t *>(&entry), sizeof entry) != sizeof entry ||
                !valid_core_entry(entry)) return false;
            if (record_flags) {
                record_flags[i] = hub_browse_index::base_flags(
                    static_cast<uint8_t>(kind_to_cat(entry.kind)), false, local_package_candidate(entry));
                hub_browse_index::set_favourite(&record_flags[i], entry_favourite(entry));
                if (favourite_buckets) favourite_buckets[i] = firmware_favourites::candidate_bucket(entry.sha256);
            }
            if (loading) loading->service();
        }
        return true;
    }
    const uint32_t strings_base = hub_catalog::hub3_records_end(info.hub3);
    hub_cache_validation::StringPoolSummary strings;
    if (!hub_cache_validation::scan_string_pool(
            file, strings_base, info.hub3.strings_size, &strings,
            HubLoadingUi::service_callback, loading) ||
        !file.seek(sizeof(Hub3Header))) return false;
    hub_availability::RepositoryWindow<1024> repositories;
    hub_availability::LocalSizeFilter local_sizes;
    const bool have_local_sizes = record_flags && collect_local_sizes(local_sizes, loading);
    for (uint32_t i = 0; i < info.count; ++i) {
        HubRecord record{};
        if (file.read(reinterpret_cast<uint8_t *>(&record), sizeof record) != sizeof record ||
            !valid_core_entry(record.entry) ||
            !hub_catalog::valid_hub3_record(record, info.hub3.strings_size) ||
            !hub_cache_validation::valid_string_offset(
                record.metadata.repo_offset, hub_catalog::NO_STRING,
                info.hub3.strings_size, strings) ||
            !hub_cache_validation::valid_string_offset(
                record.metadata.tag_offset, hub_catalog::NO_STRING,
                info.hub3.strings_size, strings) ||
            !hub_cache_validation::valid_string_offset(
                record.metadata.release_offset, hub_catalog::NO_STRING,
                info.hub3.strings_size, strings) ||
            !hub_cache_validation::valid_string_offset(
                record.metadata.asset_pkg_offset, hub_catalog::NO_STRING,
                info.hub3.strings_size, strings)) return false;
        if (record_flags) {
            char repo[97]{}, tag[97]{};
            if (hub_availability::needs_repository(record.entry, record.metadata) &&
                !repositories.read(file, strings_base, info.hub3.strings_size,
                                   record.metadata.repo_offset,
                                   sizeof(Hub3Header) + (i + 1) * sizeof(HubRecord), repo))
                return false;
            if (hub_availability::has_tag_metadata(record.metadata) &&
                !repositories.read(file, strings_base, info.hub3.strings_size,
                                   record.metadata.tag_offset,
                                   sizeof(Hub3Header) + (i + 1) * sizeof(HubRecord), tag))
                return false;
            const bool direct = hub_availability::direct_download(record.entry, record.metadata, repo, tag);
            // Preserve exact local-only availability checks even if enumeration is incomplete.
            const bool local = (!direct || !have_local_sizes || local_sizes.may_contain(record.entry.size)) &&
                               local_package_candidate(record.entry);
            record_flags[i] = hub_browse_index::base_flags(
                static_cast<uint8_t>(kind_to_cat(record.entry.kind)), direct, local);
            hub_browse_index::set_favourite(&record_flags[i], entry_favourite(record.entry));
            if (favourite_buckets) favourite_buckets[i] = firmware_favourites::candidate_bucket(record.entry.sha256);
        }
        if (loading) loading->service();
    }
    return true;
}

static bool valid_cache_path(const char *path, CacheInfo *info = nullptr,
                             uint8_t *record_flags = nullptr, HubLoadingUi *loading = nullptr) {
    if (!sd_ready() || !SD.exists(path)) return false;
    File file = SD.open(path, FILE_READ);
    CacheInfo inspected;
    const bool valid = inspect_cache(file, &inspected) &&
                       validate_cache_records(file, inspected, record_flags, loading);
    if (valid && info) *info = inspected;
    if (file) file.close();
    return valid;
}

static const char *usable_cache_path(CacheInfo *info = nullptr,
                                     uint8_t *record_flags = nullptr, HubLoadingUi *loading = nullptr) {
    if (valid_cache_path(INDEX_PATH, info, record_flags, loading)) return INDEX_PATH;
    invalidate_validated_cache();
    CacheInfo backup;
    if (!valid_cache_path(INDEX_BACKUP_PATH, &backup, record_flags, loading)) return nullptr;
    if (SD.exists(INDEX_PATH)) SD.remove(INDEX_PATH);
    if (SD.rename(INDEX_BACKUP_PATH, INDEX_PATH)) {
        if (valid_cache_path(INDEX_PATH, info, record_flags, loading)) return INDEX_PATH;
        invalidate_validated_cache();
        return nullptr;
    }
    if (info) *info = backup;
    return INDEX_BACKUP_PATH;
}

bool read_sd_category_entries(void (*observe)(void *, const HubEntry &),
                              void *observer_context,
                              void (*service)(void *), void *context) {
    if (!observe) return false;
    const uint32_t generation = sd_mount_generation();
    // Never call usable_cache_path: SD browsing must not repair or change
    // Hub files, mount media again, or trigger network activity.
    File file = SD.open(INDEX_PATH, FILE_READ);
    CacheInfo cache;
    if (!inspect_cache(file, &cache)) {
        if (file) file.close();
        return false;
    }
    static_assert(offsetof(HubRecord, entry) == 0, "Hub3 entries must start at record offset zero");
    const size_t record_size = cache.format == CACHE_HUB3 ? sizeof(HubRecord) : sizeof(HubEntry);
    const size_t header_size = cache.format == CACHE_HUB3 ? sizeof(Hub3Header) : sizeof(Hub2Header);
    // Batch contiguous reads instead of hundreds of individual SD reads.
    static constexpr uint8_t BATCH = 8;
    std::unique_ptr<uint8_t[]> buffer(new (std::nothrow) uint8_t[BATCH * record_size]);
    if (!buffer || !file.seek(header_size)) { file.close(); return false; }
    bool ok = true;
    for (uint32_t i = 0; ok && i < cache.count;) {
        const uint32_t remaining = cache.count - i;
        const uint32_t batch = remaining < BATCH ? remaining : BATCH;
        const size_t bytes = batch * record_size;
        if (file.read(buffer.get(), bytes) != bytes) { ok = false; break; }
        for (uint32_t j = 0; j < batch; ++j) {
            HubEntry entry{};
            memcpy(&entry, buffer.get() + j * record_size, sizeof entry);
            if (!valid_core_entry(entry)) { ok = false; break; }
            observe(observer_context, entry);
        }
        i += batch;
        if (service) service(context);
        delay(0);
    }
    file.close();
    return ok && sd_mount_generation() == generation;
}

bool read_sd_category_hints(firmware_category_ui::SdHints &hints,
                            void (*service)(void *), void *context) {
    return read_sd_category_entries(
        [](void *opaque, const HubEntry &entry) {
            static_cast<firmware_category_ui::SdHints *>(opaque)->observe(entry);
        }, &hints, service, context);
}

static bool read_cache_entry(File &file, const CacheInfo &info, uint32_t index, HubEntry *entry) {
    if (!entry || index >= info.count) return false;
    const uint32_t header_size = info.format == CACHE_HUB3 ? sizeof(Hub3Header) : sizeof(Hub2Header);
    const uint32_t record_size = info.format == CACHE_HUB3 ? sizeof(HubRecord) : sizeof(HubEntry);
    const uint32_t offset = header_size + index * record_size;
    if (!file.seek(offset)) return false;
    if (info.format == CACHE_HUB2)
        return file.read(reinterpret_cast<uint8_t *>(entry), sizeof(HubEntry)) == sizeof(HubEntry);
    HubRecord record{};
    if (file.read(reinterpret_cast<uint8_t *>(&record), sizeof record) != sizeof record ||
        !hub_catalog::valid_hub3_record(record, info.hub3.strings_size)) return false;
    *entry = record.entry;
    return true;
}

static bool read_cache_selection(File &file, const CacheInfo &info, uint32_t index,
                                 DownloadSelection *selection) {
    if (!selection || index >= info.count) return false;
    *selection = DownloadSelection{};
    if (info.format == CACHE_HUB2) {
        return read_cache_entry(file, info, index, &selection->entry);
    }
    const uint32_t offset = sizeof(Hub3Header) + index * sizeof(HubRecord);
    HubRecord record{};
    if (!file.seek(offset) ||
        file.read(reinterpret_cast<uint8_t *>(&record), sizeof record) != sizeof record ||
        !valid_core_entry(record.entry) ||
        !hub_catalog::valid_hub3_record(record, info.hub3.strings_size)) return false;
    hub_availability::RepositoryWindow<> repositories;
    if (record.metadata.repo_offset != hub_catalog::NO_STRING &&
        !repositories.read(file, hub_catalog::hub3_records_end(info.hub3),
                           info.hub3.strings_size, record.metadata.repo_offset,
                           offset + sizeof(HubRecord), selection->repository)) return false;
    if (hub_availability::has_release_tag(record.metadata) &&
        !repositories.read(file, hub_catalog::hub3_records_end(info.hub3),
                           info.hub3.strings_size, record.metadata.tag_offset,
                           offset + sizeof(HubRecord), selection->tag)) return false;
    selection->entry = record.entry;
    selection->metadata = record.metadata;
    return true;
}

static bool write_string(File &file, const char *value) {
    if (!value || !value[0]) return true;
    const size_t bytes = strlen(value) + 1;
    return file.write(reinterpret_cast<const uint8_t *>(value), bytes) == bytes;
}

static bool write_parsed_strings(File &file, const hub_catalog::ParsedEntry &entry) {
    return write_string(file, entry.repo) && write_string(file, entry.tag) &&
           ((entry.record.metadata.flags & hub_catalog::META_RELEASE_DERIVED) ||
            write_string(file, entry.release)) &&
           write_string(file, entry.asset_pkg);
}

static bool copy_file(File &source, File &destination, uint32_t expected) {
    uint8_t buffer[512];
    uint32_t copied = 0;
    while (copied < expected) {
        const size_t wanted = expected - copied < sizeof buffer ? expected - copied : sizeof buffer;
        const int got = source.read(buffer, wanted);
        if (got <= 0 || destination.write(buffer, got) != static_cast<size_t>(got)) return false;
        copied += static_cast<uint32_t>(got);
    }
    return copied == expected;
}

static bool promote_cache() {
    invalidate_validated_cache();
    struct PromotionFilesystem {
        bool valid_hub3(const char *path) {
            CacheInfo info;
            return valid_cache_path(path, &info) && info.format == CACHE_HUB3;
        }
        bool valid(const char *path) { return valid_cache_path(path); }
        bool exists(const char *path) { return SD.exists(path); }
        bool remove(const char *path) { return SD.remove(path); }
        bool rename(const char *from, const char *to) { return SD.rename(from, to); }
    } filesystem;
    return hub_cache_promotion::promote(filesystem, INDEX_TEMP_PATH, INDEX_PATH,
                                        INDEX_BACKUP_PATH);
}

// NVS is device-local, independent of SD insertion, deletion or replacement.
// Distinguish a genuinely absent key from a failed read or invalid value.
struct CatalogueAttemptStore {
    bool read(uint64_t &value) {
        nvs_handle_t handle;
        if (nvs_open("fm1hub", NVS_READWRITE, &handle) != ESP_OK) return false;
        const esp_err_t result = nvs_get_u64(handle, "cat_attempt", &value);
        nvs_close(handle);
        if (result == ESP_ERR_NVS_NOT_FOUND) {
            value = 0;
            return true;
        }
        return result == ESP_OK && value != 0;
    }

    bool write(uint64_t value) {
        nvs_handle_t handle;
        if (nvs_open("fm1hub", NVS_READWRITE, &handle) != ESP_OK) return false;
        const bool saved = nvs_set_u64(handle, "cat_attempt", value) == ESP_OK &&
                           nvs_commit(handle) == ESP_OK;
        nvs_close(handle);
        return saved;
    }
};

static void catalogue_update_notice(hub_catalog_update::Decision decision) {
    using namespace hub_catalog_update;
    const char *first = "Catalogue update unavailable";
    const char *second = "";
    char next_time[40] = {};
    switch (decision.status) {
        case WAIT:
            load_local_timezone();
            if (!format_next_attempt(decision.next_attempt_epoch, local_zone, next_time, sizeof next_time))
                format_wait(decision.remaining_seconds, next_time, sizeof next_time);
            first = "Next Catalogue Update available";
            second = next_time;
            break;
        case CLOCK_REQUIRED:
        case CLOCK_BEHIND:
            first = "Check network time";
            second = "Connect to Wi-Fi and try later.";
            break;
        case STORAGE_ERROR:
            first = "Update time unavailable";
            second = "Catalogue request not sent.";
            break;
        case READY:
            return;
    }
    ulog("Catalogue request blocked: %s %s", first, second);
    ui::hide_console();
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    ui_present::instrument_header("Update Catalogue");
    if (decision.status == WAIT && second == next_time) {
        const int y = total_entries == 0 ? 32 : 45;
        ui_present::text_center(inspector_fonts::BarlowMedium18, 120, y, first,
                                ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);
        ui_present::text_center(inspector_fonts::BarlowMedium18, 120, y + 22, second,
                                ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);
    } else {
        ui_present::fitted_text(inspector_fonts::BarlowMedium18, 8, 31, 224, first,
                                ui_present::COLOR_PALE_ORANGE, ui_present::COLOR_DARK_TEAL);
        ui_present::text_center(inspector_fonts::Barlow15, 120, 55, second,
                                ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);
    }
    if (total_entries == 0)
        ui_present::text_center(inspector_fonts::Barlow15, 120, 80, "No saved firmware list.",
                                ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);
    ui_present::instrument_action_bar({"BACK", nullptr, nullptr});
    lcd.endWrite();
    ui::wait_released();
    while (!ui::read_key()) delay(20);
    ui::wait_released();
}

static bool fetch_catalog() {
    CatalogueAttemptStore attempts;
    // When the clock is already valid, decline early without Wi-Fi or
    // disturbing the existing SD/RAM catalogue. After cold boot, network time
    // may be needed to determine whether a previously saved attempt has aged.
    const auto initial = hub_catalog_update::inspect(attempts, time(nullptr));
    if (initial.status != hub_catalog_update::READY &&
        initial.status != hub_catalog_update::CLOCK_REQUIRED &&
        initial.status != hub_catalog_update::CLOCK_BEHIND) {
        if (initial.status == hub_catalog_update::WAIT) refresh_local_timezone();
        catalogue_update_notice(initial);
        return false;
    }
    if (!ensure_secure_network()) {
        if (WiFi.status() == WL_CONNECTED && !system_time::valid(time(nullptr)))
            catalogue_update_notice({hub_catalog_update::CLOCK_REQUIRED, 0});
        return false;
    }
    // Recheck after time synchronisation and persist the attempt before any
    // request to the Hub. A failed NVS write cannot authorise a request.
    const auto reserved = hub_catalog_update::reserve(attempts, time(nullptr));
    if (reserved.status != hub_catalog_update::READY) {
        catalogue_update_notice(reserved);
        return false;
    }
    const bool use_sd = sd_ready();
    // Do not retain or allocate the no-SD fixed records or 6 KiB string arena
    // until after TLS has secured its contiguous handshake memory.
    free_ram_buf();
    refresh_local_timezone();
    invalidate_validated_cache();
    if (use_sd) usable_cache_path();

    HubTransferUi progress;
    progress.kind = hub_ui::TRANSFER_CATALOGUE;
    progress.name = "Firmware Hub Catalogue";
    progress.version = "Latest firmware listings";
    ui::clear_log();
    update_transfer_screen(&progress, hub_ui::TRANSFER_CONNECTING_HUB);
    ulog("Source: thefirmwarehub.com");
    ulog("GW: %s DNS: %s", WiFi.gatewayIP().toString().c_str(), WiFi.dnsIP(0).toString().c_str());
    IPAddress host_ip;
    int dns_rc = Network.hostByName("thefirmwarehub.com", host_ip);
    ulog("Host IP: %s (dns=%d)", host_ip.toString().c_str(), dns_rc);
    ulog("Daily catalogue attempt saved; fetching catalog.json...");

    WiFiClientSecure client;
    client.useBuiltinCACertBundle();
    client.setTimeout(25000);
    client.setHandshakeTimeout(20);
    HTTPClient http;
    int code = authenticated_get(client, http, CATALOG_URL);
    if (code != HTTP_CODE_OK) {
        report_https_failure("Catalog GET", code, client, http);
        http.end();
        acknowledge_transfer_failure(&progress, https_failure_message(code, client));
        return false;
    }
    if (!use_sd && !ensure_ram_buf()) {
        ulog("Not enough memory for the no-SD catalog cache.");
        http.end();
        acknowledge_transfer_failure(&progress, "Not enough memory to update the catalogue.");
        return false;
    }

    File idx;
    File strings;
    bool storage_ok = true;
    if (use_sd) {
        if (SD.exists(INDEX_TEMP_PATH)) SD.remove(INDEX_TEMP_PATH);
        if (SD.exists(STRINGS_TEMP_PATH)) SD.remove(STRINGS_TEMP_PATH);
        idx = SD.open(INDEX_TEMP_PATH, FILE_WRITE);
        strings = SD.open(STRINGS_TEMP_PATH, FILE_WRITE);
        Hub3Header header{hub_catalog::HUB3_MAGIC, hub_catalog::HUB3_VERSION,
                          sizeof(Hub3Header), sizeof(HubRecord), MAX_ENTRIES,
                          0, 0, 0, 0, 0};
        storage_ok = idx && strings &&
                     idx.write(reinterpret_cast<const uint8_t *>(&header), sizeof header) == sizeof header;
        if (!storage_ok) {
            if (idx) idx.close();
            if (strings) strings.close();
            SD.remove(INDEX_TEMP_PATH);
            SD.remove(STRINGS_TEMP_PATH);
            http.end();
            acknowledge_transfer_failure(&progress, "The SD card could not prepare the catalogue.");
            return false;
        }
    }

    int parsed_count = 0;
    ram_count = 0;
    ram_strings_used = 0;
    WiFiClient *stream = http.getStreamPtr();
    int total_len = http.getSize();
    int bytes_read = 0;

    hub_catalog::Parser parser;
    parser.reset();
    bool done_firmwares = false;
    bool parse_ok = true;
    char parse_error[96] = {};
    char line[1024];
    uint8_t net_buf[1024];
    size_t lpos = 0;

    auto process_line = [&](const char *ln) {
        if (done_firmwares || !parse_ok) return;
        hub_catalog::ParsedEntry parsed;
        const hub_catalog::ConsumeResult result = parser.consume_line(
            ln, &parsed, parse_error, sizeof parse_error);
        if (result == hub_catalog::CONSUME_ERROR) {
            parse_ok = false;
            return;
        }
        if (result == hub_catalog::CONSUME_DONE) {
            done_firmwares = true;
            return;
        }
        if (result != hub_catalog::CONSUME_ENTRY) return;
        if (parsed_count >= MAX_ENTRIES) {
            snprintf(parse_error, sizeof parse_error, "Catalogue exceeds the %d-entry limit", MAX_ENTRIES);
            parse_ok = false;
            return;
        }
        if (parsed.record.metadata.flags & hub_catalog::META_RELEASE_PRESENT) {
            if (hub_catalog::canonical_release(parsed.repo, parsed.tag, parsed.release))
                parsed.record.metadata.flags |= hub_catalog::META_RELEASE_DERIVED;
        }
        if (use_sd) {
            const uint32_t strings_size = strings.position();
            if (strings_size >= hub_catalog::NO_STRING ||
                !hub_catalog::assign_string_offsets(&parsed, static_cast<uint16_t>(strings_size), nullptr) ||
                !write_parsed_strings(strings, parsed) ||
                idx.write(reinterpret_cast<const uint8_t *>(&parsed.record), sizeof parsed.record) !=
                    sizeof parsed.record) {
                snprintf(parse_error, sizeof parse_error, "The SD card could not store the catalogue");
                storage_ok = false;
                parse_ok = false;
                return;
            }
        } else if (ram_count < MAX_RAM_ENTRIES) {
            uint16_t end_offset = 0;
            if (!hub_catalog::assign_string_offsets(&parsed, ram_strings_used, &end_offset) ||
                end_offset > hub_catalog::RAM_STRING_ARENA_SIZE) {
                snprintf(parse_error, sizeof parse_error, "The no-SD catalogue cache is full");
                parse_ok = false;
                return;
            }
            char *destination = ram_strings + ram_strings_used;
            auto store = [&](const char *value) {
                if (!value || !value[0]) return;
                const size_t bytes = strlen(value) + 1;
                memcpy(destination, value, bytes);
                destination += bytes;
            };
            store(parsed.repo);
            store(parsed.tag);
            if (!(parsed.record.metadata.flags & hub_catalog::META_RELEASE_DERIVED)) store(parsed.release);
            store(parsed.asset_pkg);
            ram_strings_used = end_offset;
            ram_entries[ram_count++] = parsed.record;
        }
        ++parsed_count;
    };

    uint32_t last_ui = 0;
    uint32_t last_data = millis();
    bool stream_timed_out = false;
    update_transfer_screen(&progress, hub_ui::TRANSFER_DOWNLOADING, 0,
                           total_len > 0 ? static_cast<uint32_t>(total_len) : 0);
    while ((http.connected() || stream->available() > 0) &&
           (total_len <= 0 || bytes_read < total_len)) {
        int avail = stream->available();
        if (avail <= 0) {
            if (millis() - last_data > 15000) {
                stream_timed_out = true;
                break;
            }
            if (millis() - last_ui > 250) {
                last_ui = millis();
                update_transfer_screen(&progress, hub_ui::TRANSFER_DOWNLOADING,
                                       static_cast<uint32_t>(bytes_read),
                                       total_len > 0 ? static_cast<uint32_t>(total_len) : 0);
            }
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
            } else if (c != '\r') {
                if (lpos + 1 < sizeof(line)) line[lpos++] = c;
                else {
                    snprintf(parse_error, sizeof parse_error, "Catalogue line exceeds the parser limit");
                    parse_ok = false;
                }
            }
        }
        if (millis() - last_ui > 250) {
            last_ui = millis();
            update_transfer_screen(&progress, hub_ui::TRANSFER_DOWNLOADING,
                                   static_cast<uint32_t>(bytes_read),
                                   total_len > 0 ? static_cast<uint32_t>(total_len) : 0);
        }
    }
    if (parse_ok && !done_firmwares && lpos > 0) {
        line[lpos] = 0;
        process_line(line);
    }

    update_transfer_screen(&progress, hub_ui::TRANSFER_FINALISING,
                           static_cast<uint32_t>(bytes_read),
                           total_len > 0 ? static_cast<uint32_t>(total_len) : 0);
    if (parse_ok && !parser.finish(parse_error, sizeof parse_error)) parse_ok = false;
    if (parse_ok && (stream_timed_out || (total_len > 0 && bytes_read != total_len))) {
        snprintf(parse_error, sizeof parse_error, "Catalogue download ended before completion");
        parse_ok = false;
    }
    if (!use_sd && parsed_count > MAX_RAM_ENTRIES) parsed_count = ram_count;
    if (use_sd) {
        const uint32_t strings_size = strings ? strings.position() : 0;
        if (strings) strings.close();
        if (parse_ok && storage_ok) {
            File strings_read = SD.open(STRINGS_TEMP_PATH, FILE_READ);
            storage_ok = strings_read && copy_file(strings_read, idx, strings_size);
            if (strings_read) strings_read.close();
        }
        Hub3Header header{hub_catalog::HUB3_MAGIC, hub_catalog::HUB3_VERSION,
                          sizeof(Hub3Header), sizeof(HubRecord), MAX_ENTRIES,
                          static_cast<uint32_t>(parsed_count), strings_size,
                          hub_catalog::HUB3_COMPLETE, 0, 0};
        storage_ok = storage_ok && idx && idx.seek(0) &&
                     idx.write(reinterpret_cast<const uint8_t *>(&header), sizeof header) == sizeof header;
        if (idx) idx.close();
        SD.remove(STRINGS_TEMP_PATH);
        if (!parse_ok || !storage_ok || parsed_count <= 0 || !promote_cache()) {
            SD.remove(INDEX_TEMP_PATH);
            parse_ok = false;
            if (!parse_error[0])
                snprintf(parse_error, sizeof parse_error, "The catalogue cache could not be completed");
        }
    }
    http.end();

    if (!parse_ok || parsed_count <= 0) {
        if (!use_sd) {
            free_ram_buf();
            total_entries = 0;
            view_count = 0;
            memset(cat_counts, 0, sizeof cat_counts);
        }
        ulog("Catalogue update rejected: %s", parse_error[0] ? parse_error : "no usable entries");
        acknowledge_transfer_failure(&progress, "The catalogue could not be updated.");
        return false;
    }
    ulog("Indexed %d FM-1 firmwares!", parsed_count);
    update_transfer_screen(&progress, hub_ui::TRANSFER_COMPLETE,
                           static_cast<uint32_t>(bytes_read),
                           total_len > 0 ? static_cast<uint32_t>(total_len) : 0);
    delay(500);
    return true;
}

static bool entry_matches_search(const HubEntry &entry) {
    return hub_ui::matches_search(entry, search_q);
}

static bool refresh_search_index(HubLoadingUi *loading = nullptr) {
    if (!browse_index_valid) return false;
    if (strcmp(browse_index_search, search_q) == 0) return true;
    if (!search_q[0]) {
        for (uint16_t i = 0; i < browse_index_count; ++i)
            hub_browse_index::set_search_match(&browse_index[i], true);
        browse_index_search[0] = 0;
        return true;
    }

    if (browse_index_sd) {
        CacheInfo cache;
        const char *cache_path = nullptr;
        if (!current_validated_cache(&cache_path, &cache) ||
            !current_sd_browse_index(cache)) return false;
        File file = SD.open(cache_path, FILE_READ);
        if (!file) {
            fail_validated_cache_access();
            return false;
        }
        const uint32_t header_size = cache.format == CACHE_HUB3
                                         ? sizeof(Hub3Header) : sizeof(Hub2Header);
        if (!file.seek(header_size)) {
            file.close();
            fail_validated_cache_access();
            return false;
        }
        for (uint16_t i = 0; i < browse_index_count; ++i) {
            HubEntry entry{};
            bool read_ok = false;
            if (cache.format == CACHE_HUB2) {
                read_ok = file.read(reinterpret_cast<uint8_t *>(&entry), sizeof entry) ==
                          sizeof entry;
            } else {
                HubRecord record{};
                read_ok = file.read(reinterpret_cast<uint8_t *>(&record), sizeof record) ==
                          sizeof record;
                entry = record.entry;
            }
            if (!read_ok || !valid_core_entry(entry)) {
                file.close();
                fail_validated_cache_access();
                return false;
            }
            hub_browse_index::set_search_match(&browse_index[i],
                                                entry_matches_search(entry));
            if (loading) loading->service();
        }
        file.close();
    } else {
        if (!ram_entries || browse_index_count != ram_count) {
            invalidate_browse_index();
            return false;
        }
        for (uint16_t i = 0; i < browse_index_count; ++i) {
            hub_browse_index::set_search_match(
                &browse_index[i], entry_matches_search(ram_entries[i].entry));
        }
    }
    snprintf(browse_index_search, sizeof browse_index_search, "%s", search_q);
    return true;
}

// Collect the selected sort's keys in one sequential pass, then release the
// temporary workspace. Filtering and category changes reuse the raw order.
static hub_sort::BuildResult build_sort_order(hub_sort::Mode mode, HubLoadingUi *loading = nullptr) {
    if (!browse_index_valid) return hub_sort::BUILT;  // preference for a future catalogue
    if (!browse_index_sd) {
        if (!ram_entries || browse_index_count != ram_count) {
            fail_validated_cache_access();
            return hub_sort::READ_FAILED;
        }
        if (sorted_order.valid(mode, browse_index_count)) return hub_sort::BUILT;
        return sorted_order.build(mode, browse_index_count,
            [](uint16_t i, HubRecord *record) { *record = ram_entries[i]; return true; });
    }
    CacheInfo cache;
    const char *path = nullptr;
    if (!current_validated_cache(&path, &cache) || !current_sd_browse_index(cache)) {
        fail_validated_cache_access();
        return hub_sort::READ_FAILED;
    }
    if (sorted_order.valid(mode, browse_index_count)) return hub_sort::BUILT;
    File file = SD.open(path, FILE_READ);
    const bool legacy = cache.format == CACHE_HUB2;
    if (!file || !file.seek(legacy ? sizeof(Hub2Header) : sizeof(Hub3Header))) {
        if (file) file.close();
        fail_validated_cache_access();
        return hub_sort::READ_FAILED;
    }
    const hub_sort::BuildResult result = sorted_order.build(mode, browse_index_count,
        [&](uint16_t, HubRecord *record) {
            if (loading) loading->service();
            if (legacy) {
                return file.read(reinterpret_cast<uint8_t *>(&record->entry), sizeof(HubEntry)) ==
                           sizeof(HubEntry) && valid_core_entry(record->entry);
            }
            return file.read(reinterpret_cast<uint8_t *>(record), sizeof(HubRecord)) ==
                       sizeof(HubRecord) && valid_core_entry(record->entry) &&
                   hub_catalog::valid_hub3_record(*record, cache.hub3.strings_size);
        });
    file.close();
    if (result == hub_sort::READ_FAILED) fail_validated_cache_access();
    return result;
}

static void sort_notice(const char *message, const char *detail) {
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    ui_present::instrument_header("Sort By");
    ui_present::instrument_body_line(39, message, ui_present::COLOR_WARNING);
    ui_present::fitted_text(inspector_fonts::Barlow15, 8, 69, 224, detail,
                            ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);
    ui_present::instrument_action_bar({"BACK", nullptr, nullptr});
    lcd.endWrite();
    ui::wait_released();
    while (!ui::read_key()) delay(20);
    ui::wait_released();
}

static void apply_browse_index(CatId cat) {
    total_entries = 0;
    view_count = 0;
    memset(cat_counts, 0, sizeof(cat_counts));
    if (!browse_index_valid) return;
    total_entries = browse_index_count;
    const bool sorted = sorted_order.valid(sort_mode, browse_index_count);
    for (uint16_t position = 0; position < browse_index_count; ++position) {
        const uint16_t i = sorted ? sorted_order.at(position) : position;
        const uint8_t flags = browse_index[i];
        if (!hub_browse_index::included(flags, CAT_ALL, installable_only, search_q[0], favourites_only))
            continue;
        const CatId entry_cat = static_cast<CatId>(flags & hub_browse_index::CATEGORY_MASK);
        cat_counts[CAT_ALL]++;
        cat_counts[entry_cat]++;
        if (cat == CAT_ALL || entry_cat == cat) view_idx[view_count++] = i;
    }
}

static void refresh_sorted_view(CatId cat, HubLoadingUi *loading = nullptr) {
    if (!refresh_search_index(loading)) {
        fail_validated_cache_access();
        return;
    }
    if (!sort_memory_failure) {
        const hub_sort::BuildResult result = build_sort_order(sort_mode, loading);
        if (result == hub_sort::READ_FAILED) {
            sort_notice("Could not read catalogue", "Update catalogue or check SD card.");
            return;
        }
        if (result == hub_sort::NO_MEMORY) {
            sort_memory_failure = true;
            sort_notice("Not enough memory to sort", "Using catalogue order for now.");
        }
    }
    apply_browse_index(cat);
}

static void establish_ram_browse_index() {
    invalidate_browse_index();
    if (!ram_entries || ram_count <= 0) return;
    browse_index_count = static_cast<uint16_t>(ram_count);
    for (uint16_t i = 0; i < browse_index_count; ++i) {
        const HubRecord &record = ram_entries[i];
        const uint16_t offset = record.metadata.repo_offset;
        const char *repo = "";
        if (ram_strings && offset < ram_strings_used &&
            memchr(ram_strings + offset, 0, ram_strings_used - offset))
            repo = ram_strings + offset;
        const uint16_t tag_offset = record.metadata.tag_offset;
        const char *tag = "";
        if (ram_strings && tag_offset < ram_strings_used &&
            memchr(ram_strings + tag_offset, 0, ram_strings_used - tag_offset))
            tag = ram_strings + tag_offset;
        browse_index[i] = hub_browse_index::base_flags(
            static_cast<uint8_t>(kind_to_cat(record.entry.kind)),
            hub_availability::direct_download(record.entry, record.metadata, repo, tag));
        hub_browse_index::set_favourite(&browse_index[i], entry_favourite(record.entry));
    }
    browse_index_sd = false;
    browse_index_valid = true;
}

static void rebuild_view(CatId cat) {
    if (browse_index_valid && !browse_index_sd) {
        refresh_sorted_view(cat);
        return;
    }
    CacheInfo cache;
    const char *cache_path = nullptr;
    if (current_validated_cache(&cache_path, &cache) && current_sd_browse_index(cache)) {
        refresh_sorted_view(cat);
        return;
    }

    // Only show the waiting screen when establishing a new view. Ordinary
    // category/filter operations use the existing index and never draw it.
    HubLoadingUi loading;
    loading.begin();
    invalidate_browse_index();
    cache_path = usable_cache_path(&cache, browse_index, &loading);
    const uint32_t validated_ms = millis();
    if (cache_path) {
        release_ram_storage();
        browse_index_count = static_cast<uint16_t>(cache.count);
        browse_index_generation = sd_mount_generation();
        browse_index_sd = true;
        browse_index_valid = true;
        browse_index_search[0] = 0;
        validated_cache.establish(cache_path, cache, browse_index_generation);
        refresh_sorted_view(cat, &loading);
        ulog("Hub list: validate/index %lu ms, sort/view %lu ms",
             static_cast<unsigned long>(validated_ms - loading.started_ms),
             static_cast<unsigned long>(millis() - validated_ms));
        return;
    }
    if (!browse_index_valid || browse_index_sd || browse_index_count != ram_count)
        establish_ram_browse_index();
    refresh_sorted_view(cat, &loading);
}

static bool read_selection(int raw_idx, DownloadSelection *out) {
    if (!out) return false;
    CacheInfo cache;
    const char *cache_path = nullptr;
    if (current_validated_cache(&cache_path, &cache)) {
        File idx = SD.open(cache_path, FILE_READ);
        if (!idx) {
            fail_validated_cache_access();
            return false;
        }
        const bool ok = raw_idx >= 0 &&
                         read_cache_selection(idx, cache, static_cast<uint32_t>(raw_idx), out);
        idx.close();
        if (!ok) fail_validated_cache_access();
        return ok;
    }
    if (!ram_entries || raw_idx < 0 || raw_idx >= ram_count) return false;
    *out = DownloadSelection{};
    out->entry = ram_entries[raw_idx].entry;
    out->metadata = ram_entries[raw_idx].metadata;
    const uint16_t offset = out->metadata.repo_offset;
    if (offset != hub_catalog::NO_STRING) {
        if (!ram_strings || offset >= ram_strings_used) return false;
        const size_t available = ram_strings_used - offset;
        if (!memchr(ram_strings + offset, 0, available)) return false;
        if (strlen(ram_strings + offset) < sizeof out->repository)
            snprintf(out->repository, sizeof out->repository, "%s", ram_strings + offset);
    }
    const uint16_t tag_offset = out->metadata.tag_offset;
    if (hub_availability::has_release_tag(out->metadata)) {
        if (!ram_strings || tag_offset >= ram_strings_used ||
            !memchr(ram_strings + tag_offset, 0, ram_strings_used - tag_offset)) return false;
        if (strlen(ram_strings + tag_offset) < sizeof out->tag)
            snprintf(out->tag, sizeof out->tag, "%s", ram_strings + tag_offset);
    }
    return true;
}

bool lookup_package_identity(const char *sha256, backup_metadata::Identity *identity) {
    if (identity) *identity = backup_metadata::Identity{};
    if (!identity || !sha256 || strlen(sha256) != 64) return false;
    CacheInfo cache;
    const char *cache_path = usable_cache_path(&cache);
    if (cache_path) {
        File idx = SD.open(cache_path, FILE_READ);
        if (!idx) return false;
        for (uint32_t i = 0; i < cache.count; ++i) {
            HubEntry entry{};
            if (!read_cache_entry(idx, cache, i, &entry)) break;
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
        const HubEntry &entry = ram_entries[i].entry;
        if (strcasecmp(entry.sha256, sha256) != 0) continue;
        identity->known = entry.name[0] != 0;
        identity->version_known = entry.version[0] != 0;
        snprintf(identity->name, sizeof identity->name, "%s", entry.name);
        snprintf(identity->version, sizeof identity->version, "%s", entry.version);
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

// Recompute only favourite bits using the established validated descriptor.
// No revalidation, repository lookups, download probes or sort rebuild.
static bool refresh_favourite_bits(const HubEntry &changed, HubLoadingUi &loading) {
    if (!browse_index_valid) return false;
    if (!browse_index_sd) {
        if (!ram_entries || browse_index_count != ram_count) return false;
        for (uint16_t i = 0; i < browse_index_count; ++i)
            hub_browse_index::set_favourite(&browse_index[i], entry_favourite(ram_entries[i].entry));
        return true;
    }
    CacheInfo cache;
    const char *path = nullptr;
    if (!current_validated_cache(&path, &cache) || !current_sd_browse_index(cache)) return false;
    File file = SD.open(path, FILE_READ);
    if (!file) return false;
    if (favourite_buckets) {
        const uint8_t bucket = firmware_favourites::candidate_bucket(changed.sha256);
        bool ok = true;
        for (uint16_t i = 0; ok && i < browse_index_count; ++i) {
            if (favourite_buckets[i] != bucket) continue;
            HubEntry entry{};
            ok = read_cache_entry(file, cache, i, &entry) && valid_core_entry(entry);
            if (ok) hub_browse_index::set_favourite(&browse_index[i], entry_favourite(entry));
            loading.service();
        }
        file.close();
        return ok && current_sd_browse_index(cache);
    }
    // Allocation failure falls back to the original sequential refresh.
    bool ok = file.seek(cache.format == CACHE_HUB2 ? sizeof(Hub2Header) : sizeof(Hub3Header));
    for (uint16_t i = 0; ok && i < browse_index_count; ++i) {
        HubRecord record{};
        const size_t bytes = cache.format == CACHE_HUB2 ? sizeof(HubEntry) : sizeof(HubRecord);
        ok = file.read(reinterpret_cast<uint8_t *>(&record), bytes) == bytes &&
             valid_core_entry(record.entry);
        if (ok) hub_browse_index::set_favourite(&browse_index[i], entry_favourite(record.entry));
        if ((i & 31) == 31) delay(0);
        loading.service();
    }
    file.close();
    return ok && current_sd_browse_index(cache);
}

static void favourite_notice(const char *message) {
    ui::clear_log();
    ui::console("Favourites", ui::ORANGE);
    ulog("%s", message);
    ui::status("Any key: back");
    ui::wait_released();
    while (!ui::read_key()) delay(20);
    ui::wait_released();
}

static void toggle_hub_favourite(CatId cat, uint16_t raw) {
    HubLoadingUi loading;
    loading.begin("Firmware Hub", "Updating favourite...");
    DownloadSelection selection;
    if (!favourites || !read_selection(raw, &selection)) {
        favourite_notice("Favourite storage or catalogue unavailable.");
        return;
    }
    uint8_t digest[32];
    firmware_favourites::NvsBackend backend;
    if (!firmware_favourites::parse_digest(selection.entry.sha256, digest) || !backend.begin()) {
        favourite_notice("Could not save favourite.");
        return;
    }
    using namespace firmware_favourites;
    const uint32_t size = selection.entry.size;
    const Result result = favourites->has(size, digest)
        ? favourites->remove(backend, size, digest)
        : favourites->add(backend, size, digest);
    if (result != SAVED && result != REMOVED)
        favourite_notice(result == FULL ? "32 favourites saved. Remove one first."
                                        : "Could not change favourite.");
    if (result != SAVED && result != REMOVED) loading.begin();
    if (!refresh_favourite_bits(selection.entry, loading)) {
        invalidate_validated_cache();
        rebuild_view(cat);
    } else apply_browse_index(cat);
}

static bool set_favourites_only(CatId cat, bool enabled) {
    if (enabled && !favourites) {
        favourite_notice("Favourite storage unavailable.");
        return false;
    }
    favourites_only = enabled;
    apply_browse_index(cat);
    return true;
}

static void draw_category_menu(int sel) {
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    char title[64];
    hub_ui::format_hub_title(search_q, title, sizeof title);
    if (favourites_only) {
        if (search_q[0]) snprintf(title, sizeof title, "Fav: %s", search_q);
        else snprintf(title, sizeof title, "Hub Favourites");
    }
    ui_present::instrument_header(title);

    for (int i = 0; i < CAT_COUNT; i++) {
        int col = i % 3;
        int row = i / 3;
        int x = hub_ui::CATEGORY_TILE_X + col * (hub_ui::CATEGORY_TILE_WIDTH + hub_ui::CATEGORY_TILE_X_GAP);
        int y = hub_ui::CATEGORY_TILE_Y + row * (hub_ui::CATEGORY_TILE_HEIGHT + hub_ui::CATEGORY_TILE_Y_GAP);
        char count[8];
        snprintf(count, sizeof count, "%d", cat_counts[i]);
        ui_present::instrument_tile(x, y, hub_ui::CATEGORY_TILE_WIDTH, hub_ui::CATEGORY_TILE_HEIGHT,
                                    hub_ui::category_name(i), count, i == sel,
                                    firmware_category_ui::tile_icon(i));
    }

    ui_present::instrument_action_bar(hub_ui::actions(hub_ui::CONTEXT_CATEGORIES));
    lcd.endWrite();
}

static void draw_options_menu(const hub_ui::OptionsState &state) {
    const bool search_active = search_q[0] != 0;
    const uint8_t item_count = hub_ui::options_item_count(search_active);
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    ui_present::instrument_header("Hub Options");
    for (uint8_t row = 0; row < hub_ui::OPTIONS_VISIBLE_ROWS; ++row) {
        const uint8_t item = state.first_visible + row;
        if (item >= item_count) break;
        const int y = hub_ui::BROWSER_LIST_Y +
                      row * (hub_ui::BROWSER_ROW_HEIGHT + hub_ui::BROWSER_ROW_GAP);
        const bool selected = item == state.selection;
        ui_present::list_row(5, y, 230, hub_ui::BROWSER_ROW_HEIGHT,
                             hub_ui::option_label(item, search_active), selected,
                             ui_present::ICON_NONE,
                             hub_ui::is_sort_option(item, search_active)
                                 ? (favourites_only ? "Favourites" :
                                    sort_memory_failure ? "Catalogue order" : hub_ui::sort_label(sort_mode))
                                 : nullptr);
        if (hub_ui::is_filter_option(item, search_active)) {
            const uint16_t color = selected ? ui_present::COLOR_SELECTED_TEXT
                                            : ui_present::COLOR_PALE_ORANGE;
            const int x = 211;
            const int cy = y + 5;
            lcd.drawRect(x, cy, 14, 14, color);
            if (installable_only) {
                lcd.drawLine(x + 3, cy + 7, x + 6, cy + 10, color);
                lcd.drawLine(x + 6, cy + 10, x + 11, cy + 3, color);
            }
        }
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
    fetch_catalog();
    rebuild_view(cat);
}

static hub_ui::SearchOutcome search_firmware() {
    char editing[sizeof search_q];
    snprintf(editing, sizeof editing, "%s", search_q);
    const bool accepted = prompt_text("Search Firmware", "Names, versions and descriptions", "SEARCH",
                                      editing, sizeof editing, false);
    return hub_ui::submit_search(search_q, sizeof search_q, editing, accepted);
}

static void clear_search(CatId cat) {
    hub_ui::clear_search(search_q, sizeof search_q);
    rebuild_view(cat);
}

static void toggle_firmware_filter(CatId cat) {
    const bool next = !installable_only;
    Preferences prefs;
    bool saved = false;
    if (prefs.begin("fm1hub", false)) {
        saved = prefs.putBool("installable", next) != 0;
        prefs.end();
    }
    if (!saved) {
        ui::clear_log();
        ulog("Could not save your preference.");
        ui::status("Any key: back");
        ui::wait_released();
        while (!ui::read_key()) delay(20);
        return;
    }
    installable_only = next;
    rebuild_view(cat);
}

static void draw_sort_menu(const hub_ui::ListState &state) {
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    ui_present::instrument_header("Sort By");
    for (uint8_t row = 0; row < hub_ui::OPTIONS_VISIBLE_ROWS; ++row) {
        const uint16_t item = state.first_visible + row;
        if (item >= hub_ui::SORT_MENU_COUNT) break;
        const int y = hub_ui::BROWSER_LIST_Y +
                      row * (hub_ui::BROWSER_ROW_HEIGHT + hub_ui::BROWSER_ROW_GAP);
        const bool selected = item == state.selection;
        ui_present::list_row(5, y, 230, hub_ui::BROWSER_ROW_HEIGHT,
                             hub_ui::sort_menu_label(item), selected);
        if (favourites_only ? item == hub_sort::MODE_COUNT : item == sort_mode && !sort_memory_failure) {
            const uint16_t color = selected ? ui_present::COLOR_SELECTED_TEXT
                                            : ui_present::COLOR_PALE_ORANGE;
            lcd.drawLine(214, y + 12, 217, y + 15, color);
            lcd.drawLine(217, y + 15, 222, y + 8, color);
        }
        if (!selected) lcd.drawFastHLine(10, y + hub_ui::BROWSER_ROW_HEIGHT - 1, 220,
                                        ui_present::COLOR_TEAL_DIVIDER);
    }
    if (hub_ui::has_above(state))
        lcd.fillTriangle(237, 28, 233, 33, 239, 33, ui_present::COLOR_PALE_ORANGE);
    if (hub_ui::has_below(state, hub_ui::SORT_MENU_COUNT, hub_ui::OPTIONS_VISIBLE_ROWS))
        lcd.fillTriangle(237, 104, 233, 99, 239, 99, ui_present::COLOR_PALE_ORANGE);
    ui_present::instrument_action_bar(hub_ui::actions(hub_ui::CONTEXT_OPTIONS));
    lcd.endWrite();
}

static bool choose_sort_order(CatId cat) {
    hub_ui::ListState state;
    state.selection = favourites_only ? static_cast<uint16_t>(hub_sort::MODE_COUNT)
                                      : static_cast<uint16_t>(sort_mode);
    if (state.selection >= hub_ui::OPTIONS_VISIBLE_ROWS)
        state.first_visible = state.selection - hub_ui::OPTIONS_VISIBLE_ROWS + 1;
    draw_sort_menu(state);
    ui::wait_released();
    for (;;) {
        const int key = ui::read_navigation_key();
        if (!key) { delay(15); continue; }
        const hub_ui::Input input = hub_ui::map_key(hub_ui::CONTEXT_OPTIONS, key);
        if (input == hub_ui::INPUT_BACK) {
            ui::wait_released();
            return false;
        }
        if (input == hub_ui::INPUT_UP || input == hub_ui::INPUT_DOWN) {
            if (hub_ui::move_list(&state, hub_ui::SORT_MENU_COUNT,
                                  input == hub_ui::INPUT_UP ? -1 : 1,
                                  hub_ui::OPTIONS_VISIBLE_ROWS)) draw_sort_menu(state);
            continue;
        }
        if (input != hub_ui::INPUT_SELECT) continue;
        if (state.selection == hub_sort::MODE_COUNT) return set_favourites_only(cat, true);
        const hub_sort::Mode next = static_cast<hub_sort::Mode>(state.selection);
        if (next == sort_mode && !sort_memory_failure) return set_favourites_only(cat, false);
        const hub_sort::BuildResult result = build_sort_order(next);
        if (result != hub_sort::BUILT) {
            if (result == hub_sort::NO_MEMORY)
                sort_notice("Not enough memory to sort", "Previous order retained.");
            else sort_notice("Could not read catalogue", "Update catalogue or check SD card.");
            return false;
        }
        sort_mode = next;
        favourites_only = false;
        sort_memory_failure = false;
        Preferences prefs;
        bool saved = false;
        if (prefs.begin("fm1hub", false)) {
            saved = prefs.putUChar("sort_order", static_cast<uint8_t>(sort_mode)) != 0;
            prefs.end();
        }
        if (!saved) sort_notice("Could not save sort order", "Using this order until restart.");
        apply_browse_index(cat);
        return true;
    }
}

static void configure_hub_wifi(CatId cat) {
    if (wifi_setup_ui()) {
        fetch_catalog();
        rebuild_view(cat);
    }
}

// True requests the All-category results browser; false returns to the grid.
static bool show_options(CatId cat) {
    bool search_active = search_q[0] != 0;
    hub_ui::OptionsState state = hub_ui::initial_options_state(search_active);
    draw_options_menu(state);
    ui::wait_released();
    for (;;) {
        const int key = ui::read_navigation_key();
        if (!key) {
            delay(15);
            continue;
        }
        hub_ui::OptionAction action = hub_ui::OPTION_ACTION_NONE;
        const hub_ui::OptionEffect effect = hub_ui::options_transition(
            &state, hub_ui::map_key(hub_ui::CONTEXT_OPTIONS, key), search_active, &action);
        if (effect == hub_ui::OPTION_EFFECT_BACK) {
            ui::wait_released();
            return false;
        }
        if (effect == hub_ui::OPTION_EFFECT_REDRAW) {
            draw_options_menu(state);
            continue;
        }
        if (effect != hub_ui::OPTION_EFFECT_SELECT) continue;
        if (action == hub_ui::OPTION_ACTION_UPDATE_CATALOGUE) {
            update_catalogue(cat);
        } else if (action == hub_ui::OPTION_ACTION_SEARCH_FIRMWARE ||
                   action == hub_ui::OPTION_ACTION_EDIT_SEARCH) {
            const hub_ui::SearchOutcome outcome = search_firmware();
            if (outcome == hub_ui::SEARCH_RESULTS) return true;
            if (outcome == hub_ui::SEARCH_CLEARED) {
                rebuild_view(cat);
                return false;
            }
        } else if (action == hub_ui::OPTION_ACTION_CLEAR_SEARCH) {
            clear_search(cat);
        } else if (action == hub_ui::OPTION_ACTION_SORT_BY) {
            if (choose_sort_order(cat)) {
                ui::wait_released();
                return false;
            }
        } else if (action == hub_ui::OPTION_ACTION_TOGGLE_FILTER) {
            toggle_firmware_filter(cat);
        } else if (action == hub_ui::OPTION_ACTION_WIFI_SETTINGS) {
            configure_hub_wifi(cat);
        } else if (action == hub_ui::OPTION_ACTION_HELP) {
            help_ui::run(hub_ui::help_topic(hub_ui::CONTEXT_OPTIONS));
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
        snprintf(status, sizeof status, "%u/%d",
                 static_cast<unsigned>(state.selection + 1), view_count);
    } else {
        snprintf(status, sizeof status, "0/0");
    }
    char title[64];
    hub_ui::format_browser_title(cat, sort_mode, sort_memory_failure, search_q, title, sizeof title);
    if (favourites_only) {
        if (search_q[0]) snprintf(title, sizeof title, "Fav: %s", search_q);
        else snprintf(title, sizeof title, "%s Favourites", hub_ui::category_name(cat));
    }
    const hub_ui::BrowserHeaderLayout layout = hub_ui::browser_header_layout(title, static_cast<uint16_t>(view_count));
    ui_present::instrument_browser_header(title, layout.show_position ? status : nullptr, layout.compact);

    if (view_count == 0) {
        ui_present::instrument_body_line(38,
            total_entries == 0 ? "No catalog loaded." :
            favourites_only ? "No matching favourites." : "No matching firmwares.");
        ui_present::instrument_body_line(64,
            favourites_only ? "5 Options: Show All" :
            search_q[0] && total_entries > 0 ? "S searches; C filters." : "U updates; C toggles filter.",
            ui_present::COLOR_PALE_TEAL);
        ui_present::instrument_action_bar(hub_ui::actions(hub_ui::CONTEXT_BROWSER));
        lcd.endWrite();
        return;
    }

    CacheInfo cache;
    const char *cache_path = nullptr;
    File idx;
    bool use_sd = current_validated_cache(&cache_path, &cache);
    if (use_sd) {
        idx = SD.open(cache_path, FILE_READ);
        if (!idx) {
            fail_validated_cache_access();
            use_sd = false;
        }
    }

    for (int i = 0; i < hub_ui::BROWSER_VISIBLE_ROWS && state.first_visible + i < view_count; i++) {
        HubEntry e{};
        int raw = view_idx[state.first_visible + i];
        if (use_sd && idx) {
            if (!read_cache_entry(idx, cache, static_cast<uint32_t>(raw), &e)) {
                fail_validated_cache_access();
                use_sd = false;
            }
        } else if (ram_entries && raw < ram_count) {
            e = ram_entries[raw].entry;
        }
        const int y = hub_ui::BROWSER_LIST_Y + i * (hub_ui::BROWSER_ROW_HEIGHT + hub_ui::BROWSER_ROW_GAP);
        const bool active = state.first_visible + i == state.selection;
        ui_present::list_row(5, y, 230, hub_ui::BROWSER_ROW_HEIGHT, e.name, active,
                             firmware_category_ui::row_icon(firmware_category_ui::kind_icon(e.kind),
                                 hub_browse_index::favourite(browse_index[raw])), hub_ui::browser_row_secondary(
                                 e.kind, hub_browse_index::available(browse_index[raw]),
                                 hub_browse_index::on_sd(browse_index[raw])));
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

static bool hash_file_matches(const char *path, const HubEntry &entry) {
    if (!path || !SD.exists(path)) return false;
    File file = SD.open(path, FILE_READ);
    if (!file || file.size() != entry.size) {
        if (file) file.close();
        return false;
    }
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    mbedtls_sha256_starts(&sha, 0);
    uint8_t buffer[2048];
    uint32_t total = 0;
    bool ok = true;
    while (total < entry.size) {
        const size_t wanted = entry.size - total < sizeof buffer
                                  ? entry.size - total : sizeof buffer;
        const int got = file.read(buffer, wanted);
        if (got <= 0) {
            ok = false;
            break;
        }
        mbedtls_sha256_update(&sha, buffer, got);
        total += static_cast<uint32_t>(got);
    }
    file.close();
    uint8_t digest[32];
    mbedtls_sha256_finish(&sha, digest);
    mbedtls_sha256_free(&sha);
    if (!ok || total != entry.size) return false;
    char hex[65];
    for (int i = 0; i < 32; ++i) snprintf(hex + i * 2, 3, "%02x", digest[i]);
    return strcasecmp(hex, entry.sha256) == 0;
}

static bool promote_firmware_file(const char *temporary, const char *destination,
                                  const HubEntry &entry) {
    char previous[144];
    const int written = snprintf(previous, sizeof previous, "%s.previous", destination);
    if (written <= 0 || static_cast<size_t>(written) >= sizeof previous) return false;
    if (SD.exists(previous) && !SD.remove(previous)) return false;
    const bool had_destination = SD.exists(destination);
    if (had_destination && !SD.rename(destination, previous)) return false;
    if (!SD.rename(temporary, destination)) {
        if (had_destination && !SD.exists(destination)) SD.rename(previous, destination);
        SD.remove(temporary);
        return false;
    }
    if (!hash_file_matches(destination, entry)) {
        SD.remove(destination);
        if (had_destination) SD.rename(previous, destination);
        return false;
    }
    if (had_destination && !SD.remove(previous)) {
        ulog("Verified firmware saved; previous file cleanup failed.");
    }
    return true;
}

static int firmware_get(WiFiClientSecure &client, HTTPClient &http,
                        const char *initial_url, const hub_origin::Route *origin, const HubEntry &entry) {
    char expected[hub_origin::URL_CAPACITY];
    if (!initial_url || (origin ? (!hub_origin::url_for(*origin, entry, expected, sizeof expected) ||
                                   strcmp(initial_url, expected) != 0)
                                : !hub_security::allowed_github_url(initial_url)))
        return HTTPC_ERROR_NO_HTTP_SERVER;
    String url(initial_url);
    if (url.length() != strlen(initial_url) || strcmp(url.c_str(), initial_url) != 0)
        return HTTPC_ERROR_TOO_LESS_RAM;
    const char *response_headers[] = {"X-RateLimit-Remaining", "Retry-After", "X-RateLimit-Reset"};
    int result = HTTPC_ERROR_NO_HTTP_SERVER;
    for (uint8_t redirects = 0;; ++redirects) {
        configure_secure_http(http);
        if (!http.begin(client, url.c_str())) {
            result = HTTPC_ERROR_NO_HTTP_SERVER;
            break;
        }
        http.collectHeaders(response_headers, 3);
        http.addHeader("Accept", "application/octet-stream");
        http.setUserAgent("FM-1-Ninja/" APP_VERSION);
        http.addHeader("Accept-Encoding", "identity");
        log_https_memory(redirects ? "before redirected GET" : "before firmware GET");
        const int code = http.GET();
        if (!hub_security::redirect_status(code)) {
            result = code;
            break;
        }
        if (redirects >= hub_security::MAX_REDIRECTS) {
            ulog("GitHub redirect limit exceeded.");
            result = GITHUB_GET_REDIRECT_LIMIT;
            break;
        }
        const String location = http.getLocation();
        // Preserve the response location, then release the previous TLS session
        // before allocating redirect scratch. Never hold scratch over a handshake.
        http.end();
        client.stop();
        log_https_memory("after redirect close");
        std::unique_ptr<char[]> next_url(
            new (std::nothrow) char[hub_security::MAX_GITHUB_URL + 1]);
        if (!next_url) return HTTPC_ERROR_TOO_LESS_RAM;
        const bool allowed = origin
            ? hub_origin::redirect(*origin, initial_url, url.c_str(), location.c_str(),
                                   next_url.get(), hub_security::MAX_GITHUB_URL + 1)
            : hub_security::github_redirect_url(url.c_str(), location.c_str(),
                                                next_url.get(), hub_security::MAX_GITHUB_URL + 1);
        if (!allowed) {
            ulog("Blocked unsafe firmware redirect.");
            result = GITHUB_GET_UNSAFE_REDIRECT;
            break;
        }
        url = next_url.get();
        if (url.length() != strlen(next_url.get()) || strcmp(url.c_str(), next_url.get()) != 0)
            return HTTPC_ERROR_TOO_LESS_RAM;
        ulog("Following authenticated GitHub asset redirect.");
    }
    return result;
}

// Stream the release metadata with bounded memory, explicit EOF and a total
// deadline. The JSON reader must see the complete response before selecting an ID.
struct ReleaseResponseReader {
    HTTPClient &http;
    WiFiClient *stream;
    int expected;
    uint32_t started = millis();
    size_t received = 0, cursor = 0, used = 0;
    uint8_t buffer[512];

    int next() {
        if (millis() - started >= 25000u) return -2;
        if (cursor < used) return buffer[cursor++];
        if (expected >= 0 && received == static_cast<size_t>(expected)) return -1;
        while (millis() - started < 25000u) {
            const int available = stream->available();
            if (available <= 0) {
                if (!http.connected()) return expected < 0 ? -1 : -2;
                delay(5);
                continue;
            }
            size_t wanted = sizeof buffer;
            if (expected >= 0 && wanted > static_cast<size_t>(expected) - received)
                wanted = static_cast<size_t>(expected) - received;
            if (wanted > static_cast<size_t>(available)) wanted = static_cast<size_t>(available);
            if (received >= hub_release::RESPONSE_LIMIT) return -2;
            if (wanted > hub_release::RESPONSE_LIMIT - received)
                wanted = hub_release::RESPONSE_LIMIT - received;
            const int count = stream->read(buffer, wanted);
            if (count <= 0) return -2;
            received += static_cast<size_t>(count);
            used = static_cast<size_t>(count);
            cursor = 1;
            return buffer[0];
        }
        return -2;
    }
    static int read_byte(void *context) { return static_cast<ReleaseResponseReader *>(context)->next(); }
};

static bool resolve_release_asset(const DownloadSelection &selection, const char *tag,
                                  HubTransferUi *progress, uint64_t *asset_id,
                                  const char **fallback_reason) {
    *asset_id = 0;
    *fallback_reason = nullptr;
    char url[256];
    if (!hub_release::api_url(selection.repository, tag, url, sizeof url)) {
        show_transfer_failure(progress, "Firmware release address was rejected.");
        return false;
    }
    WiFiClientSecure client;
    client.useBuiltinCACertBundle();
    client.setTimeout(25000);
    client.setHandshakeTimeout(20);
    HTTPClient http;
    configure_secure_http(http);
    if (!http.begin(client, url)) {
        show_transfer_failure(progress, "Could not connect to GitHub.");
        return false;
    }
    const char *headers[] = {"X-RateLimit-Remaining"};
    http.collectHeaders(headers, 1);
    http.setUserAgent("FM-1-Ninja/" APP_VERSION);
    http.addHeader("Accept", "application/vnd.github+json");
    http.addHeader("Accept-Encoding", "identity");
    ulog("Finding GitHub release: %s tag %s", selection.repository, tag);
    const int code = http.GET();
    const int expected = http.getSize();
    if (code != HTTP_CODE_OK) {
        const String remaining = http.header("X-RateLimit-Remaining");
        const auto response = hub_security::github_response(code, remaining.c_str());
        log_https_error("GitHub release GET", code, client, http);
        const char *message = "Could not find the firmware release.";
        if (response == hub_security::GITHUB_RESPONSE_RATE_LIMITED)
            message = "GitHub's download limit was reached. Try again later.";
        else if (code < 0) message = https_failure_message(code, client);
        // No metadata redirects; never follow a URL from release JSON.
        http.end();
        client.stop();
        if (hub_origin::unavailable(code)) *fallback_reason = message;
        else show_transfer_failure(progress, message);
        return false;
    }
    hub_release::Result result = hub_release::INVALID_RESPONSE;
    WiFiClient *stream = http.getStreamPtr();
    if (stream && expected != 0 && expected <= static_cast<int>(hub_release::RESPONSE_LIMIT)) {
        ReleaseResponseReader reader{http, stream, expected};
        result = hub_release::resolve(ReleaseResponseReader::read_byte, &reader,
                                     tag, selection.entry.size,
                                     selection.entry.sha256, asset_id);
    }
    http.end();
    client.stop();
    if (result != hub_release::FOUND) {
        ulog("GitHub release resolution failed (%d).", static_cast<int>(result));
        if (result == hub_release::NO_MATCH) *fallback_reason = "No matching firmware file was found.";
        else show_transfer_failure(progress, result == hub_release::AMBIGUOUS
            ? "Could not identify the correct firmware file." : "Could not read the firmware release.");
        return false;
    }
    ulog("Resolved GitHub asset %llu", static_cast<unsigned long long>(*asset_id));
    return true;
}

static bool download_from_url_once(const HubEntry &e, const char *dst_path,
                                   HubTransferUi &progress, const char *url,
                                   const hub_origin::Route *origin, const char **fallback_reason,
                                   bool retry_available, bool &retry_requested) {
    *fallback_reason = nullptr;
    retry_requested = false;
    WiFiClientSecure client;
    client.useBuiltinCACertBundle();
    client.setTimeout(25000);
    client.setHandshakeTimeout(20);
    HTTPClient http;
    const int code = firmware_get(client, http, url, origin, e);
    if (code < 0 && retry_available) {
        char ssl_error[128] = {};
        const int ssl_code = client.lastError(ssl_error, sizeof ssl_error);
        if (hub_security::retry_firmware_get(code, ssl_code, ssl_error, retry_available)) {
            log_https_error("Package GET", code, client, http);
            retry_requested = true;
            // No SD transfer has begun. Return through both destructors before
            // a new authenticated attempt from the original creator route.
            http.end();
            client.stop();
            return false;
        }
    }
    if (code != HTTP_CODE_OK) {
        if (code == GITHUB_GET_UNSAFE_REDIRECT) {
            show_transfer_failure(&progress, "The server returned an untrusted download address.");
            http.end();
            return false;
        }
        if (code == GITHUB_GET_REDIRECT_LIMIT) {
            show_transfer_failure(&progress, "The download redirected too many times.");
            http.end();
            return false;
        }
        const String remaining = http.header("X-RateLimit-Remaining");
        const hub_security::GithubResponse response =
            hub_security::github_response(code, remaining.c_str());
        log_https_error("Firmware GET", code, client, http);
        if (response == hub_security::GITHUB_RESPONSE_UNAVAILABLE) {
            ulog("The creator firmware download is unavailable.");
            *fallback_reason = "This firmware download is no longer available.";
        } else if (response == hub_security::GITHUB_RESPONSE_RATE_LIMITED) {
            ulog("GitHub rate limit reached; no automatic retry.");
            show_transfer_failure(&progress, "GitHub's download limit was reached. Try again later.");
        } else if (response == hub_security::GITHUB_RESPONSE_REFUSED) {
            ulog("GitHub refused access to the firmware asset.");
            show_transfer_failure(&progress, "The server refused this firmware download.");
        } else {
            show_transfer_failure(&progress, https_failure_message(code, client));
        }
        http.end();
        return false;
    }

    int len = http.getSize();
    if (len > 0 && static_cast<uint32_t>(len) != e.size) {
        ulog("Firmware content length mismatch (%d/%lu B).", len,
             static_cast<unsigned long>(e.size));
        *fallback_reason = "Firmware size did not match the catalogue.";
        http.end();
        return false;
    }

    WiFiClient *stream = http.getStreamPtr();
    if (!stream) {
        http.end();
        show_transfer_failure(&progress, "Check Wi-Fi and try again.");
        return false;
    }
    char temp_path[136];
    const int temp_length = snprintf(temp_path, sizeof temp_path, "%s.part", dst_path);
    if (temp_length <= 0 || static_cast<size_t>(temp_length) >= sizeof temp_path) {
        http.end();
        show_transfer_failure(&progress, "Firmware filename was rejected.");
        return false;
    }
    if (SD.exists(temp_path) && !SD.remove(temp_path)) {
        show_transfer_failure(&progress, "A previous partial download could not be removed.");
        http.end();
        return false;
    }

    File out = SD.open(temp_path, FILE_WRITE);
    if (!out) {
        ulog("SD write failed.");
        show_transfer_failure(&progress, "Could not save firmware to the SD card.");
        http.end();
        return false;
    }

    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    mbedtls_sha256_starts(&sha, 0);

    uint8_t dl_buf[2048];
    int done = 0;
    uint32_t last_data = millis(), last_ui = 0;
    update_transfer_screen(&progress, hub_ui::TRANSFER_DOWNLOADING, 0,
                           e.size);
    while ((http.connected() || stream->available() > 0) &&
           static_cast<uint32_t>(done) < e.size) {
        int avail = stream->available();
        if (avail <= 0) {
            if (millis() - last_data > 15000) break;
            if (millis() - last_ui > 200) {
                last_ui = millis();
                update_transfer_screen(&progress, hub_ui::TRANSFER_DOWNLOADING,
                                       static_cast<uint32_t>(done),
                                       e.size);
            }
            delay(2);
            continue;
        }
        last_data = millis();
        const size_t remaining = e.size - static_cast<uint32_t>(done);
        int n = stream->read(dl_buf, remaining < sizeof dl_buf ? remaining : sizeof dl_buf);
        if (n <= 0) {
            delay(2);
            continue;
        }
        if (out.write(dl_buf, n) != (size_t)n) {
            out.close();
            http.end();
            mbedtls_sha256_free(&sha);
            SD.remove(temp_path);
            ulog("SD disk write error.");
            show_transfer_failure(&progress, "The SD card could not save the firmware.");
            return false;
        }
        mbedtls_sha256_update(&sha, dl_buf, n);
        done += n;
        if (millis() - last_ui > 200) {
            last_ui = millis();
            update_transfer_screen(&progress, hub_ui::TRANSFER_DOWNLOADING,
                                   static_cast<uint32_t>(done),
                                   e.size);
        }
    }
    out.close();
    http.end();
    client.stop();

    update_transfer_screen(&progress, hub_ui::TRANSFER_FINALISING,
                           static_cast<uint32_t>(done),
                           e.size);
    uint8_t digest[32];
    mbedtls_sha256_finish(&sha, digest);
    mbedtls_sha256_free(&sha);

    char hex[65];
    for (int i = 0; i < 32; i++) snprintf(hex + i * 2, 3, "%02x", digest[i]);
    if (static_cast<uint32_t>(done) != e.size ||
        (e.sha256[0] && strcasecmp(hex, e.sha256) != 0)) {
        const bool removed = SD.remove(temp_path);
        ulog("SHA-256 mismatch (%d/%d B)!", done, len);
        if (!removed) {
            show_transfer_failure(&progress, "A partial download could not be removed.");
            return false;
        }
        // Only a complete but different file can fall back; interruption is terminal.
        if (static_cast<uint32_t>(done) == e.size)
            *fallback_reason = "File integrity check failed. Please try again.";
        else show_transfer_failure(&progress, "File integrity check failed. Please try again.");
        return false;
    }

    if (!promote_firmware_file(temp_path, dst_path, e)) {
        SD.remove(temp_path);
        ulog("Verified temporary firmware could not replace the destination safely.");
        show_transfer_failure(&progress, "The SD card could not safely replace the firmware file.");
        return false;
    }

    ulog("Download & SHA-256 OK!");
    update_transfer_screen(&progress, hub_ui::TRANSFER_COMPLETE,
                           static_cast<uint32_t>(done),
                           e.size);
    return true;
}

static bool download_from_url(const HubEntry &e, const char *dst_path,
                              HubTransferUi &progress, const char *url,
                              const hub_origin::Route *origin, const char **fallback_reason) {
    bool retry_requested = false;
    bool ok = download_from_url_once(e, dst_path, progress, url, origin,
                                     fallback_reason, true, retry_requested);
    log_https_memory("after firmware attempt");
    if (retry_requested) {
        ulog("Retrying package download with a fresh secure connection...");
        delay(500);
        ok = download_from_url_once(e, dst_path, progress, url, origin,
                                    fallback_reason, false, retry_requested);
        log_https_memory("after firmware retry");
    }
    return ok;
}

static bool download_firmware(const DownloadSelection &selection,
                              char *dst_path, size_t dst_len, bool &fresh_download) {
    fresh_download = false;
    const HubEntry &e = selection.entry;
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
    HubTransferUi progress;
    progress.kind = hub_ui::TRANSFER_FIRMWARE;
    progress.name = e.name[0] ? e.name : "Firmware";
    char version[48] = "";
    if (e.version[0]) snprintf(version, sizeof version, "Version %s", e.version);
    progress.version = version;
    if (!hub_availability::local_path(e, dst_path, dst_len)) {
        show_transfer_failure(&progress, "Firmware filename was rejected.");
        return false;
    }

    if (hash_file_matches(dst_path, e)) {
        ui::clear_log();
        update_transfer_screen(&progress, hub_ui::TRANSFER_FINALISING, e.size, e.size);
        ulog("Using verified cached firmware; no network request made.");
        update_transfer_screen(&progress, hub_ui::TRANSFER_COMPLETE, e.size, e.size);
        delay(500);
        free_ram_buf();
        return true;
    }

    if (!hub_availability::direct_download(e, selection.metadata, selection.repository, selection.tag)) {
        ui::clear_log();
        ulog("Direct creator download information is unavailable.");
        ulog("No Firmware Hub package fallback was attempted.");
        show_transfer_failure(&progress, "Direct download information is unavailable.");
        free_ram_buf();
        return false;
    }

    free_ram_buf();
    if (!ensure_secure_network()) return false;

    ui::clear_log();
    update_transfer_screen(&progress, hub_ui::TRANSFER_CONNECTING_HUB);
    ulog("%s %s", e.name, e.version);
    ulog("By %s", e.author);
    const hub_origin::Route *origin = hub_availability::creator_route(
        e, selection.metadata, selection.repository);
    const char *fallback_reason = nullptr;
    char creator_url[hub_origin::URL_CAPACITY];
    const bool have_creator = origin && hub_origin::url_for(*origin, e, creator_url, sizeof creator_url);
    char inferred[32]{};
    if (have_creator && !hub_origin::inferred_tag(*origin, e, inferred, sizeof inferred)) inferred[0] = 0;
    char tag_url[256];
    const bool have_tag = hub_availability::has_release_tag(selection.metadata) &&
        hub_release::api_url(selection.repository, selection.tag, tag_url, sizeof tag_url);
    const uint64_t asset = hub_availability::has_asset_metadata(selection.metadata) ?
        selection.metadata.asset_id : 0;

    auto outcome = [&](bool success, const char *reason) -> hub_origin::Attempt {
        if (success) return hub_origin::ATTEMPT_SUCCESS;
        if (!reason) return hub_origin::ATTEMPT_STOP;
        fallback_reason = reason;
        ulog("Download route did not match; checking alternatives if available.");
        return hub_origin::ATTEMPT_NEXT;
    };
    const auto result = hub_origin::acquire(asset, have_tag ? selection.tag : "", have_creator, inferred,
        [&](uint64_t id) -> hub_origin::Attempt {
            char api_url[224];
            if (!hub_security::github_asset_api_url(selection.repository, id, api_url, sizeof api_url)) {
                show_transfer_failure(&progress, "GitHub asset address was rejected.");
                return hub_origin::ATTEMPT_STOP;
            }
            update_transfer_screen(&progress, hub_ui::TRANSFER_CONNECTING_HUB);
            const char *reason = nullptr;
            const bool ok = download_from_url(e, dst_path, progress, api_url, nullptr, &reason);
            return outcome(ok, reason);
        },
        [&](const char *tag, uint64_t *id) -> hub_origin::Attempt {
            update_transfer_screen(&progress, hub_ui::TRANSFER_CONNECTING_HUB);
            const char *reason = nullptr;
            const bool ok = resolve_release_asset(selection, tag, &progress, id, &reason);
            return outcome(ok, reason);
        },
        [&]() -> hub_origin::Attempt {
            update_transfer_screen(&progress, hub_ui::TRANSFER_CONNECTING_HUB);
            ulog("Trying creator download: %s", selection.repository);
            const char *reason = nullptr;
            const bool ok = download_from_url(e, dst_path, progress, creator_url, origin, &reason);
            return outcome(ok, reason);
        });
    if (result == hub_origin::ATTEMPT_SUCCESS) {
        fresh_download = true;
        return true;
    }
    if (result == hub_origin::ATTEMPT_NEXT)
        show_transfer_failure(&progress, fallback_reason ? fallback_reason :
                              "Direct download information is unavailable.");
    return false;
}

// The file is already verified and saved. Do not enter USB host mode merely
// because a musician wanted to add firmware to the SD library.
static bool choose_install_after_download(const HubEntry &e) {
    HubTransferUi progress;
    progress.name = e.name[0] ? e.name : "Firmware";
    char version[48] = "";
    if (e.version[0]) snprintf(version, sizeof version, "Version %s", e.version);
    progress.version = version;
    update_transfer_screen(&progress, hub_ui::TRANSFER_COMPLETE, e.size, e.size);
    lcd.startWrite();
    ui_present::instrument_action_bar(hub_ui::download_complete_actions());
    lcd.endWrite();
    ui::wait_released();
    for (;;) {
        const hub_ui::Input input = hub_ui::download_complete_input(ui::read_key());
        if (input == hub_ui::INPUT_BACK || input == hub_ui::INPUT_SELECT) {
            ui::wait_released();
            return input == hub_ui::INPUT_SELECT;
        }
        ui_present::service_header_battery(millis());
        delay(15);
    }
}

static bool selected_sd_index_current(uint16_t raw_idx) {
    return browse_index_valid && browse_index_sd && raw_idx < browse_index_count &&
           browse_index_generation == sd_mount_generation();
}

static void show_detail(const DownloadSelection &selection, uint16_t raw_idx) {
    const HubEntry &e = selection.entry;
    // A local-only candidate is not installable until its actual bytes match.
    // Do not hash the entire SD library while building a menu.
    const bool direct = hub_availability::direct_download(e, selection.metadata, selection.repository, selection.tag);
    bool local = selected_sd_index_current(raw_idx) && hub_browse_index::on_sd(browse_index[raw_idx]);
    if (!direct && local) {
        char path[128];
        local = hub_availability::local_path(e, path, sizeof path) && hash_file_matches(path, e);
    }
    const bool can_open = direct || local;
    char delete_path[128];
    const uint32_t delete_generation = sd_mount_generation();
    const bool can_delete = selected_sd_index_current(raw_idx) &&
                            hub_availability::local_path(e, delete_path, sizeof delete_path) &&
                            firmware_delete::available(delete_path, e.size);
    if (selected_sd_index_current(raw_idx))
        hub_browse_index::set_acquisition(&browse_index[raw_idx], direct, local);
    uint16_t desc_scroll = 0;
    char desc[hub_ui::DETAIL_DESCRIPTION_SIZE];
    hub_ui::format_detail_description(e,
        hub_security::valid_github_repository(selection.repository) ? selection.repository : "",
        desc, sizeof desc);
    static constexpr int DESC_WIDTH = 216;
    static constexpr int DESC_Y = 65;
    static constexpr uint8_t VISIBLE_DESC_LINES = 2;
    char kind_size[64];
    char stars[12];
    hub_ui::format_metadata(e.kind, e.size, 0, kind_size, sizeof kind_size);
    snprintf(stars, sizeof stars, "%u", static_cast<unsigned>(e.stars));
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
        ui_present::instrument_header(e.name, can_open ? nullptr : "MANUAL");

        char identity[72] = "";
        if (e.version[0] && e.author[0]) snprintf(identity, sizeof identity, "v%s by %s", e.version, e.author);
        else if (e.version[0]) snprintf(identity, sizeof identity, "v%s", e.version);
        else if (e.author[0]) snprintf(identity, sizeof identity, "By %s", e.author);
        ui_present::fitted_text(inspector_fonts::Barlow15, 8, 25, 224, identity,
                                ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);

        if (can_open) {
            if (kind_size[0]) {
                ui_present::fitted_text(inspector_fonts::Barlow15, 8, 43, e.stars > 0 ? 150 : 224, kind_size,
                                        ui_present::COLOR_PALE_ORANGE, ui_present::COLOR_DARK_TEAL);
            }
            if (e.stars > 0) {
                draw_star(177, 47);
                ui_present::text(inspector_fonts::Barlow15, 190, 43, stars, ui_present::COLOR_PALE_TEAL,
                                 ui_present::COLOR_DARK_TEAL);
            }
        } else {
            ui_present::fitted_text(inspector_fonts::Barlow15, 8, 43, 224,
                                    "See developer for installation", ui_present::COLOR_PALE_ORANGE,
                                    ui_present::COLOR_DARK_TEAL);
        }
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
        ui_present::instrument_action_bar(hub_ui::detail_actions(can_open, can_delete));
        lcd.endWrite();
    };

    draw_detail();
    ui::wait_released();
    for (;;) {
        int k = ui::read_navigation_key();
        if (!k) {
            delay(15);
            continue;
        }
        if (k == '5' && can_delete) {
            if (firmware_delete::confirm(delete_path, e.size, delete_generation) != firmware_delete::CANCELLED) {
                // Rebuild once after deletion so all matching rows, counts and
                // local-only availability reflect the actual library.
                invalidate_validated_cache();
                return;
            }
            draw_detail();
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
        } else if (input == hub_ui::INPUT_SELECT && can_open) {
            break;
        }
    }

    char path[128];
    bool fresh_download = false;
    const bool acquired = download_firmware(selection, path, sizeof(path), fresh_download);
    // A successful acquisition is already size/hash verified, whether it was
    // cached or newly downloaded. A failed one must not retain a known bad hint.
    // Never write a raw index into a replacement/remounted catalogue.
    if (selected_sd_index_current(raw_idx))
        hub_browse_index::set_acquisition(&browse_index[raw_idx], direct, acquired);
    if (!acquired) {
        ui::status("Any key: back");
        ui::wait_released();
        while (!ui::read_key()) delay(20);
        return;
    }

    if (fresh_download) {
        if (!choose_install_after_download(e)) return;
        // The user may have changed SD cards while deciding. Recheck the exact
        // catalogue bytes before handing the path to the existing installer.
        if (!sd_ready() || !hash_file_matches(path, e)) {
            if (selected_sd_index_current(raw_idx))
                hub_browse_index::set_acquisition(&browse_index[raw_idx], direct, false);
            ui::clear_log();
            ui::console("Firmware file changed", ui::ORANGE);
            ulog("Select the firmware again before installing.");
            ui::status("Any key: back");
            ui::wait_released();
            while (!ui::read_key()) delay(20);
            return;
        }
    }

    // Turn Wi-Fi off before USB Host / flashing to save battery & RAM
    wifi_off();
    // The downloaded FWSC enters the same automatic validation, target check,
    // confirmation and request-driven OTA workflow used by SD selection.
    flasher::flash_path(path, flasher::SOURCE_FIRMWARE_HUB);
}

static hub_ui::BrowserOption browser_options(bool selected, bool starred) {
    hub_ui::ListState state;
    const uint8_t count = hub_ui::browser_option_count(selected);
    ui::wait_released();
    for (;;) {
        lcd.startWrite();
        lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
        ui_present::instrument_header("Hub Options");
        for (uint8_t i = 0; i < count; ++i)
            ui_present::list_row(5, hub_ui::BROWSER_LIST_Y + i * (hub_ui::BROWSER_ROW_HEIGHT + hub_ui::BROWSER_ROW_GAP),
                                 230, hub_ui::BROWSER_ROW_HEIGHT,
                                 hub_ui::browser_option_label(hub_ui::browser_option(i, selected), starred, favourites_only),
                                 i == state.selection);
        ui_present::instrument_action_bar(hub_ui::actions(hub_ui::CONTEXT_OPTIONS));
        lcd.endWrite();
        for (;;) {
            const int key = ui::read_navigation_key();
            if (!key) { delay(15); continue; }
            const auto input = hub_ui::map_key(hub_ui::CONTEXT_OPTIONS, key);
            if (input == hub_ui::INPUT_BACK) return hub_ui::BROWSER_CANCEL;
            if (input == hub_ui::INPUT_SELECT) return hub_ui::browser_option(state.selection, selected);
            if (input == hub_ui::INPUT_SEARCH) return hub_ui::BROWSER_SEARCH;
            if (input == hub_ui::INPUT_UP || input == hub_ui::INPUT_DOWN) {
                if (hub_ui::move_list(&state, count, input == hub_ui::INPUT_UP ? -1 : 1)) break;
            }
        }
    }
}

static void browse_category(CatId cat) {
    rebuild_view(cat);
    hub_ui::ListState state;
    draw_fw_browser(cat, state);
    ui::wait_released();

    for (;;) {
        int k = ui::read_navigation_key();
        if (!k) {
            delay(15);
            continue;
        }
        hub_ui::Input input = hub_ui::map_key(hub_ui::CONTEXT_BROWSER, k);
        if (input == hub_ui::INPUT_OPTIONS) {
            const bool selected = view_count > 0 && state.selection < view_count;
            const auto option = browser_options(selected, selected &&
                hub_browse_index::favourite(browse_index[view_idx[state.selection]]));
            ui::wait_released();
            if (option == hub_ui::BROWSER_SEARCH) input = hub_ui::INPUT_SEARCH;
            else if (option == hub_ui::BROWSER_FAVOURITE) input = hub_ui::INPUT_FAVOURITE;
            else {
                if (option == hub_ui::BROWSER_FILTER && set_favourites_only(cat, !favourites_only))
                    state = hub_ui::ListState{};
                draw_fw_browser(cat, state);
                continue;
            }
        }
        if (input == hub_ui::INPUT_FAVOURITE) {
            ui::wait_released();
            if (view_count > 0 && state.selection < view_count)
                toggle_hub_favourite(cat, view_idx[state.selection]);
            if (state.selection >= view_count || state.first_visible >= view_count)
                state = hub_ui::ListState{};
            draw_fw_browser(cat, state);
            ui::wait_released();
            continue;
        }
        if (input == hub_ui::INPUT_BACK) {
            ui::wait_released();
            return;
        }
        if (input == hub_ui::INPUT_HELP) {
            help_ui::run(hub_ui::help_topic(hub_ui::CONTEXT_BROWSER));
            draw_fw_browser(cat, state);
        } else if (input == hub_ui::INPUT_FILTER) {
            toggle_firmware_filter(cat);
            state = hub_ui::ListState{};
            draw_fw_browser(cat, state);
        } else if (input == hub_ui::INPUT_UPDATE) {
            update_catalogue(cat);
            state = hub_ui::ListState{};
            draw_fw_browser(cat, state);
            ui::wait_released();
        } else if (input == hub_ui::INPUT_SEARCH) {
            const hub_ui::SearchOutcome outcome = search_firmware();
            if (outcome == hub_ui::SEARCH_CLEARED) {
                rebuild_view(CAT_ALL);
                ui::wait_released();
                return;
            }
            if (outcome == hub_ui::SEARCH_RESULTS) {
                cat = CAT_ALL;
                rebuild_view(cat);
                state = hub_ui::ListState{};
            }
            draw_fw_browser(cat, state);
            ui::wait_released();
        } else if (view_count > 0) {
            if (input == hub_ui::INPUT_UP && hub_ui::move_list(&state, view_count, -1)) {
                draw_fw_browser(cat, state);
            } else if (input == hub_ui::INPUT_DOWN && hub_ui::move_list(&state, view_count, 1)) {
                draw_fw_browser(cat, state);
            } else if (input == hub_ui::INPUT_SELECT) {
                static DownloadSelection selection;
                if (read_selection(view_idx[state.selection], &selection)) {
                    show_detail(selection, view_idx[state.selection]);
                }
                rebuild_view(cat);
                if (view_count == 0 || state.selection >= view_count ||
                    state.first_visible >= view_count) state = hub_ui::ListState{};
                draw_fw_browser(cat, state);
                ui::wait_released();
            }
        }
    }
}

void run(bool resume_after_install) {
    favourites_only = false;
    favourites.reset(new (std::nothrow) firmware_favourites::Store);
    {
        firmware_favourites::NvsBackend backend;
        if (!favourites || !backend.begin() || !favourites->load(backend)) favourites.reset();
    }
    favourite_buckets.reset(favourites ? new (std::nothrow) uint8_t[MAX_ENTRIES] : nullptr);
    Preferences prefs;
    installable_only = hub_availability::DEFAULT_INSTALLABLE_ONLY;
    sort_mode = hub_sort::RECENTLY_UPDATED;
    if (prefs.begin("fm1hub", true)) {
        installable_only = prefs.getBool("installable", installable_only);
        sort_mode = hub_sort::preference(prefs.getUChar("sort_order", sort_mode));
        prefs.end();
    }
    invalidate_validated_cache();
    hub_ui::clear_search(search_q, sizeof search_q);
    rebuild_view(CAT_ALL);

    // Normal first entry may fetch an empty catalogue. Returning from USB
    // preparation/installation must not initiate an unrelated network request.
    if (total_entries == 0 && !resume_after_install) {
        if (fetch_catalog()) {
            rebuild_view(CAT_ALL);
        }
    }

    int cat_sel = 0;
    draw_category_menu(cat_sel);
    ui::wait_released();

    for (;;) {
        int k = ui::read_navigation_key();
        if (!k) {
            delay(15);
            continue;
        }
        const hub_ui::Input input = hub_ui::map_key(hub_ui::CONTEXT_CATEGORIES, k);
        if (input == hub_ui::INPUT_BACK) {
            hub_ui::clear_search(search_q, sizeof search_q);
            invalidate_validated_cache();
            favourites.reset();
            favourite_buckets.reset();
            favourites_only = false;
            wifi_off();
            ui::wait_released();
            return;
        }
        if (input == hub_ui::INPUT_HELP) {
            help_ui::run(hub_ui::help_topic(hub_ui::CONTEXT_CATEGORIES));
            draw_category_menu(cat_sel);
        } else if (input == hub_ui::INPUT_OPTIONS) {
            if (show_options((CatId)cat_sel)) browse_category(CAT_ALL);
            draw_category_menu(cat_sel);
            ui::wait_released();
        } else if (input == hub_ui::INPUT_SEARCH) {
            const hub_ui::SearchOutcome outcome = search_firmware();
            if (outcome == hub_ui::SEARCH_RESULTS) browse_category(CAT_ALL);
            else if (outcome == hub_ui::SEARCH_CLEARED) rebuild_view((CatId)cat_sel);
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
        } else if (input == hub_ui::INPUT_FILTER) {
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
            draw_category_menu(cat_sel);
            ui::wait_released();
        }
    }
}

}  // namespace hub
