#pragma once

#include <stddef.h>
#include <stdint.h>

#include "contextual_ui.h"
#include "ui_typography.h"

namespace backup_recovery_ui {

static constexpr int PROGRESS_X = 12;
static constexpr int PROGRESS_Y = 83;
static constexpr int PROGRESS_WIDTH = 216;
static constexpr int PROGRESS_HEIGHT = 10;
static constexpr int HEADER_TITLE_X = 6;
static constexpr int HEADER_TEXT_RIGHT = 164;
static constexpr int HEADER_GAP = 10;
static constexpr int RESULT_BODY_X = 8;
static constexpr int RESULT_BODY_WIDTH = 224;
static constexpr uint8_t RESULT_VISIBLE_LINES = 4;
static constexpr int DETAILS_BODY_X = 8;
static constexpr int DETAILS_BODY_Y = 28;
static constexpr int DETAILS_BODY_WIDTH = 218;
static constexpr int DETAILS_LINE_HEIGHT = 19;
static constexpr uint8_t DETAILS_VISIBLE_LINES = 4;
static constexpr size_t DETAILS_LINE_CHARS = 128;
static constexpr uint8_t DETAILS_FIELD_LIMIT = 8;

enum Operation : uint8_t {
    OPERATION_FLASH_BACKUP = 0,
    OPERATION_RAW_INSTALL_BACKUP,
    OPERATION_RESCUE_BACKUP,
    OPERATION_GUIDED_RESCUE,
    OPERATION_ADVANCED_RESCUE,
    OPERATION_RAW_INSTALL,
};

enum Stage : uint8_t {
    STAGE_READING_AND_SAVING_BACKUP = 0,
    STAGE_VERIFYING_BACKUP,
    STAGE_PREPARING_RECOVERY,
    STAGE_ERASING_WRITING_VERIFYING,
    STAGE_RESTARTING_DEVICE,
};

enum Outcome : uint8_t {
    OUTCOME_SUCCESS = 0,
    OUTCOME_CANCELLED,
    OUTCOME_BACKUP_FAILED,
    OUTCOME_RECOVERY_FAILED,
    OUTCOME_VERIFICATION_FAILED,
    OUTCOME_BLOCKED,
    OUTCOME_NO_CHANGE,
    OUTCOME_RESTART_FAILED,
};

struct ProgressPresentation {
    const char *title;
    const char *status;
    const char *detail;
    uint8_t percent;
    bool measured;
    bool cancellable;
};

struct ResultPresentation {
    const char *header;
    const char *status;
    const char *summary;
    const char *verification;
    const char *next_action;
    const char *acknowledge_label;
    bool details_available;
};

struct DetailsText {
    const char *fields[DETAILS_FIELD_LIMIT] = {};
    uint8_t count = 0;
};

struct DetailsViewport {
    uint16_t scroll = 0;
};

enum ResultEffect : uint8_t {
    RESULT_EFFECT_NONE = 0,
    RESULT_EFFECT_DETAILS,
    RESULT_EFFECT_ACKNOWLEDGE,
};

uint8_t measured_percent(uint32_t done, uint32_t total);
ProgressPresentation progress_presentation(Operation operation, Stage stage,
                                           uint32_t done, uint32_t total);
contextual_ui::Actions progress_actions(const ProgressPresentation &presentation);
ResultPresentation result_presentation(Operation operation, Outcome outcome,
                                       bool backup_available,
                                       bool verification_established,
                                       bool restart_established,
                                       bool details_available = true,
                                       bool continue_workflow = false);
contextual_ui::Actions result_actions(const ResultPresentation &presentation);
ResultEffect result_effect(int key, const ResultPresentation &presentation);
Outcome recovery_failure_outcome(const char *diagnostic);
int header_title_width(const ui_type::Font &status_font, const char *status);
DetailsText details_text(const ResultPresentation &presentation,
                         const char *detail1 = nullptr,
                         const char *detail2 = nullptr,
                         const char *diagnostic = nullptr);
uint16_t details_line_count(const ui_type::Font &font, const DetailsText &text);
bool details_line_at(const ui_type::Font &font, const DetailsText &text,
                     uint16_t line_index, char *output, size_t output_size);
uint16_t details_maximum_scroll(uint16_t line_count);
bool scroll_details(DetailsViewport *viewport, int delta, uint16_t line_count);
bool details_back_requested(int key);

#ifdef ARDUINO
void draw_progress(const ProgressPresentation &presentation, bool low_battery = false);
void draw_result(const ResultPresentation &presentation,
                 const char *detail1 = nullptr,
                 const char *detail2 = nullptr);
void draw_details(const char *title, const DetailsText &text,
                  const DetailsViewport &viewport);
#endif

}  // namespace backup_recovery_ui