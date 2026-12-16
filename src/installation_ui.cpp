#include "installation_ui.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

namespace installation_ui {

PreparationFailurePresentation preparation_failure(bool identity_valid, bool target_check_passed) {
    if (!identity_valid)
        return {"FM-1 Not Found", "FM-1 not detected", "Connect and switch on FM-1."};
    if (!target_check_passed)
        return {"FM-1 Check Failed", "FM-1 check unsuccessful", "Check FM-1 and try again."};
    return {"Cannot Install", "Firmware cannot be installed", "See Details before retrying."};
}

bool connection_timed_out(bool identity_valid, uint16_t vid, uint16_t pid,
                          const char *reason) {
    // midi_identity reports this specific error only while waiting for a USB device.
    static constexpr char prefix[] = "no USB device in ";
    return !identity_valid && vid == 0 && pid == 0 && reason &&
           strncmp(reason, prefix, sizeof prefix - 1) == 0;
}

void format_timeout_details(const char *firmware_name, char *out, size_t capacity) {
    if (!out || capacity == 0) return;
    snprintf(out, capacity,
             "Oops, you didn't connect your FM-1 in time. "
             "%s was saved to your SD but not installed on your FM-1. "
             "You can find it in [Install Firmware -> SD Card]. "
             "Please try the installation again.",
             firmware_name && firmware_name[0] ? firmware_name : "The firmware");
}

contextual_ui::Actions confirmation_actions(bool ready) {
    return {"BACK", "DETAILS", ready ? "INSTALL" : nullptr};
}

contextual_ui::Actions warning_actions() { return {"BACK", nullptr, "CONTINUE"}; }

contextual_ui::Actions critical_actions() { return {}; }

contextual_ui::Actions result_actions() { return {nullptr, "DETAILS", "DONE"}; }

contextual_ui::Actions completion_actions() { return {nullptr, nullptr, "DONE"}; }

ConfirmationEffect confirmation_effect(int key, bool ready, bool armed) {
    const contextual_ui::Input input = contextual_ui::map_key(key);
    if (input == contextual_ui::INPUT_ACTION_LEFT || input == contextual_ui::INPUT_BACK)
        return CONFIRM_EFFECT_BACK;
    if (input == contextual_ui::INPUT_ACTION_CENTER) return CONFIRM_EFFECT_DETAILS;
    if (!ready) return CONFIRM_EFFECT_NONE;
    if (input == contextual_ui::INPUT_ACTION_RIGHT || input == contextual_ui::INPUT_SELECT)
        return armed ? CONFIRM_EFFECT_INSTALL : CONFIRM_EFFECT_ARM;
    // Preserve the historical lock key as a compatibility alias after arming.
    if (armed && key == 'l') return CONFIRM_EFFECT_INSTALL;
    return CONFIRM_EFFECT_NONE;
}

FirmwareWarning jamesos_to_shrub_warning(const char *current_identity,
                                         const char *package_identity) {
    FirmwareWarning warning;
    if (!current_identity || !package_identity ||
        strcmp(current_identity, "FM-1_9673539") != 0 ||
        strcmp(package_identity, "FM-1_901") != 0)
        return warning;
    warning.visible = true;
    warning.headline = "Shrub may not install over JamesOS.";
    warning.guidance = "Install Felucca first, then install Shrub.";
    return warning;
}

WarningEffect warning_effect(int key) {
    const contextual_ui::Input input = contextual_ui::map_key(key);
    if (input == contextual_ui::INPUT_ACTION_LEFT || input == contextual_ui::INPUT_BACK)
        return WARNING_EFFECT_BACK;
    if (input == contextual_ui::INPUT_ACTION_RIGHT || input == contextual_ui::INPUT_SELECT)
        return WARNING_EFFECT_CONTINUE;
    return WARNING_EFFECT_NONE;
}

namespace {

static const char *const COMPLETION_HEADLINES[COMPLETION_HEADLINE_COUNT] = {
    "All finished!",
    "You're all set!",
    "Ready to play?",
    "Happy tweaking!",
    "Let's make music!",
    "Good to go!",
    "Make some noise!",
    "Over to you!",
};

bool measured_stage(official_legacy_ota::Stage stage) {
    return stage == official_legacy_ota::STAGE_LOADER ||
           stage == official_legacy_ota::STAGE_APPLICATION;
}

bool interval_elapsed(uint32_t now_ms, uint32_t then_ms, uint32_t interval_ms) {
    return static_cast<uint32_t>(now_ms - then_ms) >= interval_ms;
}

}  // namespace

bool is_completion_result(const ResultPresentation &presentation) {
    return presentation.kind == RESULT_VERIFIED ||
           presentation.kind == RESULT_COMPLETED_UNVERIFIED;
}

const char *completion_headline(uint8_t index) {
    return COMPLETION_HEADLINES[index % COMPLETION_HEADLINE_COUNT];
}

uint8_t next_completion_headline(uint8_t index) {
    return static_cast<uint8_t>((index + 1) % COMPLETION_HEADLINE_COUNT);
}

void filename_display_name(const char *filename, char *out, size_t capacity) {
    if (!out || capacity == 0) return;
    out[0] = 0;
    if (!filename || !filename[0]) {
        snprintf(out, capacity, "%s", "Firmware");
        return;
    }
    const char *base = strrchr(filename, '/');
    base = base ? base + 1 : filename;
    snprintf(out, capacity, "%s", base[0] ? base : "Firmware");
    char *extension = strrchr(out, '.');
    if (extension && extension != out && strcasecmp(extension, ".fwsc") == 0)
        *extension = 0;
    if (!out[0]) snprintf(out, capacity, "%s", "Firmware");
}

ProgressPresentation progress_presentation(official_legacy_ota::Stage stage,
                                           uint8_t measured_percent,
                                           bool waiting) {
    ProgressPresentation view;
    switch (stage) {
        case official_legacy_ota::STAGE_IDENTIFY:
            view.status = "Connecting to FM-1";
            view.detail = "Checking your FM-1";
            break;
        case official_legacy_ota::STAGE_AUTHORIZE:
            view.status = "Preparing installation";
            view.detail = "Checking FM-1 update mode";
            break;
        case official_legacy_ota::STAGE_LOADER:
            view.status = "Preparing FM-1";
            view.detail = "Sending data to FM-1";
            view.mode = PROGRESS_MEASURED;
            view.percent = measured_percent > 99 ? 99 : measured_percent;
            view.show_percent = true;
            break;
        case official_legacy_ota::STAGE_RECONNECT_LOADER:
            view.status = "Waiting for FM-1";
            view.detail = "Waiting for FM-1 to reconnect";
            break;
        case official_legacy_ota::STAGE_APPLICATION:
            view.status = "Sending firmware";
            view.detail = "Sending data to FM-1";
            view.mode = PROGRESS_MEASURED;
            view.percent = measured_percent > 99 ? 99 : measured_percent;
            view.show_percent = true;
            break;
        case official_legacy_ota::STAGE_RECONNECT_APPLICATION:
            view.status = "Waiting for FM-1";
            view.detail = "FM-1 is restarting";
            break;
        case official_legacy_ota::STAGE_VERIFY:
            view.status = "Verifying installation";
            view.detail = "Checking installed firmware";
            break;
        case official_legacy_ota::STAGE_DONE:
            view.status = "Installation verified";
            view.detail = "FM-1 verification complete";
            view.mode = PROGRESS_MEASURED;
            view.percent = 100;
            view.show_percent = true;
            break;
        default:
            break;
    }
    if (waiting && measured_stage(stage)) {
        view.status = "Writing to FM-1";
        view.detail = "Installing firmware";
        view.mode = PROGRESS_WAITING;
        view.percent = measured_percent > 99 ? 99 : measured_percent;
        view.show_percent = false;
    }
    return view;
}

ProgressRefresh observe_progress(ProgressState *state,
                                 official_legacy_ota::Stage stage,
                                 uint8_t measured_percent,
                                 uint32_t now_ms) {
    if (!state) return PROGRESS_REFRESH_NONE;
    if (measured_percent > 100) measured_percent = 100;
    const bool stage_changed = !state->initialized || state->stage != stage;
    const bool advanced = !stage_changed && measured_stage(stage) &&
                          measured_percent > state->percent;
    const bool resumed = state->waiting && (stage_changed || advanced);

    if (!state->initialized) state->started_ms = now_ms;
    state->initialized = true;
    state->stage = stage;
    state->percent = measured_percent;
    if (stage_changed || advanced) state->last_advance_ms = now_ms;
    if (stage_changed || resumed) {
        state->waiting = false;
        state->animation_phase = 0;
        state->last_animation_ms = now_ms;
        return PROGRESS_REFRESH_SCREEN;
    }
    return advanced ? PROGRESS_REFRESH_BAR : PROGRESS_REFRESH_NONE;
}

ProgressRefresh service_progress(ProgressState *state, uint32_t now_ms) {
    if (!state || !state->initialized) return PROGRESS_REFRESH_NONE;
    if (measured_stage(state->stage) && !state->waiting &&
        interval_elapsed(now_ms, state->last_advance_ms, TRANSFER_INACTIVITY_MS)) {
        state->waiting = true;
        state->animation_phase = 0;
        state->last_animation_ms = now_ms;
        state->displayed_elapsed_second = elapsed_installation_ms(*state, now_ms) / 1000;
        return PROGRESS_REFRESH_SCREEN;
    }
    const ProgressPresentation view =
        progress_presentation(state->stage, state->percent, state->waiting);
    const uint32_t animation_interval = view.mode == PROGRESS_WAITING
                                            ? SCANNER_INTERVAL_MS
                                            : ANIMATION_INTERVAL_MS;
    const bool animate = view.mode != PROGRESS_MEASURED &&
                         interval_elapsed(now_ms, state->last_animation_ms,
                                          animation_interval);
    bool detail_changed = false;
    if (view.mode == PROGRESS_WAITING) {
        const uint32_t elapsed_second = elapsed_installation_ms(*state, now_ms) / 1000;
        detail_changed = elapsed_second != state->displayed_elapsed_second;
        if (detail_changed) state->displayed_elapsed_second = elapsed_second;
    }
    if (animate) {
        state->last_animation_ms = now_ms;
        const uint8_t phases = view.mode == PROGRESS_WAITING
                                   ? SCANNER_PHASES : ANIMATION_PHASES;
        state->animation_phase = (state->animation_phase + 1) % phases;
        return detail_changed ? PROGRESS_REFRESH_BAR_AND_DETAIL
                              : PROGRESS_REFRESH_BAR;
    }
    if (detail_changed) return PROGRESS_REFRESH_DETAIL;
    return PROGRESS_REFRESH_NONE;
}

const char *failure_explanation(official_legacy_ota_transport::Result result,
                                official_legacy_ota::Failure failure) {
    if (failure == official_legacy_ota::FAILURE_FINAL_VERIFICATION)
        return "Firmware responded, but final verification was unsuccessful.";
    switch (failure) {
        case official_legacy_ota::FAILURE_IDENTITY_TIMEOUT:
            return "The FM-1 did not answer the identity check in time.";
        case official_legacy_ota::FAILURE_IDENTITY_CHANGED:
            return "The connected device changed before installation began.";
        case official_legacy_ota::FAILURE_CAPABILITY_CHANGED:
            return "The FM-1 updater state changed before installation began.";
        case official_legacy_ota::FAILURE_AUTHORIZATION_REFUSED:
            return "The FM-1 refused the installation authorisation.";
        case official_legacy_ota::FAILURE_UNEXPECTED_IDENTITY:
        case official_legacy_ota::FAILURE_RECONNECT_IDENTITY:
            return "The reconnected device did not match the expected FM-1 stage.";
        case official_legacy_ota::FAILURE_UNEXPECTED_DISCONNECT:
            return "The USB connection was lost at an unsafe installation stage.";
        case official_legacy_ota::FAILURE_RECONNECT_TIMEOUT:
            return "The FM-1 did not reconnect before the safe timeout.";
        case official_legacy_ota::FAILURE_TRANSFER_TIMEOUT:
            return "The FM-1 stopped requesting package data.";
        case official_legacy_ota::FAILURE_REQUEST_LENGTH:
        case official_legacy_ota::FAILURE_REQUEST_RANGE:
        case official_legacy_ota::FAILURE_STAGE_MISMATCH:
            return "The FM-1 requested data that was not valid for this installation stage.";
        case official_legacy_ota::FAILURE_PACKAGE_READ:
            return "The validated firmware file changed or could not be read.";
        default:
            break;
    }
    switch (result) {
        case official_legacy_ota_transport::RESULT_CANCELLED_BEFORE_ACTIVATION:
            return "Installation was cancelled before firmware activation.";
        case official_legacy_ota_transport::RESULT_INTERRUPTED_ACTIVE_UPDATE:
            return "The installation was interrupted after activation.";
        case official_legacy_ota_transport::RESULT_TIMED_OUT:
            return "The USB-MIDI operation timed out.";
        case official_legacy_ota_transport::RESULT_DISCONNECTED:
            return "The FM-1 disconnected unexpectedly.";
        case official_legacy_ota_transport::RESULT_MALFORMED:
            return "Invalid USB-MIDI installation data was received.";
        case official_legacy_ota_transport::RESULT_IO_FAILED:
            return "The USB-MIDI connection failed.";
        default:
            return "The installation did not complete.";
    }
}

ResultPresentation result_presentation(official_legacy_ota_transport::Result result,
                                       official_legacy_ota::Failure failure,
                                       bool completion_established) {
    if (result == official_legacy_ota_transport::RESULT_COMPLETE) {
        return {RESULT_VERIFIED, "Installation Complete", "Installation verified",
                "The FM-1 reconnected and passed final verification."};
    }
    if (completion_established &&
        result == official_legacy_ota_transport::RESULT_SESSION_FAILED &&
        (failure == official_legacy_ota::FAILURE_FINAL_VERIFICATION ||
         failure == official_legacy_ota::FAILURE_IDENTITY_TIMEOUT ||
         failure == official_legacy_ota::FAILURE_UNEXPECTED_IDENTITY)) {
        if (failure == official_legacy_ota::FAILURE_UNEXPECTED_IDENTITY) {
            return {RESULT_COMPLETED_UNVERIFIED, "Firmware Mismatch",
                    "Installation not verified",
                    "Transfer complete. Firmware identity differs."};
        }
        const char *explanation = failure == official_legacy_ota::FAILURE_IDENTITY_TIMEOUT
                                      ? "Transfer completed, but the reconnected FM-1 did not answer."
                                      : failure_explanation(result, failure);
        return {RESULT_COMPLETED_UNVERIFIED, "Unable to Verify",
                "Installation not verified", explanation};
    }
    if (failure == official_legacy_ota::FAILURE_FINAL_VERIFICATION) {
        return {RESULT_FAILED, "Installation Failed", "Installation failed",
                "The installation could not be verified as complete."};
    }
    return {RESULT_FAILED, "Installation Failed", "Installation failed",
            failure_explanation(result, failure)};
}

int measured_progress_width(uint8_t percent) {
    if (percent > 100) percent = 100;
    return static_cast<int>(percent) * PROGRESS_WIDTH / 100;
}

int indeterminate_progress_x(uint8_t phase) {
    static constexpr int SEGMENT_WIDTH = 48;
    const int travel = PROGRESS_WIDTH - SEGMENT_WIDTH;
    phase %= ANIMATION_PHASES;
    return PROGRESS_X + travel * phase / (ANIMATION_PHASES - 1);
}

int scanner_progress_x(uint8_t phase) {
    const int travel = PROGRESS_WIDTH - SCANNER_WIDTH;
    phase %= SCANNER_PHASES;
    const uint8_t half = (SCANNER_PHASES - 1) / 2;
    const uint8_t position = phase <= half ? phase : SCANNER_PHASES - 1 - phase;
    return PROGRESS_X + travel * position / half;
}

uint32_t elapsed_installation_ms(const ProgressState &state, uint32_t now_ms) {
    return state.initialized ? static_cast<uint32_t>(now_ms - state.started_ms) : 0;
}

void format_elapsed(uint32_t elapsed_ms, char *out, size_t capacity) {
    if (!out || capacity == 0) return;
    const uint32_t total_seconds = elapsed_ms / 1000;
    const uint32_t minutes = total_seconds / 60;
    const uint32_t seconds = total_seconds % 60;
    snprintf(out, capacity, "Elapsed %02lu:%02lu",
             static_cast<unsigned long>(minutes),
             static_cast<unsigned long>(seconds));
}

}  // namespace installation_ui