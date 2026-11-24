#include "inspector_ui.h"

#include <stdio.h>
#include <string.h>

#include "ui_keys.h"

namespace inspector_ui {

namespace {

static const DemoFixture DEMO = {
    true,
    "TEST_PACKAGE.fwsc",
    "FWSC",
    "DEMO VALUE",
    "DEMO VALUE",
    "TEST_DEVICE_A",
    "Unknown",
    "Insufficient",
    "Not verified",
    {
        {"Part 1", "TEST_COMPONENT_1", "Generic component", "DEMO VALUE", "Unverified role"},
        {"Part 2", "TEST_COMPONENT_2", "Generic component", "DEMO VALUE", "Unverified role"},
    },
    "NOT EVALUATED",
    "No real preflight performed",
};

static constexpr uint8_t SELECTION_COUNTS[SECTION_COUNT] = {4, 3, 2, 1};

static void normalize(State *state) {
    if (state->entry_selection >= ENTRY_ITEM_COUNT) state->entry_selection = ENTRY_ITEM_COUNT - 1;
    if (static_cast<uint8_t>(state->section) >= SECTION_COUNT) state->section = SECTION_FILE;
    for (uint8_t section = 0; section < SECTION_COUNT; section++) {
        const uint8_t count = SELECTION_COUNTS[section];
        if (state->section_selection[section] >= count) state->section_selection[section] = count - 1;
    }
    if (state->detail_part >= MAX_PARTS) state->detail_part = MAX_PARTS - 1;
}

static uint8_t detail_lines(DetailKind detail) {
    switch (detail) {
        case DETAIL_FILE:
            return 6;
        case DETAIL_IDENTITY:
            return 6;
        case DETAIL_PART:
            return 6;
        case DETAIL_SAFETY:
            return 6;
        default:
            return 0;
    }
}

}  // namespace

const DemoFixture &demo_fixture() { return DEMO; }

State initial_state() { return State{}; }

uint8_t selection_count(Section section) {
    const uint8_t index = static_cast<uint8_t>(section);
    return index < SECTION_COUNT ? SELECTION_COUNTS[index] : 0;
}

uint8_t detail_line_count(const State &state) {
    if (state.view == VIEW_ABOUT) return 6;
    if (state.view == VIEW_BROWSE_PLACEHOLDER) return 2;
    return detail_lines(state.detail);
}

const char *section_name(Section section) {
    static const char *const NAMES[SECTION_COUNT] = {"FILE", "IDENTITY", "PARTS", "SAFETY"};
    const uint8_t index = static_cast<uint8_t>(section);
    return index < SECTION_COUNT ? NAMES[index] : "FILE";
}

Input map_key(int key) {
    // Direct punctuation navigation is intentionally scoped to Inspector. The
    // global reader continues to return ordinary punctuation everywhere else.
    if (key == ui_key::LEFT || key == ',' || key == 'a' || key == 'h') return INPUT_LEFT;
    if (key == ui_key::RIGHT || key == '/' || key == 'd' || key == 'l') return INPUT_RIGHT;
    if (key == ui_key::UP || key == ';' || key == 'w' || key == 'k') return INPUT_UP;
    if (key == ui_key::DOWN || key == '.' || key == 's' || key == 'j') return INPUT_DOWN;
    if (key == '\n') return INPUT_ENTER;
    if (key == 27) return INPUT_ESCAPE;
    return INPUT_NONE;
}

Effect transition(State *state, Input input) {
    if (!state) return EFFECT_NONE;
    normalize(state);
    if (input == INPUT_NONE) return EFFECT_NONE;

    if (state->view == VIEW_ENTRY) {
        if (input == INPUT_UP && state->entry_selection > 0) {
            state->entry_selection--;
            return EFFECT_REDRAW;
        }
        if (input == INPUT_DOWN && state->entry_selection + 1 < ENTRY_ITEM_COUNT) {
            state->entry_selection++;
            return EFFECT_REDRAW;
        }
        if (input == INPUT_ENTER) {
            if (state->entry_selection == 0) state->view = VIEW_BROWSE_PLACEHOLDER;
            else if (state->entry_selection == 1) state->view = VIEW_DEMO;
            else state->view = VIEW_ABOUT;
            state->detail_scroll = 0;
            return EFFECT_REDRAW;
        }
        if (input == INPUT_ESCAPE) return EFFECT_EXIT;
        return EFFECT_NONE;
    }

    if (state->view == VIEW_DEMO) {
        if (input == INPUT_ESCAPE) {
            state->view = VIEW_ENTRY;
            return EFFECT_REDRAW;
        }
        if (input == INPUT_LEFT || input == INPUT_RIGHT) {
            const uint8_t current = static_cast<uint8_t>(state->section);
            state->section = static_cast<Section>(input == INPUT_LEFT ? (current + SECTION_COUNT - 1) % SECTION_COUNT
                                                                      : (current + 1) % SECTION_COUNT);
            return EFFECT_REDRAW;
        }
        const uint8_t section = static_cast<uint8_t>(state->section);
        uint8_t &selection = state->section_selection[section];
        const uint8_t count = selection_count(state->section);
        if (input == INPUT_UP && selection > 0) {
            selection--;
            return EFFECT_REDRAW;
        }
        if (input == INPUT_DOWN && selection + 1 < count) {
            selection++;
            return EFFECT_REDRAW;
        }
        if (input == INPUT_ENTER) {
            state->detail_scroll = 0;
            state->detail_part = 0;
            if (state->section == SECTION_FILE) state->detail = DETAIL_FILE;
            else if (state->section == SECTION_IDENTITY) state->detail = DETAIL_IDENTITY;
            else if (state->section == SECTION_PARTS) {
                state->detail = DETAIL_PART;
                state->detail_part = selection;
            } else state->detail = DETAIL_SAFETY;
            state->view = VIEW_DETAIL;
            return EFFECT_REDRAW;
        }
        return EFFECT_NONE;
    }

    if (state->view == VIEW_DETAIL) {
        if (input == INPUT_ESCAPE) {
            state->view = VIEW_DEMO;
            state->detail_scroll = 0;
            return EFFECT_REDRAW;
        }
    } else if (state->view == VIEW_ABOUT || state->view == VIEW_BROWSE_PLACEHOLDER) {
        if (input == INPUT_ESCAPE) {
            state->view = VIEW_ENTRY;
            state->detail_scroll = 0;
            return EFFECT_REDRAW;
        }
    }

    const uint8_t lines = detail_line_count(*state);
    const uint8_t maximum_scroll = lines > DETAIL_VISIBLE_LINES ? lines - DETAIL_VISIBLE_LINES : 0;
    if (input == INPUT_UP && state->detail_scroll > 0) {
        state->detail_scroll--;
        return EFFECT_REDRAW;
    }
    if (input == INPUT_DOWN && state->detail_scroll < maximum_scroll) {
        state->detail_scroll++;
        return EFFECT_REDRAW;
    }
    return EFFECT_NONE;
}

bool truncate_label(const char *input, char *output, size_t output_size, size_t max_chars) {
    if (!output || output_size == 0) return false;
    output[0] = 0;
    if (!input) return false;

    const size_t input_length = strlen(input);
    size_t limit = max_chars;
    if (limit >= output_size) limit = output_size - 1;
    if (input_length <= limit) {
        memcpy(output, input, input_length + 1);
        return false;
    }
    if (limit <= 3) {
        for (size_t i = 0; i < limit; i++) output[i] = '.';
        output[limit] = 0;
        return true;
    }
    memcpy(output, input, limit - 3);
    memcpy(output + limit - 3, "...", 4);
    return true;
}

}  // namespace inspector_ui

#ifdef ARDUINO

#include "ui.h"
#include "inspector_fonts.h"
#include "ui_typography.h"

namespace inspector_ui {

namespace {

// Native Cardputer ADV layout: 240 x 135 landscape pixels.
static constexpr int SCREEN_W = 240;
static constexpr int SCREEN_H = 135;
static constexpr int HEADER_H = 24;
static constexpr int FOOTER_Y = 116, FOOTER_H = 19;
static constexpr int ROW_X = 5, ROW_W = 230, ROW_H = 20;
static constexpr int ROW_FIRST_Y = 27;
static constexpr int TEXT_X = 10, VALUE_X = 72;
static constexpr uint16_t COLOR_BG = 0x0000;
static constexpr uint16_t COLOR_PANEL = 0x0841;
static constexpr uint16_t COLOR_SELECTED = 0x10A2;
static constexpr uint16_t COLOR_SEPARATOR = 0x2945;
static constexpr uint16_t COLOR_ACCENT = ui::CYAN;
static constexpr uint16_t COLOR_PRIMARY = 0xEF7D;
static constexpr uint16_t COLOR_MUTED = 0x8C51;
static constexpr uint16_t COLOR_WARNING = ui::YELLOW;
static constexpr uint16_t COLOR_ERROR = ui::RED;
static constexpr uint16_t COLOR_SUCCESS = ui::GREEN;
static constexpr ui_type::Rect SCREEN_CLIP = {0, 0, SCREEN_W, SCREEN_H};

static void lcd_pixel(void *, int16_t x, int16_t y, uint16_t color) { lcd.writePixel(x, y, color); }

static const ui_type::Surface SURFACE = {SCREEN_W, SCREEN_H, nullptr, lcd_pixel};

static int text(const ui_type::Font &font, int x, int y, const char *value, uint16_t color,
                uint16_t background = COLOR_BG, int spacing = 0, const ui_type::Rect &clip = SCREEN_CLIP) {
    return ui_type::draw_text(SURFACE, clip, font, x, y, value, color, background, spacing);
}

static void text_right(const ui_type::Font &font, int right, int y, const char *value, uint16_t color, int spacing = 0) {
    text(font, right - ui_type::text_width(font, value, spacing), y, value, color, COLOR_BG, spacing);
}

static void text_center(const ui_type::Font &font, int center, int y, const char *value, uint16_t color,
                        uint16_t background = COLOR_BG, int spacing = 0) {
    text(font, center - ui_type::text_width(font, value, spacing) / 2, y, value, color, background, spacing);
}

static void fitted_text(const ui_type::Font &font, int x, int y, int maximum_width, const char *value, uint16_t color,
                        uint16_t background = COLOR_BG, int spacing = 0) {
    char shortened[48];
    ui_type::ellipsize(font, value, maximum_width, shortened, sizeof shortened, spacing);
    const ui_type::Rect clip = {static_cast<int16_t>(x), static_cast<int16_t>(y), static_cast<int16_t>(maximum_width),
                                static_cast<int16_t>(font.line_height)};
    text(font, x, y, shortened, color, background, spacing, clip);
}

static void begin_screen(const char *title, const char *indicator, bool demo) {
    lcd.startWrite();
    lcd.fillScreen(COLOR_BG);
    text(inspector_fonts::Barlow18, 6, 0, title, COLOR_PRIMARY);
    if (demo) {
        const int badge_w = ui_type::text_width(inspector_fonts::Barlow15, "DEMO", 1) + 10;
        const int badge_x = indicator ? 164 : SCREEN_W - badge_w - 6;
        lcd.drawRoundRect(badge_x, 4, badge_w, 16, 3, COLOR_WARNING);
        text_center(inspector_fonts::Barlow15, badge_x + badge_w / 2, 2, "DEMO", COLOR_WARNING, COLOR_BG, 1);
    }
    if (indicator) {
        text_right(inspector_fonts::Barlow15, 234, 2, indicator, COLOR_MUTED);
    }
    lcd.drawFastHLine(0, HEADER_H - 1, SCREEN_W, COLOR_SEPARATOR);
}

static void end_screen(const char *footer) {
    lcd.drawFastHLine(0, FOOTER_Y, SCREEN_W, COLOR_SEPARATOR);
    text_center(inspector_fonts::Barlow15, SCREEN_W / 2, FOOTER_Y + 1, footer, COLOR_MUTED);
    lcd.endWrite();
}

static void draw_row(int row, bool selected, const char *label, const char *value, uint16_t value_color = COLOR_PRIMARY) {
    const int y = ROW_FIRST_Y + row * ROW_H;
    const uint16_t bg = selected ? COLOR_SELECTED : COLOR_BG;
    if (selected) {
        lcd.fillRect(ROW_X, y - 1, ROW_W, ROW_H - 1, bg);
        lcd.fillRect(ROW_X, y - 1, 2, ROW_H - 1, COLOR_ACCENT);
    }
    fitted_text(inspector_fonts::Barlow15, TEXT_X, y, VALUE_X - TEXT_X - 5, label,
                selected ? COLOR_PRIMARY : COLOR_MUTED, bg);
    fitted_text(inspector_fonts::Barlow15, VALUE_X, y, SCREEN_W - VALUE_X - 8, value,
                selected ? COLOR_PRIMARY : value_color, bg);
    if (!selected) lcd.drawFastHLine(TEXT_X, y + ROW_H - 2, SCREEN_W - TEXT_X - 8, COLOR_PANEL);
}

static void draw_entry(const State &state) {
    static const char *const ITEMS[ENTRY_ITEM_COUNT] = {"Browse Firmware", "Demo Inspection", "About Inspector"};
    begin_screen("Firmware Inspector", nullptr, false);
    for (uint8_t i = 0; i < ENTRY_ITEM_COUNT; i++) draw_row(i, state.entry_selection == i, "", ITEMS[i]);
    text(inspector_fonts::Barlow15, 10, 91, "DEMO ONLY", COLOR_WARNING, COLOR_BG, 1);
    text_right(inspector_fonts::Barlow15, 232, 91, "READ ONLY", COLOR_MUTED, 1);
    end_screen(";UP .DOWN ENTER ESC");
}

static void draw_demo(const State &state) {
    char page[4];
    snprintf(page, sizeof page, "%u/4", static_cast<unsigned>(state.section) + 1);
    begin_screen(section_name(state.section), page, true);
    const uint8_t selected = state.section_selection[static_cast<uint8_t>(state.section)];

    if (state.section == SECTION_FILE) {
        draw_row(0, selected == 0, "File", DEMO.file_name);
        draw_row(1, selected == 1, "Format", DEMO.format);
        draw_row(2, selected == 2, "Size", DEMO.size, COLOR_WARNING);
        draw_row(3, selected == 3, "Integrity", DEMO.integrity, COLOR_WARNING);
    } else if (state.section == SECTION_IDENTITY) {
        draw_row(0, selected == 0, "Identity", DEMO.identity, COLOR_WARNING);
        draw_row(1, selected == 1, "Evidence", DEMO.evidence, COLOR_WARNING);
        draw_row(2, selected == 2, "Status", DEMO.identity_status, COLOR_ERROR);
    } else if (state.section == SECTION_PARTS) {
        draw_row(0, selected == 0, DEMO.parts[0].label, DEMO.parts[0].identifier);
        draw_row(1, selected == 1, DEMO.parts[1].label, DEMO.parts[1].identifier);
        text(inspector_fonts::Barlow15, 10, 72, "UNVERIFIED COMPONENTS", COLOR_WARNING, COLOR_BG, 1);
    } else {
        lcd.fillRect(6, 29, 228, 30, COLOR_PANEL);
        lcd.fillRect(6, 29, 2, 30, COLOR_ERROR);
        text(inspector_fonts::Barlow18, 13, 31, DEMO.safety_status, COLOR_ERROR, COLOR_PANEL, 1);
        fitted_text(inspector_fonts::Barlow15, 10, 65, 222, DEMO.safety_summary, COLOR_PRIMARY);
        draw_row(3, selected == 0, "", "Safety details", COLOR_WARNING);
    }
    end_screen(";UP .DOWN ,LEFT /RIGHT ENTER ESC");
}

static const char *detail_line(const State &state, uint8_t line) {
    static char part_line[48];
    if (state.view == VIEW_ABOUT) {
        static const char *const LINES[] = {"Read-only interface shell", "Demonstration data only", "No SD inspection performed",
                                             "No device connection", "No plan is authorised", "Real inspection: next task"};
        return LINES[line];
    }
    if (state.view == VIEW_BROWSE_PLACEHOLDER) {
        static const char *const LINES[] = {"SD inspection coming next", "No SD file was inspected"};
        return LINES[line];
    }
    if (state.detail == DETAIL_FILE) {
        static const char *const LINES[] = {"Full filename:", "TEST_PACKAGE.fwsc", "Format: FWSC", "Size: DEMO VALUE",
                                             "Integrity: DEMO VALUE", "Source: fixed DEMO fixture"};
        return LINES[line];
    }
    if (state.detail == DETAIL_IDENTITY) {
        static const char *const LINES[] = {"Identity: Unknown", "Evidence: Insufficient", "Structure is not identity",
                                             "Filenames do not prove it", "Recognition does not", "authorise flashing"};
        return LINES[line];
    }
    if (state.detail == DETAIL_PART) {
        const DemoPart &part = DEMO.parts[state.detail_part < MAX_PARTS ? state.detail_part : 0];
        switch (line) {
            case 0:
                snprintf(part_line, sizeof part_line, "Component: %u", static_cast<unsigned>(state.detail_part) + 1);
                return part_line;
            case 1:
                return part.identifier;
            case 2:
                return part.type;
            case 3:
                return "Size: DEMO VALUE";
            case 4:
                return part.role;
            default:
                return "No address claimed";
        }
    }
    static const char *const SAFETY_LINES[] = {"NOT EVALUATED", "Recipe trust not verified", "Backup not verified",
                                                "Recovery not verified", "Flashing: BLOCKED", "This demo cannot flash"};
    return SAFETY_LINES[line];
}

static void draw_detail(const State &state) {
    const bool placeholder = state.view == VIEW_BROWSE_PLACEHOLDER;
    const bool about = state.view == VIEW_ABOUT;
    const char *title = placeholder ? "Browse Firmware" : about ? "About Inspector" : "Details";
    const bool demo = state.view == VIEW_DETAIL;
    begin_screen(title, nullptr, demo);
    const uint8_t count = detail_line_count(state);
    for (uint8_t row = 0; row < DETAIL_VISIBLE_LINES; row++) {
        const uint8_t line = state.detail_scroll + row;
        if (line >= count) break;
        uint16_t color = COLOR_PRIMARY;
        if (state.detail == DETAIL_SAFETY && line == 0) color = COLOR_ERROR;
        else if (placeholder && line == 0) color = COLOR_WARNING;
        else if (strstr(detail_line(state, line), "Unknown") || strstr(detail_line(state, line), "Insufficient") ||
                 strstr(detail_line(state, line), "Unverified") || strstr(detail_line(state, line), "not verified")) {
            color = COLOR_WARNING;
        } else if (strstr(detail_line(state, line), "verified success")) {
            color = COLOR_SUCCESS;
        }
        fitted_text(inspector_fonts::Barlow15, 9, ROW_FIRST_Y + row * ROW_H, 222, detail_line(state, line), color);
        if (row + 1 < DETAIL_VISIBLE_LINES) {
            lcd.drawFastHLine(9, ROW_FIRST_Y + row * ROW_H + 18, 222, COLOR_PANEL);
        }
    }
    end_screen(count > DETAIL_VISIBLE_LINES ? ";UP .DOWN SCROLL ESC" : "ESC BACK");
}

static void draw(const State &state) {
    if (state.view == VIEW_ENTRY) draw_entry(state);
    else if (state.view == VIEW_DEMO) draw_demo(state);
    else draw_detail(state);
}

}  // namespace

void run() {
    State state = initial_state();
    draw(state);
    ui::wait_released();
    for (;;) {
        const int key = ui::read_key();
        if (!key) {
            delay(15);
            continue;
        }
        const Effect effect = transition(&state, map_key(key));
        if (effect == EFFECT_EXIT) {
            ui::wait_released();
            return;
        }
        if (effect == EFFECT_REDRAW) draw(state);
    }
}

}  // namespace inspector_ui

#endif