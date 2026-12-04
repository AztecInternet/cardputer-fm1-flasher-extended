#include "ui.h"

#include <algorithm>
#include <memory>
#include <stdarg.h>
#include <utility/Adafruit_TCA8418/Adafruit_TCA8418.h>
#include <utility/Keyboard/KeyboardReader/KeyboardReader.h>

#include "art.h"
#include "fm1pkg_cardputer_linkage.h"
#include "help_ui.h"
#include "home_ui.h"
#include "hub.h"
#include "inspector_fonts.h"
#include "sdcard.h"
#include "ui_fonts.h"
#include "ui_presentation.h"

HWCDC dbg_serial;

static constexpr gpio_num_t PIN_G0 = GPIO_NUM_0;  // G0 button, active low
static constexpr gpio_num_t PIN_TCA_INT = GPIO_NUM_11;

// Polled TCA8418 keyboard reader for Cardputer ADV:
// - Never deadlocks if GPIO11 misses a falling edge
// - Auto-initializes if power switch is turned ON after USB boot
class AdvPolledKeyboardReader : public KeyboardReader {
public:
    void begin() override {
        M5.In_I2C.begin(I2C_NUM_1, GPIO_NUM_8, GPIO_NUM_9);
        pinMode(PIN_TCA_INT, INPUT_PULLUP);
        _try_init();
    }

    void update() override {
        uint32_t now = millis();
        if (!_ready) {
            if (now - _last_try >= 400) {
                _last_try = now;
                _try_init();
            }
            return;
        }
        // Poll whenever INT is low, we have pending events, or every 12 ms
        if (!_has_more && gpio_get_level(PIN_TCA_INT) != 0 && (now - _last_poll < 12)) return;
        _last_poll = now;

        // Read at most 1 event per update() so press & release are always seen
        // as distinct states by Keyboard_Class::isChange().
        uint8_t ev = _tca.getEvent();
        if (ev == 0) {
            _has_more = false;
            _tca.writeRegister8(TCA8418_REG_INT_STAT, 3);
            return;
        }
        _has_more = true;
        bool pressed = (ev & 0x80) != 0;
        uint8_t code = (ev & 0x7F);
        if (code >= 1 && code <= 80) {
            code--;
            uint8_t r = code / 10;
            uint8_t c = code % 10;
            uint8_t col = r * 2 + (c > 3 ? 1 : 0);
            uint8_t row = (c + 4) % 4;
            Point2D_t pt{col, row};
            auto it = std::find(_key_list.begin(), _key_list.end(), pt);
            if (pressed) {
                if (it == _key_list.end()) _key_list.push_back(pt);
            } else {
                if (it != _key_list.end()) _key_list.erase(it);
            }
        }
        _tca.writeRegister8(TCA8418_REG_INT_STAT, 3);
    }

private:
    Adafruit_TCA8418 _tca;
    bool _ready = false;
    bool _has_more = false;
    uint32_t _last_try = 0;
    uint32_t _last_poll = 0;

    void _try_init() {
        if (!M5.In_I2C.scanID(TCA8418_DEFAULT_ADDR)) return;
        if (!_tca.begin()) return;
        _tca.matrix(7, 8);
        _tca.flush();
        _tca.enableDebounce();
        _tca.enableInterrupts();
        _ready = true;
    }
};

// ---------------------------------------------------------------------------
// Log and console

static constexpr int LOG_LINES = 9;
static char log_buf[LOG_LINES][41];
static int log_n;
static const char *con_title = "";
static uint16_t con_color = TFT_WHITE;
static char con_status[41];
static bool con_visible;  // the console is what the screen shows

static void draw_console() {
    lcd.startWrite();
    lcd.fillScreen(TFT_BLACK);
    lcd.setFont(&fonts::Font0);
    lcd.setTextSize(2);
    lcd.setTextColor(con_color, TFT_BLACK);
    lcd.setCursor(4, 2);
    lcd.print(con_title);
    lcd.setTextSize(1);
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    int first = log_n > LOG_LINES ? log_n - LOG_LINES : 0;
    for (int i = first; i < log_n; i++) {
        lcd.setCursor(2, 22 + (i - first) * 10);
        lcd.print(log_buf[i % LOG_LINES]);
    }
    lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
    lcd.setCursor(2, 124);
    lcd.print(con_status);
    lcd.endWrite();
}

static void report_fm1pkg_linkage() {
    const fm1pkg::cardputer::LinkageIntegration &integration =
        fm1pkg::cardputer::CARDPUTER_LINKAGE_INTEGRATION;
    const fm1pkg::portable::RegistryView registry = integration.registry();
    volatile fm1pkg::cardputer::RecognitionEntryPoint recognizer = integration.recognise;
    volatile fm1pkg::cardputer::BuilderEntryPoint builder = integration.build;
    dbg_serial.printf("FM1PKG profiles=%u recognizer=%s builder=%s\r\n",
                      static_cast<unsigned>(registry.count),
                      recognizer ? "linked" : "missing",
                      builder ? "linked" : "missing");
    const size_t count = registry.count < fm1pkg::portable::PROFILE_REGISTRY_CAPACITY
                             ? registry.count
                             : fm1pkg::portable::PROFILE_REGISTRY_CAPACITY;
    for (size_t i = 0; i < count; i++) {
        const fm1pkg::portable::Profile &profile = registry.profiles[i];
        dbg_serial.printf("FM1PKG[%u] id=%s family=%s size=%lu\r\n",
                          static_cast<unsigned>(i),
                          profile.source.profile_id ? profile.source.profile_id : "",
                          profile.family_id ? profile.family_id : "",
                          static_cast<unsigned long>(profile.source.expected_size));
    }
}

void ulog(const char *fmt, ...) {
    char line[160];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    dbg_serial.println(line);
    if (sd_ok) {
        File f = SD.open("/fm1/log.txt", FILE_APPEND);
        if (f) {
            f.printf("%9lu %s\n", (unsigned long)millis(), line);
            f.close();
        }
    }
    for (size_t off = 0, n = strlen(line); off < n || off == 0; off += 40) {
        snprintf(log_buf[log_n % LOG_LINES], 41, "%s", line + off);
        log_n++;
        if (n <= off + 40) break;
    }
    if (con_visible) draw_console();
}

namespace ui {

void console(const char *title, uint16_t color) {
    con_title = title;
    con_color = color;
    con_visible = true;
    draw_console();
}

void status(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(con_status, sizeof con_status, fmt, ap);
    va_end(ap);
    if (con_visible) draw_console();
}

void clear_log() { log_n = 0; }

void show_console() {
    con_title = "Details";
    con_color = TFT_LIGHTGREY;
    snprintf(con_status, sizeof con_status, "Any key: back");
    con_visible = true;
    draw_console();
}

// ---------------------------------------------------------------------------
// Keys

void init_keyboard() {
    // Detach M5Cardputer's default GPIO11 ISR before destroying TCA8418KeyboardReader!
    detachInterrupt(digitalPinToInterrupt(PIN_TCA_INT));
    M5Cardputer.Keyboard.begin(std::make_unique<AdvPolledKeyboardReader>());
}

bool g0_pressed() { return gpio_get_level(PIN_G0) == 0; }

static bool g0_was = false;

int read_key() {
    bool g0 = g0_pressed();
    bool g0_edge = g0 && !g0_was;
    g0_was = g0;
    if (g0_edge) return '\n';
    M5Cardputer.update();
    auto &kb = M5Cardputer.Keyboard;
    if (!kb.isChange() || !kb.isPressed()) return 0;
    auto st = kb.keysState();
    if (st.enter) return '\n';
    if (st.del) return 27;
    if (!st.word.empty()) {
        char c = st.word[0];
        // M5Cardputer <= 1.1.x exposes Fn and the base character separately.
        // These combinations are the arrow legends printed on Cardputer keys
        // and match M5Stack's current upstream Fn-layer key map.
        const int arrow = ui_key::normalize_cardputer_arrow(st.fn, c);
        if (arrow) return arrow;
        if (c == '`') return 27;
        return tolower(c);
    }
    return 0;
}

void wait_released() {
    do {
        delay(20);
        M5Cardputer.update();
    } while (g0_pressed() || M5Cardputer.Keyboard.isPressed());
    g0_was = false;
    M5Cardputer.Keyboard.isChange();  // Sync _last_key_size to 0
    delay(25);
    M5Cardputer.update();
    M5Cardputer.Keyboard.isChange();
}

bool any_key_cancel() {
    if (g0_pressed()) return true;
    M5Cardputer.update();
    return M5Cardputer.Keyboard.isPressed() > 0;
}

// ---------------------------------------------------------------------------
// Guided pages
//
//  +------------+-----------------------------+
//  |            | Title (bold, accent)        |  240 x 135
//  |  picture   | body text, word-wrapped     |
//  |  100x100   | [progress bar]              |
//  |            |                             |
//  +------------+-----------------------------+
//  | [KEY] what it does                       |  footer
//  +------------------------------------------+

static constexpr int ART_X = 2, ART_Y = 6, ART_W = 100, ART_H = 100;
static constexpr int TEXT_X = 106, TEXT_W = 240 - 106 - 2, TEXT_Y = 4;
static constexpr int FOOT_Y = 113, FOOT_H = 135 - 113;
// the pages' fonts (src/ui_fonts.h: DejaVu Sans, permissive) and line pitches
static const lgfx::IFont *const TITLE = &UiTitle, *const BODY = &UiBody;
static constexpr int TITLE_LINE = 18, LINE = 16;
static int text_end_y;           // where the page's words ended
static uint16_t page_accent;

// Draws s word-wrapped in [x, x + w) from top y, `pitch` apart; returns the next y.
static int wrap(const char *s, int x, int y, int w, int pitch = LINE) {
    char line[64], word[40];
    int ll = 0;
    line[0] = 0;
    auto flush = [&]() {
        if (ll) {
            lcd.drawString(line, x, y);
            y += pitch;
        }
        ll = 0;
        line[0] = 0;
    };
    while (*s) {
        if (*s == '\n') {
            flush();
            s++;
            continue;
        }
        int wl = 0;
        while (*s && *s != ' ' && *s != '\n' && wl < (int)sizeof word - 1) word[wl++] = *s++;
        word[wl] = 0;
        while (*s == ' ') s++;
        char trial[64];
        snprintf(trial, sizeof trial, ll ? "%s %s" : "%s%s", line, word);
        if (ll && lcd.textWidth(trial) > w) {
            flush();
            snprintf(trial, sizeof trial, "%s", word);
        }
        snprintf(line, sizeof line, "%s", trial);
        ll = strlen(line);
    }
    flush();
    return y;
}

void footer(uint16_t color, const char *text) {
    lcd.fillRect(0, FOOT_Y, 240, FOOT_H, TFT_BLACK);
    lcd.drawFastHLine(0, FOOT_Y, 240, 0x2104);
    lcd.setFont(BODY);
    lcd.setTextColor(color, TFT_BLACK);
    lcd.setTextDatum(middle_left);
    lcd.drawString(text, 6, FOOT_Y + FOOT_H / 2 + 1);
    lcd.setTextDatum(top_left);
}

static void key_footer(const char *key, const char *hint, const char *right) {
    lcd.fillRect(0, FOOT_Y, 240, FOOT_H, TFT_BLACK);
    lcd.drawFastHLine(0, FOOT_Y, 240, 0x2104);
    lcd.setFont(TITLE);
    int kw = lcd.textWidth(key) + 12;
    if (kw < 22) kw = 22;
    // the key cap
    lcd.fillRoundRect(4, FOOT_Y + 3, kw, FOOT_H - 5, 4, page_accent);
    lcd.setTextColor(TFT_BLACK, page_accent);
    lcd.setTextDatum(middle_center);
    lcd.drawString(key, 4 + kw / 2, FOOT_Y + FOOT_H / 2 + 1);
    if (hint) {
        lcd.setFont(BODY);
        lcd.setTextColor(TFT_WHITE, TFT_BLACK);
        lcd.setTextDatum(middle_left);
        lcd.drawString(hint, 4 + kw + 6, FOOT_Y + FOOT_H / 2 + 1);
    }
    if (right) {
        lcd.setFont(BODY);
        lcd.setTextColor(GREY, TFT_BLACK);
        lcd.setTextDatum(middle_right);
        lcd.drawString(right, 236, FOOT_Y + FOOT_H / 2 + 1);
    }
    lcd.setTextDatum(top_left);
}

void page(const char *art_name, uint16_t accent, const char *title, const char *body, const char *key,
          const char *hint, const char *right) {
    con_visible = false;
    page_accent = accent;
    lcd.startWrite();
    lcd.fillScreen(TFT_BLACK);
    art::draw(art_name, ART_X, ART_Y, ART_W, ART_H, accent);
    lcd.setTextDatum(top_left);
    lcd.setFont(TITLE);
    lcd.setTextColor(accent, TFT_BLACK);
    int y = wrap(title, TEXT_X, TEXT_Y, TEXT_W, TITLE_LINE);
    lcd.setFont(BODY);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    text_end_y = wrap(body ? body : "", TEXT_X, y + 2, TEXT_W);
    if (key) key_footer(key, hint, right);
    else if (hint) footer(TFT_LIGHTGREY, hint);
    lcd.endWrite();
}

void note(uint16_t color, const char *text) {
    int y = text_end_y + 2;
    lcd.startWrite();
    lcd.fillRect(TEXT_X, y, TEXT_W, LINE + 2, TFT_BLACK);
    lcd.setFont(TITLE);
    lcd.setTextColor(color, TFT_BLACK);
    lcd.drawString(text, TEXT_X, y);
    lcd.endWrite();
}

void progress(uint32_t done, uint32_t total) {
    int y = text_end_y + 4, w = TEXT_W, h = 12;
    if (y + h + 16 > FOOT_Y) y = FOOT_Y - h - 18;
    uint32_t pct = total ? done * 100 / total : 0;
    if (pct > 100) pct = 100;
    lcd.startWrite();
    lcd.drawRoundRect(TEXT_X, y, w, h, 3, TFT_DARKGREY);
    lcd.fillRoundRect(TEXT_X + 2, y + 2, (w - 4) * pct / 100, h - 4, 2, page_accent);
    lcd.fillRect(TEXT_X, y + h + 2, w, 16, TFT_BLACK);
    lcd.setFont(BODY);
    lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    char s[8];
    snprintf(s, sizeof s, "%lu%%", (unsigned long)pct);
    lcd.drawString(s, TEXT_X, y + h + 2);
    lcd.endWrite();
}

void spinner() {
    static uint32_t last;
    static int phase;
    if (millis() - last < 250) return;
    last = millis();
    phase = (phase + 1) % 4;
    int y = text_end_y + 10;
    if (y > FOOT_Y - 8) y = FOOT_Y - 8;
    lcd.startWrite();
    for (int i = 0; i < 3; i++)
        lcd.fillCircle(TEXT_X + 6 + i * 14, y, 4, i < phase ? page_accent : 0x2104);
    lcd.endWrite();
}

static void draw_menu_icon(int idx, int cx, int cy, uint16_t col) {
    if (idx == 0) {
        lcd.fillCircle(cx, cy + 6, 2, col);
        lcd.drawArc(cx, cy + 6, 6, 5, 225, 315, col);
        lcd.drawArc(cx, cy + 6, 10, 9, 225, 315, col);
    } else if (idx == 1) {
        lcd.drawRoundRect(cx - 8, cy - 10, 16, 20, 2, col);
        lcd.fillRect(cx - 5, cy - 7, 2, 4, col);
        lcd.fillRect(cx - 1, cy - 7, 2, 4, col);
        lcd.fillRect(cx + 3, cy - 7, 2, 4, col);
        lcd.fillTriangle(cx + 1, cy, cx - 4, cy + 5, cx, cy + 5, col);
        lcd.fillTriangle(cx - 1, cy + 9, cx + 4, cy + 4, cx, cy + 4, col);
    } else if (idx == 2) {
        lcd.drawRoundRect(cx - 9, cy - 9, 18, 18, 3, col);
        lcd.fillRect(cx - 2, cy - 6, 4, 12, col);
        lcd.fillRect(cx - 6, cy - 2, 12, 4, col);
    } else {
        lcd.drawRoundRect(cx - 10, cy - 8, 20, 16, 3, col);
        lcd.drawWideLine(cx - 6, cy - 4, cx - 2, cy, 1, col);
        lcd.drawWideLine(cx - 2, cy, cx - 6, cy + 4, 1, col);
        lcd.fillRect(cx, cy + 3, 6, 1, col);
    }
}

int home_menu(int initial_sel) {
    home_ui::State state = home_ui::initial_state(initial_sel);
    bool has_sd = sd_ready();
    uint32_t last_sd = millis();

    auto draw = [&]() {
        con_visible = false;
        lcd.startWrite();
        lcd.fillScreen(ui_present::COLOR_BG);
        ui_present::header("FM-1 Flasher", has_sd ? "SD OK" : "NO SD",
                           has_sd ? ui_present::COLOR_SUCCESS : ui_present::COLOR_MUTED);

        for (uint8_t i = 0; i < home_ui::ITEM_COUNT; i++) {
            const int x = 5 + (i & 1U) * 117;
            const int y = 27 + (i / 2) * 45;
            const bool active = i == state.selection;
            ui_present::card(x, y, home_ui::CARD_WIDTH, home_ui::CARD_HEIGHT, active);
            const uint16_t background = active ? ui_present::COLOR_SELECTED : ui_present::COLOR_PANEL;
            const uint16_t foreground = active ? ui_present::COLOR_PRIMARY : ui_present::COLOR_MUTED;
            draw_menu_icon(i, x + 19, y + home_ui::CARD_HEIGHT / 2, active ? ui_present::COLOR_ACCENT : foreground);
            ui_present::fitted_text(inspector_fonts::Barlow15, x + 36, y + 11, home_ui::CARD_LABEL_WIDTH,
                                    home_ui::label(i), foreground, background);
        }
        ui_present::footer(home_ui::footer_text());
        lcd.endWrite();
    };

    draw();
    wait_released();
    for (;;) {
        if (dbg_serial.available()) {
            int ch = dbg_serial.read();
            if (ch == 'T') {
                hub::debug_test();
                draw();
            } else if (ch == 'P') {
                report_fm1pkg_linkage();
            }
        }
        if (!has_sd && millis() - last_sd > 2500) {
            last_sd = millis();
            if (sd_ready()) {
                has_sd = true;
                draw();
            }
        }
        int k = read_key();
        if (!k) {
            delay(15);
            continue;
        }
        uint8_t action = 0;
        const home_ui::Effect effect = home_ui::transition(&state, home_ui::map_key(k), &action);
        if (effect == home_ui::EFFECT_REDRAW) {
            draw();
        } else if (effect == home_ui::EFFECT_HELP) {
            help_ui::run(state.selection);
            draw();
        } else if (effect == home_ui::EFFECT_SELECT) {
            wait_released();
            return action;
        }
    }
}

}  // namespace ui
