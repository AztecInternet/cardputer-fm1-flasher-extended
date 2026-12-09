#include "backup_recovery_ui.h"

#include <string.h>

namespace backup_recovery_ui {

uint8_t measured_percent(uint32_t done, uint32_t total) {
    if (!total) return 0;
    if (done >= total) return 100;
    return static_cast<uint8_t>((static_cast<uint64_t>(done) * 100u) / total);
}

namespace {

const char *backup_title(Operation operation) {
    (void)operation;
    return "Backup";
}

const char *operation_title(Operation operation) {
    switch (operation) {
        case OPERATION_FLASH_BACKUP: return "Backup";
        case OPERATION_RAW_INSTALL_BACKUP: return "Backup";
        case OPERATION_RESCUE_BACKUP: return "Backup";
        case OPERATION_GUIDED_RESCUE: return "Rescue";
        case OPERATION_ADVANCED_RESCUE: return "Rescue";
        case OPERATION_RAW_INSTALL: return "Install";
        default: return "Recovery";
    }
}

bool backup_operation(Operation operation) {
    return operation == OPERATION_FLASH_BACKUP ||
           operation == OPERATION_RAW_INSTALL_BACKUP ||
           operation == OPERATION_RESCUE_BACKUP;
}

}  // namespace

ProgressPresentation progress_presentation(Operation operation, Stage stage,
                                           uint32_t done, uint32_t total) {
    ProgressPresentation view = {
        operation_title(operation), "Preparing", "Please wait.", measured_percent(done, total),
        total != 0, false,
    };
    switch (stage) {
        case STAGE_READING_AND_SAVING_BACKUP:
            view.title = backup_title(operation);
            view.status = "Reading flash";
            view.detail = "Saving measured blocks to SD.";
            break;
        case STAGE_VERIFYING_BACKUP:
            view.title = backup_title(operation);
            view.status = "Verifying backup";
            view.detail = "Reading the saved file from SD.";
            break;
        case STAGE_PREPARING_RECOVERY:
            view.status = operation == OPERATION_RAW_INSTALL ? "Preparing install"
                                                             : "Preparing rescue";
            view.detail = "Comparing flash sectors.";
            break;
        case STAGE_ERASING_WRITING_VERIFYING:
            view.status = operation == OPERATION_RAW_INSTALL ? "Installing firmware"
                                                             : "Installing rescue";
            view.detail = "Erase, write and verify in progress.";
            break;
        case STAGE_RESTARTING_DEVICE:
            view.status = "Sending restart";
            view.detail = "Sending the restart command.";
            view.measured = false;
            view.percent = 0;
            break;
        default:
            break;
    }
    return view;
}

contextual_ui::Actions progress_actions(const ProgressPresentation &presentation) {
    return presentation.cancellable ? contextual_ui::Actions{"CANCEL", nullptr, nullptr}
                                    : contextual_ui::Actions{};
}

ResultPresentation result_presentation(Operation operation, Outcome outcome,
                                       bool backup_available,
                                       bool verification_established,
                                       bool restart_established,
                                       bool details_available,
                                       bool continue_workflow) {
    ResultPresentation view = {
        operation_title(operation), "FAILED", "Operation did not complete.",
        "Integrity was not confirmed.", "Open Details before retrying.",
        continue_workflow ? "CONTINUE" : "DONE", details_available,
    };
    switch (outcome) {
        case OUTCOME_SUCCESS:
            view.status = "DONE";
            view.summary = backup_operation(operation)
                               ? "Backup saved successfully."
                               : (operation == OPERATION_RAW_INSTALL
                                      ? "Firmware installed successfully."
                                      : "Rescue completed successfully.");
            view.verification = verification_established
                                    ? "Integrity check passed."
                                    : "Integrity was not confirmed.";
            view.next_action = continue_workflow
                                   ? "Ready to continue."
                                   : (restart_established
                                          ? "Restart command sent."
                                          : "Ready to continue.");
            break;
        case OUTCOME_CANCELLED:
            view.status = "CANCELLED";
            view.summary = "Operation cancelled.";
            view.verification = backup_available ? "Verified backup remains available."
                                                 : "No new backup was saved.";
            view.next_action = "No firmware changes were made.";
            break;
        case OUTCOME_BACKUP_FAILED:
            view.status = "BACKUP FAIL";
            view.summary = "Backup could not be saved.";
            view.verification = "Integrity check did not pass.";
            view.next_action = "Check the SD card and retry.";
            break;
        case OUTCOME_RECOVERY_FAILED:
            view.status = "FAILED";
            view.summary = operation == OPERATION_RAW_INSTALL
                               ? "Installation did not complete."
                               : "Recovery did not complete.";
            view.verification = "Final integrity was not confirmed.";
            view.next_action = "Keep FM-1 on. Open Details.";
            break;
        case OUTCOME_VERIFICATION_FAILED:
            view.status = "VERIFY FAILED";
            view.summary = "Written data failed verification.";
            view.verification = "Flash integrity check did not pass.";
            view.next_action = "Keep FM-1 on. Open Details.";
            break;
        case OUTCOME_BLOCKED:
            view.status = "BLOCKED";
            view.summary = "Safety checks blocked this action.";
            view.verification = "No write was authorised.";
            view.next_action = "Open Details before retrying.";
            break;
        case OUTCOME_NO_CHANGE:
            view.status = "NO CHANGE";
            view.summary = operation == OPERATION_RAW_INSTALL
                               ? "Firmware already matches."
                               : "Rescue image already matches.";
            view.verification = "No changes were made.";
            view.next_action = restart_established ? "Restart command sent."
                                                   : "Restart command was not sent.";
            break;
        case OUTCOME_RESTART_FAILED:
            view.status = "RESTART FAIL";
            view.summary = "Flash work completed.";
            view.verification = verification_established ? "Integrity check passed."
                                                         : "Integrity was not confirmed.";
            view.next_action = "Restart command failed. Open Details.";
            break;
        default:
            break;
    }
    return view;
}

contextual_ui::Actions result_actions(const ResultPresentation &presentation) {
    return {nullptr, presentation.details_available ? "DETAILS" : nullptr,
            presentation.acknowledge_label};
}

ResultEffect result_effect(int key, const ResultPresentation &presentation) {
    const contextual_ui::Input input = contextual_ui::map_key(key);
    if (presentation.details_available && input == contextual_ui::INPUT_ACTION_CENTER)
        return RESULT_EFFECT_DETAILS;
    if (input == contextual_ui::INPUT_ACTION_RIGHT || input == contextual_ui::INPUT_SELECT)
        return RESULT_EFFECT_ACKNOWLEDGE;
    return RESULT_EFFECT_NONE;
}

Outcome recovery_failure_outcome(const char *diagnostic) {
    if (diagnostic && (strstr(diagnostic, "reads back CRC") ||
                       strstr(diagnostic, "final check:") ||
                       strstr(diagnostic, "does not match"))) {
        return OUTCOME_VERIFICATION_FAILED;
    }
    return OUTCOME_RECOVERY_FAILED;
}

int header_title_width(const ui_type::Font &status_font, const char *status) {
    const int status_width = ui_type::text_width(status_font, status ? status : "");
    const int width = HEADER_TEXT_RIGHT - HEADER_GAP - status_width - HEADER_TITLE_X;
    return width > 0 ? width : 0;
}

DetailsText details_text(const ResultPresentation &presentation,
                         const char *detail1, const char *detail2,
                         const char *diagnostic) {
    DetailsText text;
    const char *fields[] = {presentation.summary, detail1, detail2,
                            presentation.verification, presentation.next_action,
                            diagnostic};
    for (const char *field : fields) {
        if (!field || !field[0] || text.count >= DETAILS_FIELD_LIMIT) continue;
        bool duplicate = false;
        for (uint8_t i = 0; i < text.count; ++i) {
            if (strcmp(text.fields[i], field) == 0) {
                duplicate = true;
                break;
            }
        }
        if (!duplicate) text.fields[text.count++] = field;
    }
    return text;
}

uint16_t details_line_count(const ui_type::Font &font, const DetailsText &text) {
    uint16_t total = 0;
    for (uint8_t i = 0; i < text.count; ++i) {
        const uint16_t count = ui_type::wrapped_line_count(
            font, text.fields[i], DETAILS_BODY_WIDTH);
        if (UINT16_MAX - total < count) return UINT16_MAX;
        total = static_cast<uint16_t>(total + count);
    }
    return total;
}

bool details_line_at(const ui_type::Font &font, const DetailsText &text,
                     uint16_t line_index, char *output, size_t output_size) {
    if (!output || !output_size) return false;
    output[0] = 0;
    for (uint8_t i = 0; i < text.count; ++i) {
        const uint16_t count = ui_type::wrapped_line_count(
            font, text.fields[i], DETAILS_BODY_WIDTH);
        if (line_index < count) {
            return ui_type::wrapped_line_at(font, text.fields[i], DETAILS_BODY_WIDTH,
                                            line_index, output, output_size);
        }
        line_index = static_cast<uint16_t>(line_index - count);
    }
    return false;
}

uint16_t details_maximum_scroll(uint16_t line_count) {
    return line_count > DETAILS_VISIBLE_LINES
               ? static_cast<uint16_t>(line_count - DETAILS_VISIBLE_LINES) : 0;
}

bool scroll_details(DetailsViewport *viewport, int delta, uint16_t line_count) {
    if (!viewport || !delta) return false;
    const uint16_t maximum = details_maximum_scroll(line_count);
    if (viewport->scroll > maximum) viewport->scroll = maximum;
    if (delta < 0) {
        if (!viewport->scroll) return false;
        --viewport->scroll;
        return true;
    }
    if (viewport->scroll >= maximum) return false;
    ++viewport->scroll;
    return true;
}

bool details_back_requested(int key) {
    const contextual_ui::Input input = contextual_ui::map_key(key);
    return input == contextual_ui::INPUT_ACTION_LEFT || input == contextual_ui::INPUT_BACK;
}

}  // namespace backup_recovery_ui

#ifdef ARDUINO

#include <stdio.h>

#include "help_ui.h"
#include "inspector_fonts.h"
#include "ui.h"
#include "ui_presentation.h"

namespace backup_recovery_ui {
namespace {

void draw_body_line(int y, const char *value, uint16_t color) {
    if (!value || !value[0]) return;
    ui_present::fitted_text(inspector_fonts::Barlow15, 8, y, 224, value, color,
                            ui_present::COLOR_DARK_TEAL);
}

}  // namespace

void draw_progress(const ProgressPresentation &presentation, bool low_battery) {
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    ui_present::instrument_header(presentation.title, "WORKING");
    ui_present::instrument_body_line(30, presentation.status);
    draw_body_line(53, presentation.detail, ui_present::COLOR_PALE_TEAL);
    if (low_battery) draw_body_line(68, "LOW BATTERY - DO NOT DISCONNECT", ui_present::COLOR_WARNING);
    lcd.drawRoundRect(PROGRESS_X, PROGRESS_Y, PROGRESS_WIDTH, PROGRESS_HEIGHT, 2,
                      ui_present::COLOR_TEAL_DIVIDER);
    if (presentation.measured) {
        const int width = (PROGRESS_WIDTH - 4) * presentation.percent / 100;
        lcd.fillRoundRect(PROGRESS_X + 2, PROGRESS_Y + 2, width, PROGRESS_HEIGHT - 4, 2,
                          ui_present::COLOR_PALE_ORANGE);
        char percent[8];
        snprintf(percent, sizeof percent, "%u%%", static_cast<unsigned>(presentation.percent));
        ui_present::text_right(inspector_fonts::Barlow15, PROGRESS_X + PROGRESS_WIDTH,
                               PROGRESS_Y + PROGRESS_HEIGHT + 2, percent,
                               ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);
    }
    const contextual_ui::Actions actions = progress_actions(presentation);
    if (actions.left || actions.center || actions.right)
        ui_present::instrument_action_bar(actions);
    lcd.endWrite();
}

void draw_result(const ResultPresentation &presentation,
                 const char *detail1, const char *detail2) {
    (void)detail2;  // Full secondary text is available in the scrollable Details view.
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    ui_present::instrument_header(presentation.header, presentation.status);
    const bool success = strcmp(presentation.status, "DONE") == 0 ||
                         strcmp(presentation.status, "NO CHANGE") == 0;
    lcd.fillRect(0, contextual_ui::HEADER_HEIGHT, 3,
                 contextual_ui::ACTION_Y - contextual_ui::HEADER_HEIGHT,
                 success ? ui_present::COLOR_SUCCESS :
                 (strcmp(presentation.status, "CANCELLED") == 0
                      ? ui_present::COLOR_WARNING : ui_present::COLOR_ERROR));
    const char *lines[] = {presentation.summary, detail1,
                           presentation.verification, presentation.next_action};
    int y = 27;
    for (const char *line : lines) {
        if (!line || !line[0]) continue;
        ui_present::fitted_text(inspector_fonts::Barlow15, 8, y, 224, line,
                                line == presentation.next_action
                                    ? ui_present::COLOR_PALE_TEAL
                                    : ui_present::COLOR_PALE_ORANGE,
                                ui_present::COLOR_DARK_TEAL);
        y += 19;
    }
    ui_present::instrument_action_bar(result_actions(presentation));
    lcd.endWrite();
}

void draw_details(const char *title, const DetailsText &text,
                  const DetailsViewport &viewport) {
    const uint16_t line_count = details_line_count(inspector_fonts::Barlow15, text);
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    ui_present::instrument_header(title, "DETAILS");
    const ui_type::Rect clip = {DETAILS_BODY_X, DETAILS_BODY_Y,
                                DETAILS_BODY_WIDTH,
                                DETAILS_VISIBLE_LINES * DETAILS_LINE_HEIGHT};
    for (uint8_t row = 0; row < DETAILS_VISIBLE_LINES; ++row) {
        char line[DETAILS_LINE_CHARS];
        if (!details_line_at(inspector_fonts::Barlow15, text,
                             static_cast<uint16_t>(viewport.scroll + row),
                             line, sizeof line)) break;
        ui_present::text(inspector_fonts::Barlow15, DETAILS_BODY_X,
                         DETAILS_BODY_Y + row * DETAILS_LINE_HEIGHT,
                         line, ui_present::COLOR_PALE_ORANGE,
                         ui_present::COLOR_DARK_TEAL, 0, &clip);
    }
    if (viewport.scroll) {
        lcd.fillTriangle(237, 28, 233, 33, 239, 33, ui_present::COLOR_PALE_ORANGE);
    }
    if (viewport.scroll < details_maximum_scroll(line_count)) {
        lcd.fillTriangle(237, 102, 233, 97, 239, 97, ui_present::COLOR_PALE_ORANGE);
    }
    ui_present::instrument_action_bar({"BACK", nullptr, nullptr});
    lcd.endWrite();
}

}  // namespace backup_recovery_ui

#endif