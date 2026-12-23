#include "ui.h"
#include "installation_log.h"
#include "diagnostic_log.h"

#include <algorithm>
#include <memory>
#include <stdarg.h>
#include <utility/Adafruit_TCA8418/Adafruit_TCA8418.h>
#include <utility/Keyboard/KeyboardReader/KeyboardReader.h>

#include "help_ui.h"
#include "home_ui.h"
#include "firmware_source_ui.h"
#include "inspector_fonts.h"
#include "rescue_ui.h"
#include "sdcard.h"
#include "ui_presentation.h"
#include "ui_key_repeat.h"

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
static bool log_continuation[LOG_LINES];
static int log_n;
static const char *con_title = "";
static uint16_t con_color = TFT_WHITE;
static char con_status[41];
static bool con_visible;  // the console is what the screen shows

static void draw_console() {
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    const char *state = con_color == TFT_RED ? "FAILED" :
                        (con_color == TFT_GREEN ? "READY" :
                         (con_color == TFT_ORANGE || con_color == TFT_YELLOW ? "ATTENTION" : nullptr));
    ui_present::instrument_header(con_title, state);
    static constexpr int VISIBLE_LOG_LINES = 4;
    int first = log_n > VISIBLE_LOG_LINES ? log_n - VISIBLE_LOG_LINES : 0;
    for (int i = first; i < log_n; i++) {
        ui_present::fitted_text(inspector_fonts::Barlow15, 8,
                                26 + (i - first) * inspector_fonts::Barlow15.line_height,
                                224, log_buf[i % LOG_LINES], ui_present::COLOR_PALE_ORANGE,
                                ui_present::COLOR_DARK_TEAL);
    }
    lcd.fillRect(0, contextual_ui::ACTION_Y, contextual_ui::SCREEN_WIDTH,
                 contextual_ui::ACTION_HEIGHT, ui_present::COLOR_DARK_ORANGE);
    ui_present::fitted_text(inspector_fonts::Barlow15, 6, contextual_ui::ACTION_LABEL_Y,
                            228, con_status, ui_present::COLOR_BAR_TEXT,
                            ui_present::COLOR_DARK_ORANGE);
    lcd.endWrite();
}

void ulog(const char *fmt, ...) {
    char line[160];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    dbg_serial.println(line);
    installation_log::capture(millis(), line);
    if (sd_ok) {
        char record[192];
        const int length = snprintf(record, sizeof record, "%9lu %s\n", (unsigned long)millis(), line);
        if (length > 0 && static_cast<size_t>(length) < sizeof record)
            diagnostic_log::append_record(record, static_cast<size_t>(length));
    }
    for (size_t off = 0, n = strlen(line); off < n || off == 0; off += 40) {
        const int slot = log_n % LOG_LINES;
        snprintf(log_buf[slot], 41, "%s", line + off);
        log_continuation[slot] = off > 0;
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

void hide_console() { con_visible = false; }

void show_console() {
    con_title = "Details";
    con_color = TFT_LIGHTGREY;
    snprintf(con_status, sizeof con_status, "Any key: back");
    con_visible = true;
    draw_console();
}

bool copy_log_text(char *output, size_t output_size) {
    if (!output || !output_size) return false;
    output[0] = 0;
    const int first = log_n > LOG_LINES ? log_n - LOG_LINES : 0;
    size_t used = 0;
    bool complete = true;
    for (int i = first; i < log_n; ++i) {
        const char *line = log_buf[i % LOG_LINES];
        const size_t length = strlen(line);
        const size_t separator = used && length && !log_continuation[i % LOG_LINES] ? 1 : 0;
        if (used + separator + length >= output_size) {
            const size_t available = output_size - used - 1;
            if (separator && available) output[used++] = ' ';
            const size_t remaining = output_size - used - 1;
            if (remaining) {
                const size_t copied = length < remaining ? length : remaining;
                memcpy(output + used, line, copied);
                used += copied;
            }
            output[used] = 0;
            complete = false;
            break;
        }
        if (separator) output[used++] = ' ';
        memcpy(output + used, line, length);
        used += length;
        output[used] = 0;
    }
    return complete;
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

static ui_key::Repeat navigation_repeat;

static int poll_key(bool navigation) {
    ui_present::service_header_battery(millis());
    if (!navigation) navigation_repeat.reset();
    bool g0 = g0_pressed();
    bool g0_edge = g0 && !g0_was;
    g0_was = g0;
    if (g0_edge) {
        navigation_repeat.reset();
        return '\n';
    }
    M5Cardputer.update();
    auto &kb = M5Cardputer.Keyboard;
    const bool changed = kb.isChange();
    if (!kb.isPressed()) {
        navigation_repeat.reset();
        return 0;
    }
    if (!changed && !navigation) return 0;
    const auto &st = kb.keysState();
    int key = 0;
    if (st.enter) key = '\n';
    else if (st.del) key = 27;
    else if (!st.word.empty()) {
        const char c = st.word[0];
        const int arrow = ui_key::normalize_cardputer_arrow(st.fn, c);
        key = arrow ? arrow : c == '`' ? 27 : tolower(static_cast<unsigned char>(c));
    }
    const int held = navigation && !g0 && !st.enter && !st.del && st.word.size() == 1 ? key : 0;
    const int repeated = navigation_repeat.poll(held, changed, millis());
    return changed ? key : repeated;
}

int read_key() { return poll_key(false); }
int read_navigation_key() { return poll_key(true); }

void wait_released() {
    navigation_repeat.reset();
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
    navigation_repeat.reset();
    if (g0_pressed()) return true;
    M5Cardputer.update();
    return M5Cardputer.Keyboard.isPressed() > 0;
}

// ---------------------------------------------------------------------------
// Guided Rescue pages share the approved instrument presentation. The Page
// data and accepted keys remain owned by guided.cpp.
static constexpr int FOOT_Y = contextual_ui::ACTION_Y;
static int text_end_y;           // where the page's words ended
static uint16_t page_accent;

void page(const char *art_name, uint16_t accent, const char *title, const char *body, const char *key,
          const char *hint, const char *right, const contextual_ui::Actions &actions) {
    con_visible = false;
    page_accent = accent;
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    const bool failure = art_name && strcmp(art_name, "error") == 0;
    const bool warning = art_name && strcmp(art_name, "warning") == 0;
    const bool success = art_name && strcmp(art_name, "success") == 0;
    ui_present::instrument_header(title, failure ? "FAILED" :
                                         (warning ? "WARNING" :
                                          (success ? "DONE" : "RESCUE")));
    const uint16_t semantic = failure ? ui_present::COLOR_ERROR :
                              (warning ? ui_present::COLOR_WARNING :
                               (success ? ui_present::COLOR_SUCCESS : ui_present::COLOR_TEAL_DIVIDER));
    lcd.fillRect(0, contextual_ui::HEADER_HEIGHT, 3,
                 contextual_ui::ACTION_Y - contextual_ui::HEADER_HEIGHT, semantic);
    help_ui::WrappedText wrapped;
    const char *page_body = body ? body : "";
    const ui_type::Font *body_font = &inspector_fonts::BarlowMedium18;
    help_ui::wrap_text(*body_font, page_body, rescue_ui::BODY_WIDTH, &wrapped);
    uint8_t maximum_lines = rescue_ui::MEDIUM_VISIBLE_LINES;
    if (wrapped.count > maximum_lines) {
        body_font = &inspector_fonts::Barlow15;
        maximum_lines = rescue_ui::COMPACT_VISIBLE_LINES;
        help_ui::wrap_text(*body_font, page_body, rescue_ui::BODY_WIDTH, &wrapped);
    }
    const uint8_t visible = wrapped.count < maximum_lines ? wrapped.count : maximum_lines;
    const ui_type::Rect clip = {rescue_ui::BODY_X, rescue_ui::BODY_Y, rescue_ui::BODY_WIDTH,
                                static_cast<int16_t>(maximum_lines * body_font->line_height)};
    for (uint8_t row = 0; row < visible; row++) {
        ui_present::text(*body_font, rescue_ui::BODY_X,
                         rescue_ui::BODY_Y + row * body_font->line_height,
                         wrapped.lines[row], ui_present::COLOR_PALE_ORANGE,
                         ui_present::COLOR_DARK_TEAL, 0, &clip);
    }
    text_end_y = rescue_ui::BODY_Y + visible * body_font->line_height;
    if (actions.left || actions.center || actions.right) {
        ui_present::instrument_action_bar(actions);
    } else if (hint) {
        ui_present::instrument_input_bar(hint, nullptr);
    }
    (void)key;
    (void)right;
    lcd.endWrite();
}

void note(uint16_t color, const char *text) {
    int y = text_end_y + 2;
    lcd.startWrite();
    lcd.fillRect(rescue_ui::BODY_X, y, rescue_ui::BODY_WIDTH, inspector_fonts::Barlow15.line_height,
                 ui_present::COLOR_DARK_TEAL);
    ui_present::fitted_text(inspector_fonts::Barlow15, rescue_ui::BODY_X, y, rescue_ui::BODY_WIDTH, text,
                            color, ui_present::COLOR_DARK_TEAL);
    lcd.endWrite();
}

void progress(uint32_t done, uint32_t total) {
    int y = text_end_y + 4, w = rescue_ui::BODY_WIDTH, h = 10;
    if (y + h + 18 > FOOT_Y) y = FOOT_Y - h - 18;
    uint32_t pct = total ? done * 100 / total : 0;
    if (pct > 100) pct = 100;
    lcd.startWrite();
    lcd.drawRoundRect(rescue_ui::BODY_X, y, w, h, 2, ui_present::COLOR_TEAL_DIVIDER);
    lcd.fillRoundRect(rescue_ui::BODY_X + 2, y + 2, (w - 4) * pct / 100, h - 4, 2, page_accent);
    lcd.fillRect(rescue_ui::BODY_X, y + h + 2, w, inspector_fonts::Barlow15.line_height,
                 ui_present::COLOR_DARK_TEAL);
    char s[8];
    snprintf(s, sizeof s, "%lu%%", (unsigned long)pct);
    ui_present::text(inspector_fonts::Barlow15, rescue_ui::BODY_X, y + h + 2, s,
                     ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);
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
        lcd.fillCircle(rescue_ui::BODY_X + 6 + i * 14, y, 4,
                       i < phase ? page_accent : ui_present::COLOR_TEAL_DIVIDER);
    lcd.endWrite();
}

int home_menu(int initial_sel) {
    home_ui::State state = home_ui::initial_state(initial_sel);

    auto draw = [&]() {
        con_visible = false;
        lcd.startWrite();
        lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
        ui_present::branded_instrument_header();

        for (uint8_t i = 0; i < home_ui::ITEM_COUNT; i++) {
            const int y = home_ui::LIST_Y + i * (home_ui::ROW_HEIGHT + home_ui::ROW_GAP);
            static const ui_present::ListIcon ICONS[home_ui::ITEM_COUNT] = {
                ui_present::ICON_INSTALL, ui_present::ICON_RESCUE,
                ui_present::ICON_ADVANCED, ui_present::ICON_SETTINGS,
            };
            ui_present::list_row(home_ui::LIST_X, y, home_ui::ROW_WIDTH, home_ui::ROW_HEIGHT,
                                 home_ui::label(i), i == state.selection, ICONS[i]);
        }
        ui_present::instrument_action_bar({"HELP", nullptr, "OPEN"});
        lcd.endWrite();
    };

    draw();
    wait_released();
    for (;;) {
        int k = read_navigation_key();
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

int firmware_source_menu(int initial_sel) {
    firmware_source_ui::State state = firmware_source_ui::initial_state(initial_sel);
    auto draw = [&]() {
        lcd.startWrite();
        lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
        ui_present::instrument_header("Select Firmware");
        static const ui_present::ListIcon ICONS[firmware_source_ui::ITEM_COUNT] = {
            ui_present::ICON_SD_CARD, ui_present::ICON_CLOUD,
        };
        for (uint8_t i = 0; i < firmware_source_ui::ITEM_COUNT; ++i) {
            const int y = 33 + i * 31;
            ui_present::list_row(8, y, 224, 27, firmware_source_ui::label(i),
                                 i == state.selection, ICONS[i]);
        }
        ui_present::instrument_action_bar({"BACK", nullptr, "OPEN"});
        lcd.endWrite();
    };
    draw();
    wait_released();
    for (;;) {
        const int key = read_navigation_key();
        if (!key) {
            delay(15);
            continue;
        }
        uint8_t action = 0;
        const firmware_source_ui::Effect effect =
            firmware_source_ui::transition(&state, contextual_ui::map_key(key), &action);
        if (effect == firmware_source_ui::EFFECT_REDRAW) draw();
        else if (effect == firmware_source_ui::EFFECT_BACK) {
            wait_released();
            return -1;
        } else if (effect == firmware_source_ui::EFFECT_SELECT) {
            wait_released();
            return action;
        }
    }
}

void settings_screen() {
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    ui_present::instrument_header("Settings");
    ui_present::instrument_body_line(34, "Wi-Fi, sorting and filters:");
    ui_present::instrument_body_line(59, "Firmware Hub > Options", ui_present::COLOR_PALE_TEAL);
    ui_present::instrument_action_bar({"BACK", nullptr, nullptr});
    lcd.endWrite();
    wait_released();
    for (;;) {
        const contextual_ui::Input input = contextual_ui::map_key(read_key());
        if (input == contextual_ui::INPUT_BACK || input == contextual_ui::INPUT_ACTION_LEFT) {
            wait_released();
            return;
        }
        delay(15);
    }
}

}  // namespace ui
