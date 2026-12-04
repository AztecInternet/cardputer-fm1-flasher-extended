#pragma once

#include <stdint.h>

#include "ui_typography.h"

namespace ui_present {

static constexpr uint16_t COLOR_BG = 0x0000;
static constexpr uint16_t COLOR_PANEL = 0x0841;
static constexpr uint16_t COLOR_SELECTED = 0x10A2;
static constexpr uint16_t COLOR_SEPARATOR = 0x2945;
static constexpr uint16_t COLOR_ACCENT = 0x065F;
static constexpr uint16_t COLOR_PRIMARY = 0xEF7D;
static constexpr uint16_t COLOR_MUTED = 0x8C51;
static constexpr uint16_t COLOR_WARNING = 0xFEA1;
static constexpr uint16_t COLOR_ERROR = 0xF9C6;
static constexpr uint16_t COLOR_SUCCESS = 0x2F2D;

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
void footer(const char *hint);
void card(int x, int y, int width, int height, bool selected);
#endif

}  // namespace ui_present