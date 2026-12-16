#pragma once

#include <stddef.h>
#include <stdint.h>

#include "contextual_ui.h"
#include "official_legacy_ota.h"
#include "official_legacy_ota_transport.h"

namespace installation_ui {

static constexpr int BODY_X = 8;
static constexpr int BODY_WIDTH = 224;
static constexpr int DETAILS_Y = 26;
static constexpr uint8_t DETAILS_VISIBLE_LINES = 4;

// Presentation only: these messages describe checks before any OTA write.
struct PreparationFailurePresentation {
    const char *header;
    const char *status;
    const char *guidance;
};
PreparationFailurePresentation preparation_failure(bool identity_valid, bool target_check_passed);
// Only the no-USB-device timeout gets the SD retry message. Other identity
// failures may occur with a connected device and must retain their own guidance.
bool connection_timed_out(bool identity_valid, uint16_t vid, uint16_t pid,
                          const char *reason);
static constexpr const char *TIMEOUT_HEADER = "FM-1 Timeout";
static constexpr const char *TIMEOUT_STATUS = "Installation timed out";
static constexpr const char *TIMEOUT_GUIDANCE = "See Details for info...";
static constexpr int TIMEOUT_STATUS_Y = 43;
static constexpr int TIMEOUT_GUIDANCE_Y = 67;
static constexpr int DETAILS_TEXT_WIDTH = 216;
static constexpr size_t TIMEOUT_DETAILS_CAPACITY = 320;
void format_timeout_details(const char *firmware_name, char *out, size_t capacity);
static constexpr const char *NO_CHANGES = "No changes made to FM-1.";
static constexpr int PROGRESS_X = 12;
static constexpr int PROGRESS_Y = 90;
static constexpr int PROGRESS_WIDTH = 216;
static constexpr int PROGRESS_HEIGHT = 9;
static constexpr uint8_t ANIMATION_PHASES = 7;
static constexpr uint8_t SCANNER_PHASES = 25;
static constexpr int SCANNER_WIDTH = 40;
static constexpr uint32_t TRANSFER_INACTIVITY_MS = 3000;
static constexpr uint32_t ANIMATION_INTERVAL_MS = 250;
static constexpr uint32_t SCANNER_INTERVAL_MS = 100;
static constexpr uint8_t COMPLETION_HEADLINE_COUNT = 8;
static constexpr int COMPLETION_TEXT_X = 8;
static constexpr int COMPLETION_TEXT_WIDTH = 224;
static constexpr int COMPLETION_HEADLINE_Y = 28;
static constexpr int COMPLETION_LEAD_IN_Y = 53;
static constexpr int COMPLETION_NAME_Y = 71;
static constexpr uint8_t COMPLETION_NAME_MAX_LINES = 2;

enum ProgressMode : uint8_t {
    PROGRESS_INDETERMINATE = 0,
    PROGRESS_MEASURED,
    PROGRESS_WAITING,
};

struct ProgressPresentation {
    const char *title = "Installing Firmware";
    const char *status = "Preparing installation";
    const char *detail = "Please wait";
    ProgressMode mode = PROGRESS_INDETERMINATE;
    uint8_t percent = 0;
    bool show_percent = false;
};

enum ProgressRefresh : uint8_t {
    PROGRESS_REFRESH_NONE = 0,
    PROGRESS_REFRESH_SCREEN,
    PROGRESS_REFRESH_BAR,
    PROGRESS_REFRESH_DETAIL,
    PROGRESS_REFRESH_BAR_AND_DETAIL,
};

struct ProgressState {
    official_legacy_ota::Stage stage = official_legacy_ota::STAGE_DONE;
    uint8_t percent = 0;
    uint8_t animation_phase = 0;
    uint32_t started_ms = 0;
    uint32_t last_advance_ms = 0;
    uint32_t last_animation_ms = 0;
    uint32_t displayed_elapsed_second = 0;
    bool initialized = false;
    bool waiting = false;
};

enum ResultKind : uint8_t {
    RESULT_VERIFIED = 0,
    RESULT_COMPLETED_UNVERIFIED,
    RESULT_FAILED,
};

struct ResultPresentation {
    ResultKind kind = RESULT_FAILED;
    const char *header = "Installation Failed";
    const char *status = "Installation failed";
    const char *explanation = "The installation did not complete.";
};

struct FirmwareWarning {
    bool visible = false;
    const char *headline = nullptr;
    const char *guidance = nullptr;
};

enum WarningEffect : uint8_t {
    WARNING_EFFECT_NONE = 0,
    WARNING_EFFECT_BACK,
    WARNING_EFFECT_CONTINUE,
};

enum ConfirmationEffect : uint8_t {
    CONFIRM_EFFECT_NONE = 0,
    CONFIRM_EFFECT_BACK,
    CONFIRM_EFFECT_DETAILS,
    CONFIRM_EFFECT_ARM,
    CONFIRM_EFFECT_INSTALL,
};

constexpr const char *confirmation_warning(bool armed) {
    return armed ? "Press INSTALL again. Do not unplug." : "Ensure FM-1 is charged.";
}

contextual_ui::Actions confirmation_actions(bool ready);
contextual_ui::Actions warning_actions();
contextual_ui::Actions critical_actions();
contextual_ui::Actions result_actions();
contextual_ui::Actions completion_actions();
ConfirmationEffect confirmation_effect(int key, bool ready, bool armed);
FirmwareWarning jamesos_to_shrub_warning(const char *current_identity,
                                         const char *package_identity);
WarningEffect warning_effect(int key);
ProgressPresentation progress_presentation(official_legacy_ota::Stage stage,
                                           uint8_t measured_percent,
                                           bool waiting = false);
ProgressRefresh observe_progress(ProgressState *state,
                                 official_legacy_ota::Stage stage,
                                 uint8_t measured_percent,
                                 uint32_t now_ms);
ProgressRefresh service_progress(ProgressState *state, uint32_t now_ms);
ResultPresentation result_presentation(official_legacy_ota_transport::Result result,
                                       official_legacy_ota::Failure failure,
                                       bool completion_established);
bool is_completion_result(const ResultPresentation &presentation);
const char *completion_headline(uint8_t index);
uint8_t next_completion_headline(uint8_t index);
void filename_display_name(const char *filename, char *out, size_t capacity);
const char *failure_explanation(official_legacy_ota_transport::Result result,
                                official_legacy_ota::Failure failure);
int measured_progress_width(uint8_t percent);
int indeterminate_progress_x(uint8_t phase);
int scanner_progress_x(uint8_t phase);
uint32_t elapsed_installation_ms(const ProgressState &state, uint32_t now_ms);
void format_elapsed(uint32_t elapsed_ms, char *out, size_t capacity);

}  // namespace installation_ui