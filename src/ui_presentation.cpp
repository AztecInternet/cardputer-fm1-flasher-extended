#include "ui_presentation.h"

#ifdef ARDUINO

#include "inspector_fonts.h"
#include "ui.h"

namespace ui_present {

namespace {

static constexpr int SCREEN_WIDTH = 240;
static constexpr int SCREEN_HEIGHT = 135;
static constexpr int HEADER_HEIGHT = 24;
static constexpr int FOOTER_Y = 116;
static constexpr ui_type::Rect SCREEN_CLIP = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};

static void lcd_pixel(void *, int16_t x, int16_t y, uint16_t color) { lcd.writePixel(x, y, color); }

static const ui_type::Surface SURFACE = {SCREEN_WIDTH, SCREEN_HEIGHT, nullptr, lcd_pixel};

}  // namespace

int text(const ui_type::Font &font, int x, int y, const char *value, uint16_t color, uint16_t background,
         int spacing, const ui_type::Rect *clip) {
    return ui_type::draw_text(SURFACE, clip ? *clip : SCREEN_CLIP, font, x, y, value, color, background, spacing);
}

void fitted_text(const ui_type::Font &font, int x, int y, int maximum_width, const char *value,
                 uint16_t color, uint16_t background, int spacing) {
    char shortened[48];
    ui_type::ellipsize(font, value, maximum_width, shortened, sizeof shortened, spacing);
    const ui_type::Rect clip = {static_cast<int16_t>(x), static_cast<int16_t>(y),
                                static_cast<int16_t>(maximum_width), static_cast<int16_t>(font.line_height)};
    text(font, x, y, shortened, color, background, spacing, &clip);
}

void text_right(const ui_type::Font &font, int right, int y, const char *value, uint16_t color,
                uint16_t background, int spacing) {
    text(font, right - ui_type::text_width(font, value, spacing), y, value, color, background, spacing);
}

void text_center(const ui_type::Font &font, int center, int y, const char *value, uint16_t color,
                 uint16_t background, int spacing) {
    text(font, center - ui_type::text_width(font, value, spacing) / 2, y, value, color, background, spacing);
}

void header(const char *title, const char *status, uint16_t status_color) {
    const int status_width = ui_type::text_width(inspector_fonts::Barlow15, status, 0);
    fitted_text(inspector_fonts::Barlow18, 6, 0, SCREEN_WIDTH - status_width - 20, title, COLOR_PRIMARY);
    text_right(inspector_fonts::Barlow15, 234, 2, status, status_color);
    lcd.drawFastHLine(0, HEADER_HEIGHT - 1, SCREEN_WIDTH, COLOR_SEPARATOR);
}

void footer(const char *hint) {
    lcd.drawFastHLine(0, FOOTER_Y, SCREEN_WIDTH, COLOR_SEPARATOR);
    text_center(inspector_fonts::Barlow15, SCREEN_WIDTH / 2, FOOTER_Y + 1, hint, COLOR_MUTED);
}

void card(int x, int y, int width, int height, bool selected) {
    const uint16_t background = selected ? COLOR_SELECTED : COLOR_PANEL;
    lcd.fillRoundRect(x, y, width, height, 4, background);
    lcd.drawRoundRect(x, y, width, height, 4, selected ? COLOR_ACCENT : COLOR_SEPARATOR);
    if (selected) lcd.fillRect(x, y + 5, 3, height - 10, COLOR_ACCENT);
}

}  // namespace ui_present

#endif