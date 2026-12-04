#include "ui_presentation.h"

#ifdef ARDUINO

#include "inspector_fonts.h"
#include "ui.h"

namespace ui_present {

namespace {

static constexpr int SCREEN_WIDTH = contextual_ui::SCREEN_WIDTH;
static constexpr int SCREEN_HEIGHT = contextual_ui::SCREEN_HEIGHT;
static constexpr int HEADER_HEIGHT = contextual_ui::HEADER_HEIGHT;
static constexpr int FOOTER_Y = 116;
static constexpr ui_type::Rect SCREEN_CLIP = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};

static void lcd_pixel(void *, int16_t x, int16_t y, uint16_t color) { lcd.writePixel(x, y, color); }

static const ui_type::Surface SURFACE = {SCREEN_WIDTH, SCREEN_HEIGHT, nullptr, lcd_pixel};

static void draw_icon(ListIcon icon, int x, int y, uint16_t color) {
    switch (icon) {
        case ICON_INSTALL:
            lcd.fillTriangle(x, y, x, y + 12, x + 10, y + 6, color);
            break;
        case ICON_RESCUE:
            lcd.drawCircle(x + 6, y + 6, 6, color);
            lcd.drawCircle(x + 6, y + 6, 2, color);
            lcd.drawFastHLine(x + 1, y + 6, 4, color);
            lcd.drawFastHLine(x + 8, y + 6, 4, color);
            break;
        case ICON_ADVANCED:
            for (int row = 0; row < 3; ++row) {
                const int line_y = y + 2 + row * 4;
                lcd.drawFastHLine(x, line_y, 12, color);
                lcd.fillCircle(x + (row == 1 ? 8 : 4), line_y, 2, color);
            }
            break;
        case ICON_SETTINGS:
            lcd.drawCircle(x + 6, y + 6, 6, color);
            lcd.drawCircle(x + 6, y + 6, 2, color);
            lcd.drawFastVLine(x + 6, y - 1, 3, color);
            lcd.drawFastVLine(x + 6, y + 11, 3, color);
            break;
        case ICON_SD_CARD:
            lcd.drawRect(x + 1, y, 11, 14, color);
            lcd.drawFastHLine(x + 3, y + 3, 7, color);
            lcd.drawFastVLine(x + 4, y, 4, color);
            lcd.drawFastVLine(x + 8, y, 4, color);
            break;
        case ICON_CLOUD:
            lcd.drawCircle(x + 5, y + 7, 4, color);
            lcd.drawCircle(x + 10, y + 5, 5, color);
            lcd.drawFastHLine(x + 2, y + 11, 12, color);
            break;
        case ICON_FIRMWARE:
            lcd.drawRect(x + 2, y + 1, 10, 12, color);
            lcd.drawFastHLine(x, y + 4, 2, color);
            lcd.drawFastHLine(x, y + 9, 2, color);
            lcd.drawFastHLine(x + 12, y + 4, 2, color);
            lcd.drawFastHLine(x + 12, y + 9, 2, color);
            break;
        default:
            break;
    }
}

}  // namespace

int text(const ui_type::Font &font, int x, int y, const char *value, uint16_t color, uint16_t background,
         int spacing, const ui_type::Rect *clip) {
    return ui_type::draw_text(SURFACE, clip ? *clip : SCREEN_CLIP, font, x, y, value, color, background, spacing);
}

void fitted_text(const ui_type::Font &font, int x, int y, int maximum_width, const char *value,
                 uint16_t color, uint16_t background, int spacing) {
    char shortened[128];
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
    lcd.fillRect(0, 0, SCREEN_WIDTH, HEADER_HEIGHT, COLOR_ACCENT);
    fitted_text(inspector_fonts::Barlow18, 6, 1, SCREEN_WIDTH - status_width - 20, title, COLOR_PRIMARY, COLOR_ACCENT);
    text_right(inspector_fonts::Barlow15, 234, 3, status, status_color, COLOR_ACCENT);
}

void instrument_header(const char *title, const char *status) {
    if (!status) status = "";
    const int status_width = ui_type::text_width(inspector_fonts::Barlow15, status, 0);
    lcd.fillRect(0, 0, SCREEN_WIDTH, HEADER_HEIGHT, COLOR_DARK_ORANGE);
    fitted_text(inspector_fonts::Barlow18, 6, 1, SCREEN_WIDTH - status_width - 20,
                title, COLOR_BAR_TEXT, COLOR_DARK_ORANGE);
    text_right(inspector_fonts::Barlow15, 234, 3, status, COLOR_BAR_TEXT, COLOR_DARK_ORANGE);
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

void list_row(int x, int y, int width, int height, const char *label, bool selected,
              ListIcon icon, const char *secondary) {
    const uint16_t background = selected ? COLOR_INSTRUMENT_SELECTED : COLOR_DARK_TEAL;
    const uint16_t foreground = selected ? COLOR_SELECTED_TEXT : COLOR_PALE_ORANGE;
    if (selected) lcd.fillRoundRect(x, y, width, height, 2, background);
    const int icon_x = x + 5;
    const int icon_y = y + (height - 14) / 2;
    const int label_x = icon == ICON_NONE ? x + 5 : x + 24;
    draw_icon(icon, icon_x, icon_y, foreground);
    const int secondary_width = secondary && secondary[0]
                                    ? ui_type::text_width(inspector_fonts::Barlow15, secondary, 0) : 0;
    const int label_width = width - (label_x - x) - secondary_width - (secondary_width ? 12 : 5);
    fitted_text(inspector_fonts::BarlowMedium18, label_x, y, label_width, label, foreground, background);
    if (secondary_width) {
        text_right(inspector_fonts::Barlow15, x + width - 5, y + 2, secondary, foreground, background);
    }
}

void instrument_tile(int x, int y, int width, int height, const char *label,
                     const char *metadata, bool selected) {
    const uint16_t background = selected ? COLOR_INSTRUMENT_SELECTED : COLOR_DARK_TEAL;
    const uint16_t primary = selected ? COLOR_SELECTED_TEXT : COLOR_PALE_ORANGE;
    const uint16_t secondary = selected ? COLOR_SELECTED_TEXT : COLOR_PALE_TEAL;
    lcd.fillRect(x, y, width, height, background);
    lcd.drawRect(x, y, width, height, selected ? COLOR_PALE_TEAL : COLOR_TEAL_DIVIDER);
    if (metadata && metadata[0]) {
        text_right(inspector_fonts::Barlow15, x + width - 5, y + 1, metadata,
                   secondary, background);
    }
    fitted_text(inspector_fonts::BarlowMedium18, x + 5, y + 14, width - 10,
                label, primary, background);
}

void instrument_body_line(int y, const char *value, uint16_t color) {
    fitted_text(inspector_fonts::BarlowMedium18, 8, y, SCREEN_WIDTH - 16,
                value, color, COLOR_DARK_TEAL);
}

void action_bar(const contextual_ui::Actions &actions) {
    lcd.fillRect(0, contextual_ui::ACTION_Y, SCREEN_WIDTH, contextual_ui::ACTION_HEIGHT, COLOR_ACCENT);
    for (uint8_t i = 0; i < 3; ++i) {
        const int x = i * contextual_ui::ACTION_WIDTH;
        lcd.drawRect(x, contextual_ui::ACTION_Y, contextual_ui::ACTION_WIDTH,
                     contextual_ui::ACTION_HEIGHT, COLOR_SEPARATOR);
        const char *label = contextual_ui::action_label(actions, i);
        if (!label || !label[0]) continue;
        text_center(inspector_fonts::Barlow15, contextual_ui::ACTION_LABEL_CENTER_X[i],
                    contextual_ui::ACTION_LABEL_Y, label, COLOR_PRIMARY, COLOR_ACCENT);
        const int arrow_x = contextual_ui::ACTION_ARROW_X[i];
        const int arrow_y = contextual_ui::ACTION_ARROW_Y;
        lcd.fillTriangle(arrow_x, arrow_y + 4, arrow_x - 4, arrow_y,
                         arrow_x + 4, arrow_y, COLOR_PRIMARY);
    }
}

void instrument_action_bar(const contextual_ui::Actions &actions) {
    lcd.fillRect(0, contextual_ui::ACTION_Y, SCREEN_WIDTH,
                 contextual_ui::ACTION_HEIGHT, COLOR_DARK_ORANGE);
    for (uint8_t i = 0; i < 3; ++i) {
        const int x = i * contextual_ui::ACTION_WIDTH;
        if (i) lcd.drawFastVLine(x, contextual_ui::ACTION_Y + 3,
                                contextual_ui::ACTION_HEIGHT - 6, COLOR_TEAL_DIVIDER);
        const char *label = contextual_ui::action_label(actions, i);
        if (!label || !label[0]) continue;
        text_center(inspector_fonts::Barlow15, contextual_ui::ACTION_LABEL_CENTER_X[i],
                    contextual_ui::ACTION_LABEL_Y, label, COLOR_BAR_TEXT, COLOR_DARK_ORANGE);
        const int arrow_x = contextual_ui::ACTION_ARROW_X[i];
        const int arrow_y = contextual_ui::ACTION_ARROW_Y;
        lcd.fillTriangle(arrow_x, arrow_y + 4, arrow_x - 4, arrow_y,
                         arrow_x + 4, arrow_y, COLOR_BAR_TEXT);
    }
}

void instrument_input_bar(const char *left, const char *right) {
    lcd.fillRect(0, contextual_ui::ACTION_Y, SCREEN_WIDTH,
                 contextual_ui::ACTION_HEIGHT, COLOR_DARK_ORANGE);
    if (left && left[0]) {
        fitted_text(inspector_fonts::Barlow15, 6, contextual_ui::ACTION_LABEL_Y,
                    106, left, COLOR_BAR_TEXT, COLOR_DARK_ORANGE);
    }
    if (right && right[0]) {
        text_right(inspector_fonts::Barlow15, SCREEN_WIDTH - 6,
                   contextual_ui::ACTION_LABEL_Y, right, COLOR_BAR_TEXT,
                   COLOR_DARK_ORANGE);
    }
}

}  // namespace ui_present

#endif