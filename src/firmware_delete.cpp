#include "firmware_delete.h"

#ifdef ARDUINO
#include <Arduino.h>
#include "inspector_fonts.h"
#include "sdcard.h"
#include "ui.h"
#include "ui_presentation.h"
#include "ui_typography.h"

namespace firmware_delete {
namespace {
struct Storage {
    uint32_t generation() const { return sd_mount_generation(); }
    bool matches(const char *path, uint32_t size) const {
        if (!sd_ok) return false;
        File file = SD.open(path, FILE_READ);
        if (!file) return false;
        const bool same = !file.isDirectory() && file.size() == size;
        file.close();
        return same;
    }
    bool remove(const char *path) const { return SD.remove(path); }
};

void show_failure() {
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    ui_present::instrument_header("Delete Firmware");
    ui_present::text_center(inspector_fonts::BarlowMedium18, 120, 39,
                            "Could not delete file", ui_present::COLOR_PALE_ORANGE,
                            ui_present::COLOR_DARK_TEAL);
    ui_present::text_center(inspector_fonts::Barlow15, 120, 68,
                            "Check the SD card", ui_present::COLOR_PALE_TEAL,
                            ui_present::COLOR_DARK_TEAL);
    ui_present::instrument_action_bar({"BACK", nullptr, nullptr});
    lcd.endWrite();
    ui::wait_released();
    for (;;) {
        const int key = ui::read_key();
        if (key == '4' || key == 27) break;
        delay(15);
    }
    ui::wait_released();
}
}  // namespace

bool available(const char *path, uint32_t size) {
    return filename(path) && Storage{}.matches(path, size);
}

Result confirm(const char *path, uint32_t size, uint32_t generation) {
    const char *name = filename(path);
    if (!name || generation != sd_mount_generation() || !available(path, size)) {
        show_failure();
        return FAILED;
    }
    const auto &font = inspector_fonts::Barlow15;
    const uint16_t lines = ui_type::wrapped_line_count(font, name, 224);
    // Typical names use the requested two-line question. Long filenames get
    // three visible lines and a scrollable, untruncated identity.
    const bool compact = lines > 2;
    const uint16_t visible = compact ? 3 : 2;
    const uint16_t last = lines > visible ? lines - visible : 0;
    uint16_t scroll = 0;
    ui::wait_released();
    for (;;) {
        lcd.startWrite();
        lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
        ui_present::instrument_header("Delete Firmware");
        ui_present::text_center(font, 120, 25, compact ?
            (scroll < last ? "Scroll to see full filename" : "Delete this SD file?") : "Are you sure",
            ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);
        if (!compact) ui_present::text_center(font, 120, 43, "you want to delete",
            ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);
        for (uint16_t row = 0; row < visible && scroll + row < lines; ++row) {
            char line[sdreadonly::MAX_CATALOG_NAME];
            if (ui_type::wrapped_line_at(font, name, 224, scroll + row, line, sizeof line))
                ui_present::text_center(font, 120, (compact ? 47 : 65) + row * font.line_height,
                    line, ui_present::COLOR_PALE_ORANGE, ui_present::COLOR_DARK_TEAL);
        }
        if (scroll > 0) lcd.fillTriangle(238, 45, 235, 50, 239, 50, ui_present::COLOR_PALE_ORANGE);
        if (scroll < last) lcd.fillTriangle(238, 104, 235, 99, 239, 99, ui_present::COLOR_PALE_ORANGE);
        ui_present::instrument_action_bar(confirmation_actions(scroll == last));
        lcd.endWrite();
        for (;;) {
            const int key = ui::read_key();
            if (!key) { delay(15); continue; }
            const auto input = contextual_ui::map_key(key);
            const auto effect = decision(input, scroll == last);
            if (effect == CANCEL) { ui::wait_released(); return CANCELLED; }
            if (effect == REMOVE) {
                Storage storage;
                const bool removed = remove_selected(storage, path, size, generation);
                // Do not retry or remount after a failed deletion.
                ulog("Firmware delete: %s (%s)", path, removed ? "removed" : "failed");
                ui::wait_released();
                if (!removed) show_failure();
                return removed ? DELETED : FAILED;
            }
            if (input == contextual_ui::INPUT_DOWN && scroll < last) { ++scroll; break; }
            if (input == contextual_ui::INPUT_UP && scroll > 0) { --scroll; break; }
        }
        ui::wait_released();
    }
}
}  // namespace firmware_delete
#endif
