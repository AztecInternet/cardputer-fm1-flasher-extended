#pragma once

#include <Arduino.h>

#include "hub_ui.h"
#include "inspector_fonts.h"
#include "ui.h"
#include "ui_presentation.h"

// Shared existing Cylon catalogue loading screen. Call only from local
// browsing work. No key polling or artificial delay.
namespace catalogue_wait_ui {
struct Screen {
    uint32_t started_ms = 0;
    uint32_t last_frame_ms = 0;

    void begin(const char *title = "Firmware Hub",
               const char *message = hub_ui::LOADING_MESSAGE) {
        started_ms = last_frame_ms = millis();
        ui::hide_console();
        lcd.startWrite();
        lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
        ui_present::instrument_header(title);
        ui_present::text_center(inspector_fonts::BarlowMedium18, 120, hub_ui::LOADING_MESSAGE_Y,
                                message, ui_present::COLOR_PALE_ORANGE, ui_present::COLOR_DARK_TEAL);
        draw_bar(0);
        ui_present::instrument_action_bar({});
        ui_present::text_center(inspector_fonts::Barlow15, 120, 111, "PLEASE WAIT",
                                ui_present::COLOR_BAR_TEXT, ui_present::COLOR_DARK_ORANGE);
        lcd.endWrite();
    }

    void service() {
        const uint32_t now = millis();
        if (!hub_ui::loading_frame_due(now, last_frame_ms)) return;
        last_frame_ms = now;
        lcd.startWrite();
        draw_bar(hub_ui::loading_scanner_phase(now - started_ms));
        lcd.endWrite();
        ui_present::service_header_battery(now);
    }

    static void service_callback(void *context) {
        if (context) static_cast<Screen *>(context)->service();
    }

private:
    static void draw_bar(uint8_t phase) {
        lcd.fillRect(hub_ui::PROGRESS_X, hub_ui::PROGRESS_Y, hub_ui::PROGRESS_WIDTH,
                     hub_ui::PROGRESS_HEIGHT, ui_present::COLOR_TEAL_DIVIDER);
        lcd.fillRect(hub_ui::indeterminate_progress_x(phase), hub_ui::PROGRESS_Y,
                     hub_ui::PROGRESS_SCANNER_WIDTH, hub_ui::PROGRESS_HEIGHT,
                     ui_present::COLOR_INSTRUMENT_SELECTED);
    }
};
}  // namespace catalogue_wait_ui
