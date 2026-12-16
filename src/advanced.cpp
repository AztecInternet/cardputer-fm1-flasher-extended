// The advanced mode: the log on screen, every step under the user's control,
// the self-tests and the hand-off to a PC.
#include "advanced.h"

#include "advanced_ui.h"
#include "backup_recovery_ui.h"
#include "battery_monitor.h"
#include "battery_protection.h"
#include "connected_device_ui.h"
#include "connected_session.h"
#include "engine.h"
#include "usbkey_diagnostic.h"
#include "development_build.h"
#include "flasher.h"
#include "help_ui.h"
#include "inspector_fonts.h"
#include "inspector_ui.h"
#include "installation_log_viewer.h"
#include "installation_log_ui.h"
#include "modes.h"
#include "operation_log_support.h"
#include "sdcard.h"
#include "uboot_host.h"
#include "ui.h"
#include "ui_presentation.h"
#include "writer.h"

using engine::unit;

namespace advanced {

static constexpr uint32_t KEY_TIMEOUT_MS = 60000;
static backup_recovery_ui::Operation progress_operation =
    backup_recovery_ui::OPERATION_FLASH_BACKUP;
static installation_log::Recorder operation_log;

static void draw_adv_menu(const advanced_ui::State &state) {
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    char position[8];
    const uint8_t count = advanced_ui::item_count(state.menu);
    snprintf(position, sizeof position, "%u/%u", static_cast<unsigned>(state.selection) + 1,
             static_cast<unsigned>(count));
    ui_present::instrument_header(advanced_ui::title(state.menu), position);
    for (uint8_t row = 0; row < advanced_ui::VISIBLE_ROWS; row++) {
        const uint8_t item = state.first_visible + row;
        if (item >= count) break;
        const int y = advanced_ui::LIST_Y + row * (advanced_ui::ROW_HEIGHT + advanced_ui::ROW_GAP);
        const bool selected = item == state.selection;
        ui_present::list_row(5, y, 230, advanced_ui::ROW_HEIGHT,
                             advanced_ui::label(state.menu, item), selected);
        if (!selected) lcd.drawFastHLine(10, y + advanced_ui::ROW_HEIGHT - 1, 220,
                                        ui_present::COLOR_TEAL_DIVIDER);
    }
    if (advanced_ui::has_above(state)) {
        lcd.fillTriangle(237, 28, 233, 33, 239, 33, ui_present::COLOR_PALE_ORANGE);
    }
    if (advanced_ui::has_below(state)) {
        lcd.fillTriangle(237, 104, 233, 99, 239, 99, ui_present::COLOR_PALE_ORANGE);
    }
    ui_present::instrument_action_bar({"BACK", "HELP", "OPEN"});
    lcd.endWrite();
}

// 8.2.1-r2: keep display drawing outside the time-sensitive key loop.
// Retain the existing yield cadence and keyboard/G0 cancellation so the
// only experimental change is removal of the live status redraw.
static bool key_poll(const usbkey::KeyStats *) {
    static uint32_t last_yield;
    uint32_t now = millis();
    if (now - last_yield > 500) {
        last_yield = now;
        vTaskDelay(1);
    }
    return ui::any_key_cancel();
}

static void calibrating(bool) { ui::console("Calibrating", TFT_YELLOW); }
static bool g0_cancel() { return ui::g0_pressed(); }

// Key and calibration. True when the ROM answered and calibrated.
static bool enter_download_mode() {
    ui::clear_log();
    ui::console("Sending key", TFT_YELLOW);
    ulog("Switch the unit ON now.");
    ulog("Any key or G0 cancels.");
    usbkey::KeyStats ks;
    engine::EnterResult r = engine::enter_download_mode({key_poll, calibrating, g0_cancel}, KEY_TIMEOUT_MS, &ks);
    switch (r) {
        case engine::ENTER_OK:
            return true;
        case engine::ENTER_ALREADY_ON:
            ui::console("D+ is high", TFT_ORANGE);
            ulog("Switch the unit off and try again.");
            return false;
        case engine::ENTER_TIMEOUT:
            ui::console("No answer", TFT_RED);
            ulog(ks.alive ? "A unit was seen: was it OFF at the start?" : "Check the cable and the unit's battery.");
            return false;
        case engine::ENTER_CANCELLED:
            ui::console("Cancelled", TFT_ORANGE);
            ui::wait_released();
            return false;
        default:
            ui::console("Failed", TFT_RED);
            return false;
    }
}

static void run_handoff() {
    if (!enter_download_mode()) return;
    ui::console("MOVE CABLE TO PC", TFT_GREEN);
    ulog("Move the cable from the Cardputer to the");
    ulog("PC now, keeping the unit on.");
    ulog("Expect 4C4A:8057 WL82 UBOOT1.00");
    ui::status("");
}

// Waits for one of the keys in `keys` (27 = ESC), keeping the session busy.
static void backup_progress(engine::BackupStage stage, uint32_t done, uint32_t total) {
    backup_recovery_ui::draw_progress(backup_recovery_ui::progress_presentation(
        progress_operation,
        stage == engine::BACKUP_VERIFYING_SD
            ? backup_recovery_ui::STAGE_VERIFYING_BACKUP
            : backup_recovery_ui::STAGE_READING_AND_SAVING_BACKUP,
        done, total));
}
static void compare_progress(uint32_t done, uint32_t total) {
    backup_recovery_ui::draw_progress(backup_recovery_ui::progress_presentation(
        progress_operation, backup_recovery_ui::STAGE_PREPARING_RECOVERY, done, total));
}
static void write_progress(uint32_t done, uint32_t total) {
    backup_recovery_ui::draw_progress(backup_recovery_ui::progress_presentation(
        progress_operation, backup_recovery_ui::STAGE_ERASING_WRITING_VERIFYING,
        done, total), battery_monitor::active_write_warning(millis()));
}

static bool backup(const jl::Info &info, backup_recovery_ui::Operation operation,
                   const char *reason, engine::BackupResult *result,
                   bool *smk37_marks = nullptr) {
    progress_operation = operation;
    backup_recovery_ui::draw_progress(backup_recovery_ui::progress_presentation(
        operation, backup_recovery_ui::STAGE_READING_AND_SAVING_BACKUP, 0, 1));
    engine::BackupRequest request;
    request.reason = reason;
    return engine::backup(info, request, result, smk37_marks, backup_progress);
}

static bool service_connected_keepalive(uint32_t *last_ping) {
    const uint32_t now = millis();
    if (now - *last_ping <= 1000) return true;
    *last_ping = now;
    return engine::keepalive();
}

static int connected_label_width(uint8_t item, bool fm1_allowed) {
    const connected_device_ui::Operation operation =
        static_cast<connected_device_ui::Operation>(item);
    const char *secondary = connected_device_ui::available(operation, fm1_allowed)
                                ? connected_device_ui::classification(item) : "BLOCKED";
    return connected_device_ui::ROW_WIDTH - connected_device_ui::LABEL_INSET -
           ui_type::text_width(inspector_fonts::Barlow15, secondary) -
           connected_device_ui::SECONDARY_GAP;
}

static void draw_connected_menu(const connected_device_ui::State &state, bool fm1_allowed,
                                int selected_label_offset = 0) {
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    char position[8];
    snprintf(position, sizeof position, "%u/%u", static_cast<unsigned>(state.selection) + 1,
             static_cast<unsigned>(connected_device_ui::ITEM_COUNT));
    ui_present::instrument_header(fm1_allowed ? "FM-1 Connected" : "Connected Device", position);
    for (uint8_t row = 0; row < connected_device_ui::VISIBLE_ROWS; ++row) {
        const uint8_t item = state.first_visible + row;
        if (item >= connected_device_ui::ITEM_COUNT) break;
        const int y = connected_device_ui::LIST_Y +
                      row * (connected_device_ui::ROW_HEIGHT + connected_device_ui::ROW_GAP);
        const connected_device_ui::Operation operation =
            static_cast<connected_device_ui::Operation>(item);
        const char *classification = connected_device_ui::available(operation, fm1_allowed)
                                         ? connected_device_ui::classification(item) : "BLOCKED";
        const bool selected = item == state.selection;
        ui_present::list_row(connected_device_ui::ROW_X, y,
                             connected_device_ui::ROW_WIDTH,
                             connected_device_ui::ROW_HEIGHT,
                             connected_device_ui::label(item), selected,
                             ui_present::ICON_NONE, classification);
        const int label_width = connected_label_width(item, fm1_allowed);
        if (selected && ui_type::text_width(inspector_fonts::BarlowMedium18,
                                            connected_device_ui::label(item)) > label_width) {
            const int label_x = connected_device_ui::ROW_X + connected_device_ui::LABEL_INSET;
            const ui_type::Rect clip = {
                static_cast<int16_t>(label_x), static_cast<int16_t>(y),
                static_cast<int16_t>(label_width),
                inspector_fonts::BarlowMedium18.line_height,
            };
            lcd.fillRect(label_x, y, label_width, connected_device_ui::ROW_HEIGHT,
                         ui_present::COLOR_INSTRUMENT_SELECTED);
            ui_present::text(inspector_fonts::BarlowMedium18,
                             label_x - selected_label_offset, y,
                             connected_device_ui::label(item),
                             ui_present::COLOR_SELECTED_TEXT,
                             ui_present::COLOR_INSTRUMENT_SELECTED, 0, &clip);
        }
        if (!selected) lcd.drawFastHLine(10, y + connected_device_ui::ROW_HEIGHT - 1, 220,
                                         ui_present::COLOR_TEAL_DIVIDER);
    }
    if (connected_device_ui::has_above(state)) {
        lcd.fillTriangle(237, 28, 233, 33, 239, 33, ui_present::COLOR_PALE_ORANGE);
    }
    if (connected_device_ui::has_below(state)) {
        lcd.fillTriangle(237, 104, 233, 99, 239, 99, ui_present::COLOR_PALE_ORANGE);
    }
    ui_present::instrument_action_bar({"BACK", "DETAILS", "OPEN"});
    lcd.endWrite();
}

static void draw_connected_scrollbar(const connected_device_ui::TextViewport &viewport,
                                     uint16_t line_count, uint8_t visible_lines,
                                     int line_height) {
    if (line_count <= visible_lines) return;
    static constexpr int TRACK_X = 232;
    static constexpr int TRACK_Y = connected_device_ui::BODY_Y;
    static constexpr int TRACK_WIDTH = 3;
    const int track_height = visible_lines * line_height;
    const uint16_t maximum = connected_device_ui::maximum_scroll(line_count, visible_lines);
    int thumb_height = track_height * visible_lines / line_count;
    if (thumb_height < 8) thumb_height = 8;
    const int travel = track_height - thumb_height;
    const int thumb_y = TRACK_Y + (maximum ? travel * viewport.scroll / maximum : 0);
    lcd.fillRect(TRACK_X, TRACK_Y, TRACK_WIDTH, track_height, ui_present::COLOR_TEAL_DIVIDER);
    lcd.fillRect(TRACK_X, thumb_y, TRACK_WIDTH, thumb_height, ui_present::COLOR_PALE_ORANGE);
}

static void draw_connected_message(const char *title, const char *status,
                                   const connected_device_ui::TextBody &body,
                                   const connected_device_ui::TextViewport &viewport,
                                   const contextual_ui::Actions &actions,
                                   uint16_t body_color = ui_present::COLOR_PALE_TEAL,
                                   const ui_type::Font &font = inspector_fonts::BarlowMedium18,
                                   uint8_t visible_lines = connected_device_ui::MESSAGE_VISIBLE_LINES,
                                   int line_height = connected_device_ui::MESSAGE_LINE_HEIGHT) {
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    ui_present::instrument_header(title, status);
    const uint16_t line_count = connected_device_ui::wrapped_line_count(
        font, body);
    for (uint8_t row = 0; row < visible_lines; ++row) {
        char line[connected_device_ui::BODY_LINE_CHARS];
        if (!connected_device_ui::wrapped_line_at(
                font, body, connected_device_ui::BODY_WIDTH,
                static_cast<uint16_t>(viewport.scroll + row), line, sizeof line)) break;
        ui_present::text(font, connected_device_ui::BODY_X,
                         connected_device_ui::BODY_Y + row * line_height,
                         line, body_color, ui_present::COLOR_DARK_TEAL);
    }
    draw_connected_scrollbar(viewport, line_count, visible_lines, line_height);
    ui_present::instrument_action_bar(actions);
    lcd.endWrite();
}

static bool wait_connected_message(const char *title, const char *status,
                                   const char *line1, const char *line2, const char *line3,
                                   bool console_details, bool keepalive = true) {
    const connected_device_ui::TextBody body = connected_device_ui::text_body(line1, line2, line3);
    const uint16_t line_count = connected_device_ui::wrapped_line_count(
        inspector_fonts::BarlowMedium18, body);
    connected_device_ui::TextViewport viewport;
    draw_connected_message(title, status, body, viewport,
                           {"BACK", console_details ? "DETAILS" : nullptr, "DONE"});
    ui::wait_released();
    uint32_t last_ping = millis();
    for (;;) {
        const contextual_ui::Input input = contextual_ui::map_key(ui::read_navigation_key());
        if (input == contextual_ui::INPUT_UP || input == contextual_ui::INPUT_DOWN) {
            if (connected_device_ui::scroll(&viewport,
                    input == contextual_ui::INPUT_UP ? -1 : 1, line_count,
                    connected_device_ui::MESSAGE_VISIBLE_LINES)) {
                draw_connected_message(title, status, body, viewport,
                                       {"BACK", console_details ? "DETAILS" : nullptr, "DONE"});
            }
            delay(15);
            if (keepalive && !service_connected_keepalive(&last_ping)) return false;
            continue;
        }
        if (input == contextual_ui::INPUT_ACTION_LEFT || input == contextual_ui::INPUT_BACK ||
            input == contextual_ui::INPUT_ACTION_RIGHT || input == contextual_ui::INPUT_SELECT) {
            ui::wait_released();
            return true;
        }
        if (console_details && input == contextual_ui::INPUT_ACTION_CENTER) {
            ui::show_console();
            ui::wait_released();
            while (!ui::read_key()) {
                delay(15);
                if (keepalive && !service_connected_keepalive(&last_ping)) return false;
            }
            draw_connected_message(title, status, body, viewport,
                                   {"BACK", "DETAILS", "DONE"});
            ui::wait_released();
        }
        delay(15);
        if (keepalive && !service_connected_keepalive(&last_ping)) return false;
    }
}

static bool wait_backup_recovery_result(
        const backup_recovery_ui::ResultPresentation &result,
        const char *detail1 = nullptr, const char *detail2 = nullptr,
        bool keepalive = true) {
    char diagnostics[connected_device_ui::DETAIL_FIELD_CHARS] = {};
    ui::copy_log_text(diagnostics, sizeof diagnostics);
    const backup_recovery_ui::DetailsText details = backup_recovery_ui::details_text(
        result, detail1, detail2, diagnostics);
    backup_recovery_ui::draw_result(result, detail1, detail2);
    ui::wait_released();
    uint32_t last_ping = millis();
    for (;;) {
        const backup_recovery_ui::ResultEffect effect =
            backup_recovery_ui::result_effect(ui::read_key(), result);
        if (effect == backup_recovery_ui::RESULT_EFFECT_ACKNOWLEDGE) {
            ui::wait_released();
            return true;
        }
        if (effect == backup_recovery_ui::RESULT_EFFECT_DETAILS) {
            backup_recovery_ui::DetailsViewport viewport;
            backup_recovery_ui::draw_details(result.header, details, viewport);
            ui::wait_released();
            for (;;) {
                const int key = ui::read_navigation_key();
                const contextual_ui::Input input = contextual_ui::map_key(key);
                if (backup_recovery_ui::details_back_requested(key)) break;
                if ((input == contextual_ui::INPUT_UP || input == contextual_ui::INPUT_DOWN) &&
                    backup_recovery_ui::scroll_details(
                        &viewport, input == contextual_ui::INPUT_UP ? -1 : 1,
                        backup_recovery_ui::details_line_count(
                            inspector_fonts::Barlow15, details))) {
                    backup_recovery_ui::draw_details(result.header, details, viewport);
                }
                delay(15);
                if (keepalive && !service_connected_keepalive(&last_ping)) return false;
            }
            backup_recovery_ui::draw_result(result, detail1, detail2);
            ui::wait_released();
        }
        delay(15);
        if (keepalive && !service_connected_keepalive(&last_ping)) return false;
    }
}

static bool show_wrapped_details(const char *title, const char *status,
                                 const connected_device_ui::TextBody &body) {
    const uint16_t line_count = connected_device_ui::wrapped_line_count(
        inspector_fonts::Barlow15, body);
    connected_device_ui::TextViewport viewport;
    ui::wait_released();
    uint32_t last_ping = millis();
    for (;;) {
        draw_connected_message(title, status, body, viewport,
                               {"BACK", nullptr, nullptr}, ui_present::COLOR_PALE_TEAL,
                               inspector_fonts::Barlow15,
                               connected_device_ui::BODY_VISIBLE_LINES,
                               connected_device_ui::BODY_LINE_HEIGHT);
        for (;;) {
            const contextual_ui::Input input = contextual_ui::map_key(ui::read_navigation_key());
            if (input == contextual_ui::INPUT_ACTION_LEFT || input == contextual_ui::INPUT_BACK) return true;
            if (input == contextual_ui::INPUT_UP &&
                connected_device_ui::scroll(&viewport, -1, line_count)) break;
            if (input == contextual_ui::INPUT_DOWN &&
                connected_device_ui::scroll(&viewport, 1, line_count)) break;
            delay(15);
            if (!service_connected_keepalive(&last_ping)) return false;
        }
    }
}

static bool show_operation_help(connected_device_ui::Operation operation) {
    const help_ui::HelpTopic &topic = connected_device_ui::help_topic(
        operation < connected_device_ui::ITEM_COUNT ? static_cast<uint8_t>(operation) : 0);
    const connected_device_ui::TextBody body = connected_device_ui::text_body(topic.body);
    return show_wrapped_details(topic.title, "DETAILS", body);
}

static bool show_detail_snapshot(const connected_device_ui::DetailSnapshot &snapshot) {
    return show_wrapped_details(snapshot.title, snapshot.status,
                                connected_device_ui::detail_body(snapshot));
}

static bool confirm_connected_destructive(const char *title, const char *line1,
                                          const char *line2, const char *line3,
                                          connected_device_ui::Operation operation,
                                          bool ready = true) {
    connected_device_ui::ConfirmationState state;
    const connected_device_ui::TextBody body = connected_device_ui::text_body(line1, line2, line3);
    const uint16_t line_count = connected_device_ui::wrapped_line_count(
        inspector_fonts::BarlowMedium18, body);
    connected_device_ui::TextViewport viewport;
    uint32_t last_ping = millis();
    for (;;) {
        const bool warning_read = connected_device_ui::at_end(
            viewport, line_count, connected_device_ui::MESSAGE_VISIBLE_LINES);
        const bool can_arm = ready && warning_read;
        draw_connected_message(title, ready ? (state.armed ? "ARMED" : "WARNING") : "BLOCKED",
                               body, viewport,
                               {"BACK", "DETAILS", can_arm ? (state.armed ? "CONFIRM" : "ARM") : nullptr},
                               ready ? ui_present::COLOR_WARNING : ui_present::COLOR_ERROR);
        ui::wait_released();
        connected_device_ui::confirmation_released(&state);
        for (;;) {
            const contextual_ui::Input input = contextual_ui::map_key(ui::read_key());
            if (input == contextual_ui::INPUT_UP || input == contextual_ui::INPUT_DOWN) {
                if (connected_device_ui::scroll(&viewport,
                        input == contextual_ui::INPUT_UP ? -1 : 1, line_count,
                        connected_device_ui::MESSAGE_VISIBLE_LINES)) break;
                delay(15);
                if (!service_connected_keepalive(&last_ping)) return false;
                continue;
            }
            const connected_device_ui::ConfirmationEffect effect =
                connected_device_ui::confirmation_transition(&state, input, can_arm);
            if (effect == connected_device_ui::CONFIRM_BACK) return false;
            if (effect == connected_device_ui::CONFIRM_DETAILS) {
                if (!show_operation_help(operation)) return false;
                break;
            }
            if (effect == connected_device_ui::CONFIRM_REDRAW) break;
            if (effect == connected_device_ui::CONFIRM_EXECUTE) {
                ui::wait_released();
                return true;
            }
            delay(15);
            if (!service_connected_keepalive(&last_ping)) return false;
        }
    }
}

static bool prepare_device_information(const jl::Info &info,
                                       connected_device_ui::DetailSnapshot *snapshot) {
    char model[128];
    char flash[96];
    char loader[96];
    char identity[128];
    snprintf(model, sizeof model, "Model: %s. Evidence: %s", unit.name, unit.why);
    snprintf(flash, sizeof flash, "Flash %06lX %s", (unsigned long)info.flash_id,
             engine::flash_chip_name(info.flash_id));
    snprintf(loader, sizeof loader, "Key %04X  Loader %s", info.chip_key, info.loader);
    if (info.has_unique_id) {
        snprintf(identity, sizeof identity,
                 "Device ID %02X%02X%02X%02X%02X%02X%02X%02X",
                 info.unique_id[0], info.unique_id[1], info.unique_id[2], info.unique_id[3],
                 info.unique_id[4], info.unique_id[5], info.unique_id[6], info.unique_id[7]);
    } else {
        snprintf(identity, sizeof identity, "USB identity %s %s", info.vendor, info.product);
    }
    return connected_device_ui::set_detail(
        snapshot, connected_device_ui::OPERATION_INFORMATION,
        "Device Information",
        engine::fm1_operation_allowed(unit.model) ? "VERIFIED" : "READ ONLY",
        model, flash, loader, identity);
}

static bool acknowledge_rescue_backup(const char *path) {
    const auto result = backup_recovery_ui::result_presentation(
        backup_recovery_ui::OPERATION_RESCUE_BACKUP,
        backup_recovery_ui::OUTCOME_SUCCESS, true, true, false, true, true);
    return wait_backup_recovery_result(result, path, "CRC32 matched the connected flash.");
}

enum RescueResult : uint8_t {
    RESCUE_CANCELLED = 0,
    RESCUE_BLOCKED,
    RESCUE_UNCHANGED,
    RESCUE_BACKUP_FAILED,
    RESCUE_VERIFY_FAILED,
    RESCUE_FAILED,
    RESCUE_COMPLETE,
};

static RescueResult rescue(const jl::Info &info, char bak[backup_metadata::PATH_SIZE]) {
    char err[128];
    bak[0] = 0;
    ui::clear_log();
    ui::console("Install rescue", TFT_ORANGE);
    if (!engine::fm1_operation_allowed(unit.model)) {
        ulog("Unsupported unit (key %04X, flash %06lX):", info.chip_key, (unsigned long)info.flash_id);
        ulog(unit.model == engine::MODEL_SMK37 ? "SMK-37 is detected but not supported."
                                              : "Only a verified FM-1 can be rescued.");
        return RESCUE_BLOCKED;
    }
    const writer::Image &img = writer::image();
    if (!writer::image_ok(img, err, sizeof err)) {
        ulog("%s", err);
        return RESCUE_BLOCKED;
    }
    ulog("%s: m-bootloader 2.3 only. Everything", img.name);
    ulog("else up to 0xFEFFF is ERASED (the old");
    ulog("firmware, presets, settings); it then");
    ulog("waits in MIDI mode for a firmware.");
    ulog("Kept: 0xFF000-. A backup comes first.");
    if (!confirm_connected_destructive("Rescue",
                                       "Erases firmware, presets and settings.",
                                       "A verified backup is attempted first.",
                                       "Protected top flash remains preserved.",
                                       connected_device_ui::OPERATION_RESCUE)) {
        ulog("Cancelled: nothing written.");
        return RESCUE_CANCELLED;
    }
    // A backup first, if there is a card. Without one the unit is usually
    // past saving anyway: the rescue may go on, once that is understood.
    bool have_backup = sd_ready();
    if (have_backup) {
        bool smk_marks = false;
        engine::BackupResult backup_result;
        if (!backup(info, backup_recovery_ui::OPERATION_RESCUE_BACKUP,
                    "Before Advanced Bootloader Rescue", &backup_result, &smk_marks)) {
            ulog("No valid backup: nothing written.");
            ulog("(Without a card the rescue can go on");
            ulog("with no backup.)");
            return RESCUE_BACKUP_FAILED;
        }
        snprintf(bak, backup_metadata::PATH_SIZE, "%s", backup_result.binary_path);
        operation_log.line(millis(), "Backup information file",
                           backup_result.metadata_written ? backup_result.metadata_path : "could not be saved");
        if (!engine::backup_identity_safe(unit.model, smk_marks)) {
            ulog("SMK-37 calibration data found: this is");
            ulog("not an FM-1. Nothing written.");
            return RESCUE_BLOCKED;
        }
        if (!acknowledge_rescue_backup(bak)) return RESCUE_FAILED;
    } else {
        ui::clear_log();
        ui::console("No SD card", TFT_RED);
        ulog("No backup is possible. What the unit");
        ulog("holds now (firmware, settings, presets)");
        ulog("is lost for good if you go on.");
        ulog("Insert a card (FAT32) to keep a backup.");
        if (!confirm_connected_destructive("No Backup Available",
                                           "No SD backup can be created.",
                                           "Current firmware and settings may be lost.",
                                           "Insert FAT32 SD to preserve a backup.",
                                           connected_device_ui::OPERATION_RESCUE)) {
            ulog("Cancelled: nothing written.");
            return RESCUE_CANCELLED;
        }
        have_backup = sd_ready();  // a card went in meanwhile: back up after all
        if (have_backup) {
            bool smk_marks = false;
            engine::BackupResult backup_result;
            if (!backup(info, backup_recovery_ui::OPERATION_RESCUE_BACKUP,
                        "Before Advanced Bootloader Rescue", &backup_result, &smk_marks)) {
                ulog("No valid backup: nothing written.");
                return RESCUE_BACKUP_FAILED;
            }
            snprintf(bak, backup_metadata::PATH_SIZE, "%s", backup_result.binary_path);
            operation_log.line(millis(), "Backup information file",
                               backup_result.metadata_written ? backup_result.metadata_path : "could not be saved");
            if (!engine::backup_identity_safe(unit.model, smk_marks)) {
                ulog("SMK-37 calibration data found: this is");
                ulog("not an FM-1. Nothing written.");
                return RESCUE_BLOCKED;
            }
            if (!acknowledge_rescue_backup(bak)) return RESCUE_FAILED;
        }
    }
    operation_log.flush();
    progress_operation = backup_recovery_ui::OPERATION_ADVANCED_RESCUE;
    backup_recovery_ui::draw_progress(backup_recovery_ui::progress_presentation(
        progress_operation, backup_recovery_ui::STAGE_PREPARING_RECOVERY, 0, writer::SECTORS));
    writer::Plan plan;
    if (!writer::plan(img, &plan, compare_progress, err, sizeof err)) {
        ulog("Reading the unit failed: %s", err);
        return RESCUE_FAILED;
    }
    ui::clear_log();
    ui::console("Ready to write", TFT_ORANGE);
    if (have_backup) ulog("%s rescue. Backup: %s", img.name, bak + 5);
    else ulog("%s rescue. NO BACKUP.", img.name);
    if (!plan.to_write && !plan.to_erase) {
        ulog("The unit already holds the image.");
        return RESCUE_UNCHANGED;
    }
    ulog("%lu sectors to write, %lu to erase,", (unsigned long)plan.to_write, (unsigned long)plan.to_erase);
    ulog("in %lu runs.", (unsigned long)plan.runs);
    ulog("Do not switch the unit off or unplug it");
    ulog("while writing.");
    ulog("Ensure FM-1 battery is sufficiently charged.");
    char plan_line[64];
    snprintf(plan_line, sizeof plan_line, "%lu write, %lu erase sectors",
             (unsigned long)plan.to_write, (unsigned long)plan.to_erase);
    if (!confirm_connected_destructive("Ready to Write", plan_line,
                                       have_backup ? "Verified backup is available." : "NO BACKUP is available.",
                                       "Do not disconnect or switch off.",
                                       connected_device_ui::OPERATION_RESCUE)) {
        ulog("Cancelled: nothing written.");
        return RESCUE_CANCELLED;
    }
    if (!battery_protection::allow_start(battery_protection::OPERATION_DESTRUCTIVE_RECOVERY)) {
        ulog("Cancelled: nothing written.");
        return RESCUE_CANCELLED;
    }
    operation_log.flush();
    ui::clear_log();
    ui::console("Writing", TFT_YELLOW);
    uint32_t t0 = millis();
    if (!writer::apply(img, plan, ulog, write_progress, err, sizeof err)) {
        ui::console("WRITE FAILED", TFT_RED);
        ulog("%s", err);
        ulog("Do NOT switch the unit off.");
        if (have_backup) ulog("Its backup: %s", bak);
        return backup_recovery_ui::recovery_failure_outcome(err) ==
                       backup_recovery_ui::OUTCOME_VERIFICATION_FAILED
                   ? RESCUE_VERIFY_FAILED : RESCUE_FAILED;
    }
    ui::console("Rescue installed", TFT_GREEN);
    ulog("Done in %lu s. Restart Device boots the unit.",
         (unsigned long)((millis() - t0) / 1000));
    return RESCUE_COMPLETE;
}

static connected_session::EndReason connected_menu(
        const jl::Info &info, connected_session::State *session) {
    const bool fm1_allowed = connected_session::fm1_operations_allowed(*session);
    prepare_device_information(info, &session->information_detail);
    connected_device_ui::State state = connected_device_ui::initial_state();
    uint32_t marquee_started = millis();
    int last_marquee_offset = -1;
    draw_connected_menu(state, fm1_allowed);
    ui::wait_released();
    uint32_t last_ping = millis();
    for (;;) {
        connected_device_ui::Operation operation = connected_device_ui::OPERATION_NONE;
        const connected_device_ui::Effect effect = connected_device_ui::transition(
            &state, contextual_ui::map_key(ui::read_navigation_key()), &operation);
        if (effect == connected_device_ui::EFFECT_REDRAW) {
            marquee_started = millis();
            last_marquee_offset = -1;
            draw_connected_menu(state, fm1_allowed);
        } else if (effect == connected_device_ui::EFFECT_DETAILS) {
            const connected_device_ui::Operation selected =
                static_cast<connected_device_ui::Operation>(state.selection);
            const connected_device_ui::DetailSnapshot *snapshot =
                connected_device_ui::detail_for_operation(
                    selected, session->information_detail, session->backup_detail);
            if (snapshot) {
                if (!show_detail_snapshot(*snapshot)) return connected_session::END_DISCONNECTED;
            } else if (!show_operation_help(selected)) {
                return connected_session::END_DISCONNECTED;
            }
            marquee_started = millis();
            last_marquee_offset = -1;
            draw_connected_menu(state, fm1_allowed);
            ui::wait_released();
        } else if (effect == connected_device_ui::EFFECT_EXIT) {
            ulog("Left in download mode.");
            return connected_session::END_USER_EXIT;
        } else if (effect == connected_device_ui::EFFECT_SELECT) {
            if (!connected_device_ui::available(operation, fm1_allowed)) {
                const char *reason = unit.model == engine::MODEL_SMK37
                                         ? "SMK-37 is detected but unsupported."
                                         : "A verified FM-1 is required.";
                ulog("%s", reason);
                if (!wait_connected_message("Operation Blocked", "BLOCKED", reason,
                                            "Device identity failed closed.",
                                            "Nothing was changed.", true))
                    return connected_session::END_DISCONNECTED;
            } else if (operation == connected_device_ui::OPERATION_INFORMATION) {
                if (!show_detail_snapshot(session->information_detail))
                    return connected_session::END_DISCONNECTED;
            } else if (operation == connected_device_ui::OPERATION_BACKUP) {
                ui::wait_released();
                ui::clear_log();
                engine::BackupResult backup_result;
                operation_log_support::begin(&operation_log, "Standalone flash backup", &info);
                const bool ok = backup(info, backup_recovery_ui::OPERATION_FLASH_BACKUP,
                                       "Manual backup", &backup_result);
                const char *path = ok ? backup_result.binary_path : "not created";
                operation_log.flush();
                operation_log.line(millis(), "Backup filename", path);
                operation_log.line(millis(), "Backup verification",
                                   ok ? "device CRC32 and SD readback verified" : "failed");
                operation_log.line(millis(), "Backup information file",
                                   ok && backup_result.metadata_written
                                       ? backup_result.metadata_path
                                       : ok ? "could not be saved" : "not created");
                operation_log_support::finish(&operation_log,
                    ok ? "standalone flash backup verified" : "standalone flash backup failed");
                char file[96] = {};
                if (ok) snprintf(file, sizeof file, "%s%s", path,
                                 backup_result.metadata_written ? "" : " (info file not saved)");
                char diagnostics[connected_device_ui::DETAIL_FIELD_CHARS] = {};
                ui::copy_log_text(diagnostics, sizeof diagnostics);
                connected_device_ui::set_detail(
                    &session->backup_detail, connected_device_ui::OPERATION_BACKUP,
                    "Flash Backup", ok ? "COMPLETE" : "FAILED",
                    ok ? "Verified backup saved to SD. Connected flash was not modified."
                       : "Backup was not completed. No device write was attempted.",
                    ok ? file : diagnostics,
                    ok ? diagnostics : nullptr);
                const auto result = backup_recovery_ui::result_presentation(
                    backup_recovery_ui::OPERATION_FLASH_BACKUP,
                    ok ? backup_recovery_ui::OUTCOME_SUCCESS
                       : backup_recovery_ui::OUTCOME_BACKUP_FAILED,
                    ok, ok, false);
                if (!wait_backup_recovery_result(result,
                        ok ? file : "No verified backup file was created.",
                        ok ? "CRC32 matched the connected flash." : diagnostics))
                    return connected_session::END_DISCONNECTED;
            } else if (operation == connected_device_ui::OPERATION_RESCUE) {
                ui::wait_released();
                char backup_path[backup_metadata::PATH_SIZE] = {};
                operation_log_support::begin(&operation_log, "Advanced Bootloader Rescue", &info);
                const RescueResult rescue_result = rescue(info, backup_path);
                operation_log.flush();
                operation_log.line(millis(), "Backup filename",
                                   backup_path[0] ? backup_path : "not available");
                operation_log.line(millis(), "Backup verification",
                                   backup_path[0] ? "device CRC32 and SD readback verified"
                                                  : "no verified backup available");
                const backup_recovery_ui::Outcome outcome =
                    rescue_result == RESCUE_COMPLETE ? backup_recovery_ui::OUTCOME_SUCCESS :
                    rescue_result == RESCUE_UNCHANGED ? backup_recovery_ui::OUTCOME_NO_CHANGE :
                    rescue_result == RESCUE_CANCELLED ? backup_recovery_ui::OUTCOME_CANCELLED :
                    rescue_result == RESCUE_BACKUP_FAILED ? backup_recovery_ui::OUTCOME_BACKUP_FAILED :
                    rescue_result == RESCUE_VERIFY_FAILED ? backup_recovery_ui::OUTCOME_VERIFICATION_FAILED :
                    rescue_result == RESCUE_BLOCKED ? backup_recovery_ui::OUTCOME_BLOCKED :
                    backup_recovery_ui::OUTCOME_RECOVERY_FAILED;
                char backup_line[backup_metadata::PATH_SIZE + 10] = {};
                if (backup_path[0]) snprintf(backup_line, sizeof backup_line, "Backup: %s", backup_path);
                const auto result = backup_recovery_ui::result_presentation(
                    backup_recovery_ui::OPERATION_ADVANCED_RESCUE, outcome,
                    backup_path[0], rescue_result == RESCUE_COMPLETE || rescue_result == RESCUE_UNCHANGED,
                    false);
                if (rescue_result == RESCUE_CANCELLED)
                    operation_log.line(millis(), "Cancellation", "cancelled before recovery write");
                if (rescue_result == RESCUE_VERIFY_FAILED)
                    operation_log.line(millis(), "Recovery verification", "failed");
                else if (rescue_result == RESCUE_COMPLETE || rescue_result == RESCUE_UNCHANGED)
                    operation_log.line(millis(), "Recovery verification", "completed");
                operation_log.line(millis(), "Restart command", "not attempted in rescue operation");
                const char *log_outcome =
                    rescue_result == RESCUE_COMPLETE ? "bootloader rescue verified" :
                    rescue_result == RESCUE_UNCHANGED ? "bootloader rescue required no change" :
                    rescue_result == RESCUE_CANCELLED ? "bootloader rescue cancelled" :
                    rescue_result == RESCUE_BACKUP_FAILED ? "bootloader rescue blocked by backup failure" :
                    rescue_result == RESCUE_VERIFY_FAILED ? "bootloader rescue verification failed" :
                    rescue_result == RESCUE_BLOCKED ? "bootloader rescue blocked" :
                    "bootloader rescue failed";
                operation_log_support::finish(&operation_log, log_outcome);
                if (!wait_backup_recovery_result(result,
                        backup_path[0] ? backup_line : "No verified backup file is available.",
                        rescue_result == RESCUE_COMPLETE
                            ? "Use Restart Device to boot the installed loader."
                            : "Protected-region policy remains enforced."))
                    return connected_session::END_DISCONNECTED;
            } else if (operation == connected_device_ui::OPERATION_RESTART) {
                ui::wait_released();
                char err[96];
                const bool restarted = jl::restart(err, sizeof err);
                if (restarted) ulog("Restarted: the unit boots its firmware.");
                else ulog("Restart failed: %s", err);
                if (restarted) {
                    wait_connected_message("Restart Device", "SENT",
                                           "Device restart command was sent.",
                                           "The connected session is ending.",
                                           "Cardputer USB host will restart safely.",
                                           false, false);
                } else if (!wait_connected_message(
                               "Restart Device", "FAILED", "Device restart failed.", err,
                               "Open Details for the diagnostic log.", true)) {
                    return connected_session::END_DISCONNECTED;
                }
                return restarted ? connected_session::END_RESTART_SENT
                                 : connected_session::END_USER_EXIT;
            }
            marquee_started = millis();
            last_marquee_offset = -1;
            draw_connected_menu(state, fm1_allowed);
            ui::wait_released();
        }
        const int label_width = connected_label_width(state.selection, fm1_allowed);
        installation_log_viewer::State marquee_state =
            installation_log_viewer::initial_state(marquee_started);
        const int marquee_offset = installation_log_viewer::marquee_offset(
            marquee_state, millis(),
            ui_type::text_width(inspector_fonts::BarlowMedium18,
                                connected_device_ui::label(state.selection)),
            label_width);
        if (marquee_offset != last_marquee_offset) {
            draw_connected_menu(state, fm1_allowed, marquee_offset);
            last_marquee_offset = marquee_offset;
        }
        delay(15);
        if (!service_connected_keepalive(&last_ping)) {
            ulog("The unit was disconnected.");
            return connected_session::END_DISCONNECTED;
        }
    }
}

static bool prepare_midi_connection() {
    ui::clear_log();
    ui::console("MIDI Soft-Key", TFT_YELLOW);
    ulog("Connect powered-on unit via USB-C.");
    ui::status("Sending MIDI soft key...");
    return true;
}

static void close_connected_session(connected_session::State *session,
                                    connected_session::EndReason reason) {
    connected_session::finish(session, reason);
    engine::reset_session();
    connected_session::cleanup(session);
}

static void run_connected_session(connected_session::Method method) {
    // Detail snapshots are deliberately static: together they are several KiB,
    // and begin()/cleanup() still guarantee a fresh bounded session each time.
    static connected_session::State session;
    connected_session::begin(&session, method);
    engine::reset_session();
    const bool diagnostic = method == connected_session::METHOD_USB_KEY;
    if (diagnostic) engine::usbkey_diagnostic_begin();
    const bool prepared = method == connected_session::METHOD_USB_KEY
                              ? enter_download_mode()
                              : prepare_midi_connection();
    if (!connected_session::preparation_finished(&session, prepared)) {
        if (diagnostic && !engine::usbkey_diagnostic_save("PREPARATION_NOT_COMPLETED"))
            ulog("USB key diagnostic SD save failed.");
        close_connected_session(&session, connected_session::END_CANCELLED);
        return;
    }
    if (method == connected_session::METHOD_USB_KEY) ui::status("Connecting...");
    jl::Info info = {};
    char err[96];
    const engine::ConnectResult c = method == connected_session::METHOD_USB_KEY
                                        ? engine::connect(&info, err, sizeof err)
                                        : engine::connect_midi(&info, err, sizeof err);
    if (diagnostic && c != engine::CONN_OK) {
        if (!engine::usbkey_diagnostic_save(c == engine::CONN_NOT_ROM ? "NOT_ROM" :
                c == engine::CONN_NO_DEVICE ? "NO_DEVICE" :
                c == engine::CONN_HOST_ERROR ? "HOST_ERROR" : "LOADER_FAILED"))
            ulog("USB key diagnostic SD save failed.");
    }
    if (c != engine::CONN_OK) {
        ui::console(c == engine::CONN_LOADER_FAILED
                        ? "Loader failed"
                        : method == connected_session::METHOD_USB_MIDI ? "MIDI failed"
                                                                       : "No connection",
                    TFT_RED);
        ulog("%s", err);
        close_connected_session(&session, connected_session::END_CONNECTION_FAILED);
        return;
    }
    if (!connected_session::connection_finished(&session, unit.model)) {
        if (diagnostic && !engine::usbkey_diagnostic_save("IDENTITY_REJECTED"))
            ulog("USB key diagnostic SD save failed.");
        ui::console("Device rejected", TFT_RED);
        ulog("Unidentified device: %s (%s).", unit.name, unit.why);
        ulog("No connected-device operation was made available.");
        close_connected_session(&session, connected_session::END_UNIDENTIFIED_DEVICE);
        return;
    }
    if (diagnostic && !engine::usbkey_diagnostic_save("CONNECTED"))
        ulog("USB key diagnostic SD save failed.");
    ui::console("Connected", TFT_GREEN);
    ulog("Unit: %s (%s)", unit.name, unit.why);
    ulog("Flash: %06lX %s", (unsigned long)info.flash_id, engine::flash_chip_name(info.flash_id));
    close_connected_session(&session, connected_menu(info, &session));
}

static void run_midi_identity() {
    ui::clear_log();
    ui::console("FM-1 Identity", TFT_YELLOW);
    ulog("Read-only USB-MIDI commands 0x11, 0x31.");
    ulog("Connect the powered-on FM-1 via USB-C.");
    ui::status("Waiting for USB-MIDI...");
    usbkey::bus_float();
    char identity[28], err[96] = {};
    host::MidiCapabilityDiagnostic diagnostic;
    uint16_t vid = 0, pid = 0;
    if (host::midi_identity(12000, identity, sizeof identity, &diagnostic, &vid, &pid, ulog, err, sizeof err)) {
        ui::console("FM-1 identified", TFT_GREEN);
        ulog("USB device: %04X:%04X", vid, pid);
        ulog("Identity: %s", identity);
        if (diagnostic.status == host::MIDI_CAPABILITY_OK) {
            const ota_capability::Capability &cap = diagnostic.capability;
            char build[65];
            for (size_t i = 0; i < sizeof cap.build_hash; i++) {
                snprintf(build + i * 2, sizeof build - i * 2, "%02x", cap.build_hash[i]);
            }
            ulog("OTA protocol: %u", cap.protocol_version);
            ulog("Product family: %u", cap.product_family);
            ulog("Updater state: %u", cap.updater_state);
            ulog("Flash geometry: %lu bytes", (unsigned long)cap.flash_size);
            ulog("Maximum request: %u bytes", cap.maximum_request_length);
            ulog("Current build:");
            ulog("%.32s", build);
            ulog("%s", build + 32);
            ulog("Error status: %u", cap.error_status);
        } else if (diagnostic.status == host::MIDI_CAPABILITY_TIMED_OUT) {
            ulog("OTA capability: no 0x31 response.");
            ulog("May be unsupported; compatibility is unknown.");
        } else if (diagnostic.status == host::MIDI_CAPABILITY_MALFORMED) {
            ulog("OTA capability: malformed 0x31 response.");
            ulog("Compatibility is unknown.");
        } else if (diagnostic.status == host::MIDI_CAPABILITY_RESCUE_LOADER) {
            ulog("OTA capability: verified m-bootloader rescue mode.");
            ulog("Bootloader: %s, flash %06lX %luK",
                 diagnostic.bootloader.version,
                 (unsigned long)diagnostic.bootloader.jedec_id,
                 (unsigned long)(diagnostic.bootloader.flash_size / 1024));
        } else if (diagnostic.status == host::MIDI_CAPABILITY_UNSUPPORTED) {
            const ota_capability::Capability &cap = diagnostic.capability;
            ulog("OTA capability: unsupported values.");
            ulog("Protocol %u family %u updater %u", cap.protocol_version,
                 cap.product_family, cap.updater_format);
            ulog("Flash %lu max request %u", (unsigned long)cap.flash_size,
                 cap.maximum_request_length);
            ulog("Compatibility is unknown.");
        } else {
            ulog("OTA capability query failed: %s", err[0] ? err : "transport error");
            ulog("Identity remains valid; compatibility is unknown.");
        }
    } else {
        ui::console("Identity failed", TFT_RED);
        if (vid || pid) ulog("USB device: %04X:%04X", vid, pid);
        ulog("%s", err[0] ? err : "unknown USB-MIDI error");
    }
    ui::status("Any key: restart the Cardputer");
    ui::wait_released();
    while (!ui::read_key()) delay(20);
    modes::restart_into(modes::ADVANCED);
}

static void run_pin_test() {
    int hi, lo;
    usbkey::pin_check(&hi, &lo);
    bool ok = hi == 3 && lo == 0;
    ui::clear_log();
    ui::console(ok ? "Pin check OK" : "Pin check FAILED", ok ? TFT_GREEN : TFT_RED);
    ulog("H%d L%d (expect H3 L0)", hi, lo);
    ulog("Run with nothing plugged into USB-C.");
    ui::status("Any key: back");
    while (!ui::read_key()) delay(20);
}

static bool save_pulse_diagnostic(bool measured, uint32_t edges, double period) {
    const auto a = usbkey::last_pulse_test_acquisition();
    char record[512];
    const int n = snprintf(record, sizeof record,
        "\n--- FM1 USB PULSE TEST %s ---\n"
        "uptime_ms=%lu measured=%u edges=%lu period_us=%.3f error=%ld\n"
        "gpio_before rtc=%08lX usj=%08lX enable=%08lX\n"
        "gpio_after rtc=%08lX usj=%08lX enable=%08lX config_result=%ld\n",
        development_build::IDENTIFIER, (unsigned long)millis(),
        (unsigned)measured, (unsigned long)edges, period,
        (long)usbkey::last_pulse_test_error(),
        (unsigned long)a.before.rtc_usb, (unsigned long)a.before.serial_jtag,
        (unsigned long)a.before.gpio_enable, (unsigned long)a.after.rtc_usb,
        (unsigned long)a.after.serial_jtag, (unsigned long)a.after.gpio_enable,
        (long)a.gpio_config_result);
    if (n <= 0 || n >= (int)sizeof record || !sd_ready()) return false;
    if (!SD.exists("/fm1") && !SD.mkdir("/fm1")) return false;
    File f = SD.open("/fm1/usbkey-diagnostics.txt", FILE_APPEND);
    if (!f) return false;
    const bool ok = f.write(reinterpret_cast<const uint8_t *>(record), (size_t)n) == (size_t)n;
    f.close();
    return ok;
}

static void run_pulse_test() {
    ui::clear_log();
    ui::console("Pulse test", TFT_YELLOW);
    ulog("Measuring for 3 s, nothing plugged in.");
    uint32_t n = 0;
    double period = 0;
    const bool measured = usbkey::pulse_test(&n, &period);
    if (!measured) {
        ui::console("Pulse test FAILED", TFT_RED);
        ulog("Pulse test setup error: %ld", (long)usbkey::last_pulse_test_error());
    } else {
        double ppm = (period - 1000.0) * 1000.0;
        bool ok = n > 2900 && n < 3100 && ppm > -500 && ppm < 500;
        ui::console(ok ? "Pulse test OK" : "Pulse test CHECK", ok ? TFT_GREEN : TFT_ORANGE);
        ulog("%lu edges, period %.3f us", (unsigned long)n, period);
        if (n >= 2) ulog("error %+.0f ppm (USB FS allows 2500)", ppm);
        else ulog("No usable pulse measurement.");
    }
    if (!save_pulse_diagnostic(measured, n, period)) ulog("Pulse diagnostic SD save failed.");
    ui::status("Any key: back");
    while (!ui::read_key()) delay(20);
}

static void run_console_logs() {
    uint8_t selected = 0;
    ui::wait_released();
    for (;;) {
        lcd.startWrite();
        lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
        ui_present::instrument_header("Console & Logs");
        ui_present::list_row(5, 34, 230, 28, "Recent Console", selected == 0);
        ui_present::list_row(5, 67, 230, 28, "Operation Logs", selected == 1);
        ui_present::instrument_action_bar({"BACK", nullptr, "OPEN"});
        lcd.endWrite();
        for (;;) {
            const contextual_ui::Input input = contextual_ui::map_key(ui::read_navigation_key());
            if (input == contextual_ui::INPUT_BACK || input == contextual_ui::INPUT_ACTION_LEFT) return;
            if (input == contextual_ui::INPUT_UP && selected != 0) { selected = 0; break; }
            if (input == contextual_ui::INPUT_DOWN && selected != 1) { selected = 1; break; }
            if (input == contextual_ui::INPUT_SELECT || input == contextual_ui::INPUT_ACTION_RIGHT) {
                if (selected == 0) {
                    ui::show_console();
                    ui::wait_released();
                    while (!ui::read_key()) delay(20);
                } else {
                    installation_log_ui::run();
                }
                ui::wait_released();
                break;
            }
            delay(15);
        }
    }
}

static void end_session() {
    engine::reset_session();
    ui::status("Any key: restart the Cardputer");
    ui::wait_released();
    while (!ui::read_key()) delay(20);
    modes::restart_into(modes::ADVANCED);  // the USB host is up: start over clean
}

void run() {
    advanced_ui::State state = advanced_ui::initial_state();
    draw_adv_menu(state);
    ui::wait_released();
    for (;;) {
        int k = ui::read_navigation_key();
        if (!k) {
            delay(15);
            continue;
        }
        uint8_t act = 0;
        const advanced_ui::Effect effect = advanced_ui::transition(&state, advanced_ui::map_key(k), &act);
        if (effect == advanced_ui::EFFECT_REDRAW) {
            draw_adv_menu(state);
            continue;
        }
        if (effect == advanced_ui::EFFECT_HELP) {
            help_ui::run(advanced_ui::help_topic(state.menu, state.selection));
            draw_adv_menu(state);
            continue;
        }
        if (effect == advanced_ui::EFFECT_EXIT) {
            ui::wait_released();
            return;
        }
        if (effect != advanced_ui::EFFECT_SELECT) continue;

        if (act == advanced_ui::ACTION_USB_KEY) {
            ui::wait_released();
            run_connected_session(connected_session::METHOD_USB_KEY);
            end_session();
        } else if (act == advanced_ui::ACTION_USB_MIDI) {
            ui::wait_released();
            run_connected_session(connected_session::METHOD_USB_MIDI);
            end_session();
        } else if (act == advanced_ui::ACTION_RAW_SD_FLASH) {
            ui::wait_released();
            flasher::run();
            draw_adv_menu(state);
        } else if (act == advanced_ui::ACTION_FIRMWARE_INSPECTOR) {
            ui::wait_released();
            inspector_ui::run();
            draw_adv_menu(state);
        } else if (act == advanced_ui::ACTION_PC_HANDOFF) {
            ui::wait_released();
            run_handoff();
            end_session();
        } else if (act == advanced_ui::ACTION_FM1_IDENTITY) {
            ui::wait_released();
            run_midi_identity();
            return;
        } else if (act == advanced_ui::ACTION_USB_PIN_TEST) {
            run_pin_test();
            draw_adv_menu(state);
        } else if (act == advanced_ui::ACTION_USB_PULSE_TEST) {
            run_pulse_test();
            draw_adv_menu(state);
        } else if (act == advanced_ui::ACTION_ABOUT || act == advanced_ui::ACTION_LICENCE) {
            help_ui::run_document(advanced_ui::document_topic(static_cast<advanced_ui::Action>(act)));
            draw_adv_menu(state);
        } else if (act == advanced_ui::ACTION_CONSOLE_LOGS) {
            run_console_logs();
            draw_adv_menu(state);
        }
    }
}

}  // namespace advanced
