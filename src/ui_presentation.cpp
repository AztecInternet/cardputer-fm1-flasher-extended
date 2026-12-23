#include "ui_presentation.h"

#ifdef ARDUINO

#include <stdio.h>

#include "battery_monitor.h"
#include "battery_policy.h"
#include "battery_ui.h"
#include "branding_ui.h"
#include "inspector_fonts.h"
#include "firmware_category_ui.h"
#include "ui.h"

namespace ui_present {

namespace {

static constexpr int SCREEN_WIDTH = contextual_ui::SCREEN_WIDTH;
static constexpr int SCREEN_HEIGHT = contextual_ui::SCREEN_HEIGHT;
static constexpr int HEADER_HEIGHT = contextual_ui::HEADER_HEIGHT;
static constexpr int FOOTER_Y = 116;
static constexpr int BATTERY_X = battery_ui::REGION_X;
static constexpr int BATTERY_WIDTH = SCREEN_WIDTH - BATTERY_X;
static constexpr ui_type::Rect SCREEN_CLIP = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};
static bool header_visible;
static uint16_t header_background;
static_assert(battery_ui::COLOR_OUTLINE == COLOR_PALE_TEAL,
              "Battery outline must use the shared pale teal");

static void lcd_pixel(void *, int16_t x, int16_t y, uint16_t color) { lcd.writePixel(x, y, color); }

static const ui_type::Surface SURFACE = {SCREEN_WIDTH, SCREEN_HEIGHT, nullptr, lcd_pixel};

static void draw_icon(ListIcon icon, int x, int y, uint16_t color, uint16_t background) {
    const uint8_t *mask = firmware_category_ui::icon_mask(icon);
    if (mask) {
        for (uint8_t row = 0; row < firmware_category_ui::ICON_CELL; ++row) {
            for (uint8_t col = 0; col < firmware_category_ui::ICON_CELL; ++col) {
                const uint8_t coverage = firmware_category_ui::icon_coverage(mask, row, col);
                if (coverage) lcd.writePixel(x + col, y + row,
                    ui_type::blend_rgb565(color, background, coverage));
            }
        }
        return;
    }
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
        case ICON_FAVOURITE: {
            // Solid five-point star in the same 14-pixel cell as the chip.
            static constexpr uint8_t START[] = {6, 6, 5, 5, 0, 1, 2, 3, 3, 2, 2, 2, 2};
            static constexpr uint8_t WIDTH[] = {2, 2, 4, 4, 14, 12, 10, 8, 8, 10, 4, 3, 1};
            for (uint8_t row = 0; row < 13; ++row) {
                if (row < 10) lcd.drawFastHLine(x + START[row], y + row, WIDTH[row], color);
                else {
                    lcd.drawFastHLine(x + START[row], y + row, WIDTH[row], color);
                    lcd.drawFastHLine(x + 14 - START[row] - WIDTH[row], y + row, WIDTH[row], color);
                }
            }
            break;
        }
        default:
            break;
    }
}

static void draw_battery(uint16_t background) {
    const battery_policy::Reading &reading = battery_monitor::current();
    lcd.fillRect(BATTERY_X, 0, BATTERY_WIDTH, HEADER_HEIGHT, background);
    const battery_ui::Visual state = battery_ui::visual(reading);
    lcd.fillRect(battery_ui::BODY.x, battery_ui::BODY.y,
                 battery_ui::BODY.width, battery_ui::BODY.height,
                 battery_ui::COLOR_OUTLINE);
    lcd.fillRect(battery_ui::INTERIOR.x, battery_ui::INTERIOR.y,
                 battery_ui::INTERIOR.width, battery_ui::INTERIOR.height,
                 COLOR_DARK_TEAL);
    lcd.fillRect(battery_ui::TERMINAL.x, battery_ui::TERMINAL.y,
                 battery_ui::TERMINAL.width, battery_ui::TERMINAL.height,
                 battery_ui::COLOR_OUTLINE);
    if (state.known && state.fill_width) {
        lcd.fillRect(battery_ui::INTERIOR.x, battery_ui::INTERIOR.y,
                     state.fill_width, battery_ui::INTERIOR.height,
                     state.fill_color);
    }
    if (state.charging) {
        const int x = battery_ui::CHARGING_MARKER.x;
        const int y = battery_ui::CHARGING_MARKER.y;
        lcd.drawLine(x + 6, y, x + 2, y + 7, COLOR_PALE_ORANGE);
        lcd.drawLine(x + 2, y + 7, x + 7, y + 7, COLOR_PALE_ORANGE);
        lcd.drawLine(x + 7, y + 7, x + 3, y + 15, COLOR_PALE_ORANGE);
    }
    char value[8];
    battery_ui::format_percentage(reading, value, sizeof value);
    text_right(inspector_fonts::Barlow15, battery_ui::PERCENT_RIGHT, 3, value,
               battery_ui::COLOR_OUTLINE, background);
}

static void draw_brand_emblem(uint16_t foreground, uint16_t background) {
    const int x = branding_ui::EMBLEM_CENTER_X;
    const int y = branding_ui::EMBLEM_CENTER_Y;
    const int r = branding_ui::EMBLEM_RADIUS;
    const int w = branding_ui::EMBLEM_HALF_WIDTH;
    lcd.fillTriangle(x, y - r, x - w, y + 5, x + w, y + 5, foreground);
    lcd.fillTriangle(x, y + r, x - w, y - 5, x + w, y - 5, foreground);
    lcd.fillCircle(x, y, branding_ui::EMBLEM_CUTOUT_RADIUS, background);
}

static void draw_header(const char *title, const char *status, uint16_t background,
                        uint16_t foreground, uint16_t status_color,
                        bool browser = false, bool compact = false) {
    if (!status) status = "";
    battery_monitor::refresh(millis());
    const int status_width = ui_type::text_width(inspector_fonts::Barlow15, status, 0);
    const int status_right = BATTERY_X - 4;
    lcd.fillRect(0, 0, SCREEN_WIDTH, HEADER_HEIGHT, background);
    fitted_text(compact ? inspector_fonts::Barlow15 : inspector_fonts::Barlow18,
                6, compact ? 3 : 1,
                browser ? browser_title_width(status_width)
                        : SCREEN_WIDTH - BATTERY_WIDTH - status_width - 20,
                title, foreground, background);
    text_right(inspector_fonts::Barlow15, status_right, 3, status, status_color, background);
    draw_battery(background);
    header_visible = true;
    header_background = background;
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
    draw_header(title, status, COLOR_ACCENT, COLOR_PRIMARY, status_color);
}

void instrument_header(const char *title, const char *status, uint16_t status_color) {
    draw_header(title, status, COLOR_DARK_ORANGE, COLOR_BAR_TEXT, status_color);
}

void instrument_browser_header(const char *title, const char *status, bool compact) {
    draw_header(title, status, COLOR_DARK_ORANGE, COLOR_BAR_TEXT, COLOR_BAR_TEXT, true, compact);
}

void branded_instrument_header() {
    battery_monitor::refresh(millis());
    lcd.fillRect(0, 0, SCREEN_WIDTH, HEADER_HEIGHT, COLOR_DARK_ORANGE);
    draw_brand_emblem(COLOR_BAR_TEXT, COLOR_DARK_ORANGE);
    const int title_width = ui_type::text_width(inspector_fonts::Barlow18,
                                                branding_ui::TITLE, 0);
    fitted_text(inspector_fonts::Barlow18, branding_ui::TITLE_X,
                branding_ui::TITLE_Y, branding_ui::TITLE_WIDTH,
                branding_ui::TITLE, COLOR_BAR_TEXT, COLOR_DARK_ORANGE);
    const int build_x = branding_ui::TITLE_X + title_width + branding_ui::BUILD_GAP;
    fitted_text(inspector_fonts::Barlow15, build_x, branding_ui::BUILD_Y,
                branding_ui::BUILD_RIGHT - build_x,
                branding_ui::RELEASE_LABEL, COLOR_PALE_TEAL, COLOR_DARK_ORANGE);
    draw_battery(COLOR_DARK_ORANGE);
    header_visible = true;
    header_background = COLOR_DARK_ORANGE;
}

void service_header_battery(uint32_t now_ms) {
    if (!header_visible || !battery_monitor::refresh(now_ms)) return;
    lcd.startWrite();
    draw_battery(header_background);
    lcd.endWrite();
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
    draw_icon(icon, icon_x, icon_y, foreground, background);
    const int secondary_width = secondary && secondary[0]
                                    ? ui_type::text_width(inspector_fonts::Barlow15, secondary, 0) : 0;
    const int label_width = width - (label_x - x) - secondary_width - (secondary_width ? 12 : 5);
    fitted_text(inspector_fonts::BarlowMedium18, label_x, y, label_width, label, foreground, background);
    if (secondary_width) {
        text_right(inspector_fonts::Barlow15, x + width - 5, y + 2, secondary, foreground, background);
    }
}

void instrument_tile(int x, int y, int width, int height, const char *label,
                     const char *metadata, bool selected, ListIcon icon) {
    const uint16_t background = selected ? COLOR_INSTRUMENT_SELECTED : COLOR_DARK_TEAL;
    const uint16_t primary = selected ? COLOR_SELECTED_TEXT : COLOR_PALE_ORANGE;
    const uint16_t secondary = selected ? COLOR_SELECTED_TEXT : COLOR_PALE_TEAL;
    lcd.fillRect(x, y, width, height, background);
    lcd.drawRect(x, y, width, height, selected ? COLOR_PALE_TEAL : COLOR_TEAL_DIVIDER);
    if (metadata && metadata[0]) {
        text_right(inspector_fonts::Barlow15, x + width - 5, y + 1, metadata,
                   secondary, background);
    }
    if (icon != ICON_NONE) draw_icon(icon, x + 5, y + 1, primary, background);
    fitted_text(inspector_fonts::BarlowMedium18, x + 5, y + (icon == ICON_NONE ? 14 : 15),
                width - 10, label, primary, background);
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