#pragma once

#include <stdint.h>

#include "battery_ui.h"
#include "contextual_ui.h"
#include "ui_typography.h"

namespace ui_present {

constexpr uint16_t rgb565(uint8_t red, uint8_t green, uint8_t blue) {
    return static_cast<uint16_t>(((red & 0xF8u) << 8) | ((green & 0xFCu) << 3) | (blue >> 3));
}

// Central orange/teal instrument palette. Keep semantic status colours below.
static constexpr uint16_t COLOR_DARK_TEAL = rgb565(0x06, 0x3D, 0x38);
static constexpr uint16_t COLOR_DARK_ORANGE = rgb565(0xA8, 0x44, 0x0A);
static constexpr uint16_t COLOR_PALE_ORANGE = rgb565(0xFF, 0xD2, 0xA0);
static constexpr uint16_t COLOR_PALE_TEAL = rgb565(0xC5, 0xED, 0xE2);
static constexpr uint16_t COLOR_INSTRUMENT_SELECTED = rgb565(0xB5, 0xE5, 0xD8);
static constexpr uint16_t COLOR_TEAL_DIVIDER = rgb565(0x4A, 0x87, 0x7E);

// Existing screen palette remains available until each screen is explicitly redesigned.
static constexpr uint16_t COLOR_BG = 0x0000;
static constexpr uint16_t COLOR_PANEL = 0x0841;
static constexpr uint16_t COLOR_SELECTED = 0x10A2;
static constexpr uint16_t COLOR_SEPARATOR = 0x2945;
static constexpr uint16_t COLOR_ACCENT = 0x065F;
static constexpr uint16_t COLOR_PRIMARY = 0xEF7D;
static constexpr uint16_t COLOR_MUTED = 0x8C51;
static constexpr uint16_t COLOR_SELECTED_TEXT = COLOR_DARK_TEAL;
static constexpr uint16_t COLOR_BAR_TEXT = COLOR_PALE_TEAL;
static constexpr uint16_t COLOR_WARNING = 0xFEA1;
static constexpr uint16_t COLOR_ERROR = 0xF9C6;
static constexpr uint16_t COLOR_SUCCESS = 0x2F2D;

enum ListIcon : uint8_t {
    ICON_NONE = 0,
    ICON_INSTALL,
    ICON_RESCUE,
    ICON_ADVANCED,
    ICON_SETTINGS,
    ICON_SD_CARD,
    ICON_CLOUD,
    ICON_FIRMWARE,
    ICON_FAVOURITE,
    ICON_EMPTY_CELL,
    ICON_SYNTH,
    ICON_GROOVEBOX,
    ICON_DRUMS,
    ICON_TRACKER,
    ICON_CHORDS,
    ICON_TOOLS,
    ICON_CATEGORY_CHIP,
    ICON_ALL_CATEGORIES,
};

// Browser titles may reclaim the counter area when it is not displayed.
constexpr int browser_title_width(int status_width) {
    return battery_ui::REGION_X - (status_width ? 20 + status_width : 10);
}

#ifdef ARDUINO
int text(const ui_type::Font &font, int x, int y, const char *value, uint16_t color,
         uint16_t background = COLOR_BG, int spacing = 0, const ui_type::Rect *clip = nullptr);
void fitted_text(const ui_type::Font &font, int x, int y, int maximum_width, const char *value,
                 uint16_t color, uint16_t background = COLOR_BG, int spacing = 0);
void text_right(const ui_type::Font &font, int right, int y, const char *value, uint16_t color,
                uint16_t background = COLOR_BG, int spacing = 0);
void text_center(const ui_type::Font &font, int center, int y, const char *value, uint16_t color,
                 uint16_t background = COLOR_BG, int spacing = 0);
void header(const char *title, const char *status, uint16_t status_color);
void instrument_header(const char *title, const char *status = nullptr,
                       uint16_t status_color = COLOR_BAR_TEXT);
void instrument_browser_header(const char *title, const char *status, bool compact);
void branded_instrument_header();
void service_header_battery(uint32_t now_ms);
void footer(const char *hint);
void card(int x, int y, int width, int height, bool selected);
void list_row(int x, int y, int width, int height, const char *label, bool selected,
              ListIcon icon = ICON_NONE, const char *secondary = nullptr);
void instrument_tile(int x, int y, int width, int height, const char *label,
                     const char *metadata, bool selected, ListIcon icon = ICON_NONE);
void action_bar(const contextual_ui::Actions &actions);
void instrument_action_bar(const contextual_ui::Actions &actions);
void instrument_input_bar(const char *left, const char *right);
void instrument_body_line(int y, const char *value, uint16_t color = COLOR_PALE_ORANGE);
#endif

}  // namespace ui_present