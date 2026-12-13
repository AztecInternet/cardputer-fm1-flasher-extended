#include "installation_ui.h"

#include <stdio.h>
#include <string.h>
#include <initializer_list>

#include "help_ui.h"
#include "inspector_fonts.h"
namespace {

int passed;
int failed;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return false; } } while (0)

bool confirmation_actions_and_transition_guard() {
    const contextual_ui::Actions ready = installation_ui::confirmation_actions(true);
    CHECK(strcmp(ready.left, "BACK") == 0);
    CHECK(strcmp(ready.center, "DETAILS") == 0);
    CHECK(strcmp(ready.right, "INSTALL") == 0);
    CHECK(installation_ui::confirmation_actions(false).right == nullptr);
    CHECK(installation_ui::confirmation_effect('6', false, false) == installation_ui::CONFIRM_EFFECT_NONE);
    CHECK(installation_ui::confirmation_effect('6', true, false) == installation_ui::CONFIRM_EFFECT_ARM);
    CHECK(installation_ui::confirmation_effect('6', true, true) == installation_ui::CONFIRM_EFFECT_INSTALL);
    CHECK(installation_ui::confirmation_effect('l', true, false) == installation_ui::CONFIRM_EFFECT_NONE);
    CHECK(installation_ui::confirmation_effect('l', true, true) == installation_ui::CONFIRM_EFFECT_INSTALL);
    CHECK(installation_ui::confirmation_effect('5', true, false) == installation_ui::CONFIRM_EFFECT_DETAILS);
    CHECK(installation_ui::confirmation_effect('4', true, false) == installation_ui::CONFIRM_EFFECT_BACK);
    CHECK(installation_ui::critical_actions().left == nullptr);
    CHECK(installation_ui::critical_actions().center == nullptr);
    CHECK(installation_ui::critical_actions().right == nullptr);
    return true;
}

bool jamesos_to_shrub_warning_is_exact_and_advisory() {
    const installation_ui::FirmwareWarning warning =
        installation_ui::jamesos_to_shrub_warning("FM-1_9673539", "FM-1_901");
    CHECK(warning.visible);
    CHECK(strcmp(warning.headline, "Shrub may not install over JamesOS.") == 0);
    CHECK(strcmp(warning.guidance, "Install Felucca first, then install Shrub.") == 0);

    const contextual_ui::Actions actions = installation_ui::warning_actions();
    CHECK(strcmp(actions.left, "BACK") == 0);
    CHECK(actions.center == nullptr);
    CHECK(strcmp(actions.right, "CONTINUE") == 0);
    CHECK(installation_ui::warning_effect('4') == installation_ui::WARNING_EFFECT_BACK);
    CHECK(installation_ui::warning_effect(27) == installation_ui::WARNING_EFFECT_BACK);
    CHECK(installation_ui::warning_effect('6') == installation_ui::WARNING_EFFECT_CONTINUE);
    CHECK(installation_ui::warning_effect('\n') == installation_ui::WARNING_EFFECT_CONTINUE);
    CHECK(installation_ui::warning_effect('5') == installation_ui::WARNING_EFFECT_NONE);
    help_ui::WrappedText wrapped;
    CHECK(help_ui::wrap_text(inspector_fonts::Barlow15, warning.headline,
                             installation_ui::BODY_WIDTH, &wrapped));
    CHECK(wrapped.count > 0 && wrapped.count <= 2);
    CHECK(help_ui::wrap_text(inspector_fonts::Barlow15, warning.guidance,
                             installation_ui::BODY_WIDTH, &wrapped));
    CHECK(wrapped.count > 0 && wrapped.count <= 2);
    return true;
}

bool unrelated_firmware_combinations_have_no_warning() {
    CHECK(!installation_ui::jamesos_to_shrub_warning("FM-1_9673539", "FM-1_722").visible);
    CHECK(!installation_ui::jamesos_to_shrub_warning("FM-1_722", "FM-1_901").visible);
    CHECK(!installation_ui::jamesos_to_shrub_warning("FM-1_9673538", "FM-1_901").visible);
    CHECK(!installation_ui::jamesos_to_shrub_warning("FM-1_9673539", "FM-1_0901").visible);
    CHECK(!installation_ui::jamesos_to_shrub_warning("jamesos.fwsc", "shrub.fwsc").visible);
    CHECK(!installation_ui::jamesos_to_shrub_warning(nullptr, "FM-1_901").visible);
    CHECK(!installation_ui::jamesos_to_shrub_warning("FM-1_9673539", nullptr).visible);
    return true;
}

bool measured_and_indeterminate_progress_mapping() {
    auto progress = installation_ui::progress_presentation(official_legacy_ota::STAGE_APPLICATION, 64);
    CHECK(progress.mode == installation_ui::PROGRESS_MEASURED);
    CHECK(progress.percent == 64);
    CHECK(progress.show_percent);
    CHECK(strstr(progress.status, "Transferring") != nullptr);
    progress = installation_ui::progress_presentation(official_legacy_ota::STAGE_RECONNECT_APPLICATION, 97);
    CHECK(progress.mode == installation_ui::PROGRESS_INDETERMINATE);
    CHECK(progress.percent == 0);
    CHECK(strstr(progress.detail, "restart") != nullptr);
    progress = installation_ui::progress_presentation(official_legacy_ota::STAGE_VERIFY, 99);
    CHECK(progress.mode == installation_ui::PROGRESS_INDETERMINATE);
    CHECK(progress.percent == 0);
    CHECK(installation_ui::measured_progress_width(0) == 0);
    CHECK(installation_ui::measured_progress_width(100) == installation_ui::PROGRESS_WIDTH);
    CHECK(installation_ui::indeterminate_progress_x(0) == installation_ui::PROGRESS_X);
    CHECK(installation_ui::indeterminate_progress_x(installation_ui::ANIMATION_PHASES - 1) + 48 ==
          installation_ui::PROGRESS_X + installation_ui::PROGRESS_WIDTH);
    return true;
}

bool inactivity_is_detected_without_progress_callbacks() {
    installation_ui::ProgressState state;
    CHECK(installation_ui::observe_progress(
              &state, official_legacy_ota::STAGE_APPLICATION, 64, 1000) ==
          installation_ui::PROGRESS_REFRESH_SCREEN);
    CHECK(installation_ui::service_progress(&state, 3999) ==
          installation_ui::PROGRESS_REFRESH_NONE);
    CHECK(!state.waiting);
    CHECK(installation_ui::observe_progress(
              &state, official_legacy_ota::STAGE_APPLICATION, 64, 3999) ==
          installation_ui::PROGRESS_REFRESH_NONE);
    CHECK(installation_ui::service_progress(&state, 4000) ==
          installation_ui::PROGRESS_REFRESH_SCREEN);
    CHECK(state.waiting);
    CHECK(state.percent == 64);
    const auto view = installation_ui::progress_presentation(
        state.stage, state.percent, state.waiting);
    CHECK(view.mode == installation_ui::PROGRESS_WAITING);
    CHECK(view.percent == 64);
    CHECK(!view.show_percent);
    CHECK(strcmp(view.status, "Writing to FM-1") == 0);
    return true;
}

bool writing_timer_and_scanner_are_serviced_periodically() {
    installation_ui::ProgressState state;
    installation_ui::observe_progress(
        &state, official_legacy_ota::STAGE_APPLICATION, 97, 100);
    CHECK(installation_ui::service_progress(&state, 3100) ==
          installation_ui::PROGRESS_REFRESH_SCREEN);
    CHECK(state.animation_phase == 0);
    CHECK(installation_ui::service_progress(&state, 3349) ==
          installation_ui::PROGRESS_REFRESH_BAR);
    CHECK(state.animation_phase == 1);
    CHECK(state.percent == 97);

    char elapsed[24];
    installation_ui::format_elapsed(
        installation_ui::elapsed_installation_ms(state, 72100), elapsed, sizeof elapsed);
    CHECK(strcmp(elapsed, "Elapsed 01:12") == 0);
    CHECK(installation_ui::service_progress(&state, 72100) ==
          installation_ui::PROGRESS_REFRESH_BAR_AND_DETAIL);
    installation_ui::format_elapsed(
        installation_ui::elapsed_installation_ms(state, 73100), elapsed, sizeof elapsed);
    CHECK(strcmp(elapsed, "Elapsed 01:13") == 0);

    const int left = installation_ui::scanner_progress_x(0);
    const int right = installation_ui::scanner_progress_x(
        (installation_ui::SCANNER_PHASES - 1) / 2);
    const int reversing = installation_ui::scanner_progress_x(
        (installation_ui::SCANNER_PHASES - 1) / 2 + 1);
    CHECK(left == installation_ui::PROGRESS_X);
    CHECK(right + installation_ui::SCANNER_WIDTH ==
          installation_ui::PROGRESS_X + installation_ui::PROGRESS_WIDTH);
    CHECK(reversing < right);
    return true;
}

bool measured_progress_resumes_and_stage_transitions_win() {
    installation_ui::ProgressState state;
    installation_ui::observe_progress(
        &state, official_legacy_ota::STAGE_APPLICATION, 70, 0);
    installation_ui::service_progress(&state, installation_ui::TRANSFER_INACTIVITY_MS);
    CHECK(state.waiting);
    CHECK(installation_ui::observe_progress(
              &state, official_legacy_ota::STAGE_APPLICATION, 71, 4000) ==
          installation_ui::PROGRESS_REFRESH_SCREEN);
    CHECK(!state.waiting);
    CHECK(state.percent == 71);
    CHECK(installation_ui::progress_presentation(
              state.stage, state.percent, state.waiting).mode ==
          installation_ui::PROGRESS_MEASURED);

    CHECK(installation_ui::observe_progress(
              &state, official_legacy_ota::STAGE_APPLICATION, 72, 4250) ==
          installation_ui::PROGRESS_REFRESH_BAR);
    CHECK(state.percent == 72);

    CHECK(installation_ui::observe_progress(
              &state, official_legacy_ota::STAGE_RECONNECT_APPLICATION, 99, 4500) ==
          installation_ui::PROGRESS_REFRESH_SCREEN);
    CHECK(!state.waiting);
    CHECK(installation_ui::progress_presentation(
              state.stage, state.percent, state.waiting).mode ==
          installation_ui::PROGRESS_INDETERMINATE);
    CHECK(strcmp(installation_ui::progress_presentation(
                     state.stage, state.percent, state.waiting).status,
                 "Waiting for FM-1") == 0);
    CHECK(installation_ui::service_progress(&state, 4750) ==
          installation_ui::PROGRESS_REFRESH_BAR);
    CHECK(installation_ui::observe_progress(
              &state, official_legacy_ota::STAGE_VERIFY, 99, 5000) ==
          installation_ui::PROGRESS_REFRESH_SCREEN);
    CHECK(strstr(installation_ui::progress_presentation(
                     state.stage, state.percent, state.waiting).status,
                 "Verifying") != nullptr);
    return true;
}

bool result_distinctions_are_evidence_based() {
    auto result = installation_ui::result_presentation(
        official_legacy_ota_transport::RESULT_COMPLETE, official_legacy_ota::FAILURE_NONE, true);
    CHECK(result.kind == installation_ui::RESULT_VERIFIED);
    CHECK(strstr(result.status, "verified") != nullptr);
    CHECK(installation_ui::is_completion_result(result));
    result = installation_ui::result_presentation(
        official_legacy_ota_transport::RESULT_SESSION_FAILED,
        official_legacy_ota::FAILURE_FINAL_VERIFICATION, true);
    CHECK(result.kind == installation_ui::RESULT_COMPLETED_UNVERIFIED);
    CHECK(installation_ui::is_completion_result(result));
    CHECK(strcmp(result.header, "Unable to Verify") == 0);
    CHECK(strstr(result.status, "not verified") != nullptr);
    result = installation_ui::result_presentation(
        official_legacy_ota_transport::RESULT_SESSION_FAILED,
        official_legacy_ota::FAILURE_IDENTITY_TIMEOUT, true);
    CHECK(result.kind == installation_ui::RESULT_COMPLETED_UNVERIFIED);
    CHECK(strcmp(result.header, "Unable to Verify") == 0);
    CHECK(strstr(result.status, "not verified") != nullptr);
    CHECK(strstr(result.explanation, "reconnected") != nullptr);
    CHECK(strstr(result.explanation, "verified") == nullptr);
    result = installation_ui::result_presentation(
        official_legacy_ota_transport::RESULT_SESSION_FAILED,
        official_legacy_ota::FAILURE_IDENTITY_TIMEOUT, false);
    CHECK(result.kind == installation_ui::RESULT_FAILED);
    CHECK(!installation_ui::is_completion_result(result));
    CHECK(strcmp(result.header, "Installation Failed") == 0);
    result = installation_ui::result_presentation(
        official_legacy_ota_transport::RESULT_SESSION_FAILED,
        official_legacy_ota::FAILURE_RECONNECT_TIMEOUT, false);
    CHECK(result.kind == installation_ui::RESULT_FAILED);
    CHECK(strstr(result.explanation, "reconnect") != nullptr);
    result = installation_ui::result_presentation(
        official_legacy_ota_transport::RESULT_INTERRUPTED_ACTIVE_UPDATE,
        official_legacy_ota::FAILURE_NONE, false);
    CHECK(result.kind == installation_ui::RESULT_FAILED);
    CHECK(strstr(result.explanation, "interrupted") != nullptr);
    result = installation_ui::result_presentation(
        official_legacy_ota_transport::RESULT_SESSION_FAILED,
        official_legacy_ota::FAILURE_FINAL_VERIFICATION, false);
    CHECK(result.kind == installation_ui::RESULT_FAILED);
    CHECK(strstr(result.explanation, "complete") != nullptr);
    result = installation_ui::result_presentation(
        official_legacy_ota_transport::RESULT_SESSION_FAILED,
        official_legacy_ota::FAILURE_UNEXPECTED_IDENTITY, true);
    CHECK(result.kind == installation_ui::RESULT_COMPLETED_UNVERIFIED);
    CHECK(strcmp(result.header, "Firmware Mismatch") == 0);
    CHECK(strcmp(result.status, "Installation not verified") == 0);
    CHECK(strcmp(result.explanation,
                 "Transfer complete. Firmware identity differs.") == 0);
    result = installation_ui::result_presentation(
        official_legacy_ota_transport::RESULT_SESSION_FAILED,
        official_legacy_ota::FAILURE_UNEXPECTED_IDENTITY, false);
    CHECK(result.kind == installation_ui::RESULT_FAILED);
    CHECK(strcmp(result.header, "Installation Failed") == 0);
    return true;
}

bool completion_headlines_rotate_and_wrap() {
    static const char *const expected[installation_ui::COMPLETION_HEADLINE_COUNT] = {
        "All finished!", "You're all set!", "Ready to play?", "Happy tweaking!",
        "Let's make music!", "Good to go!", "Make some noise!", "Over to you!",
    };
    uint8_t index = 0;
    for (uint8_t i = 0; i < installation_ui::COMPLETION_HEADLINE_COUNT; ++i) {
        CHECK(strcmp(installation_ui::completion_headline(index), expected[i]) == 0);
        CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18,
                                  installation_ui::completion_headline(index)) <=
              installation_ui::COMPLETION_TEXT_WIDTH);
        index = installation_ui::next_completion_headline(index);
    }
    CHECK(index == 0);
    CHECK(strcmp(installation_ui::completion_headline(8), expected[0]) == 0);
    return true;
}

bool completion_name_fallback_and_geometry_fit() {
    char display_name[96];
    installation_ui::filename_display_name("/fm1/firmware/Guru-600.fwsc",
                                           display_name, sizeof display_name);
    CHECK(strcmp(display_name, "Guru-600") == 0);
    installation_ui::filename_display_name("COMMUNITY.FWSC", display_name,
                                           sizeof display_name);
    CHECK(strcmp(display_name, "COMMUNITY") == 0);
    installation_ui::filename_display_name(nullptr, display_name, sizeof display_name);
    CHECK(strcmp(display_name, "Firmware") == 0);

    const char *long_name =
        "Community Studio Performance Firmware Collection";
    help_ui::WrappedText wrapped;
    CHECK(help_ui::wrap_text(inspector_fonts::Barlow15, long_name,
                             installation_ui::COMPLETION_TEXT_WIDTH, &wrapped));
    CHECK(wrapped.count == 2);
    for (uint8_t i = 0; i < wrapped.count; ++i)
        CHECK(ui_type::text_width(inspector_fonts::Barlow15, wrapped.lines[i]) <=
              installation_ui::COMPLETION_TEXT_WIDTH);
    CHECK(installation_ui::COMPLETION_TEXT_X >= 0);
    CHECK(installation_ui::COMPLETION_TEXT_X + installation_ui::COMPLETION_TEXT_WIDTH <=
          contextual_ui::SCREEN_WIDTH);
    CHECK(installation_ui::COMPLETION_HEADLINE_Y +
              inspector_fonts::BarlowMedium18.line_height <=
          installation_ui::COMPLETION_LEAD_IN_Y);
    CHECK(installation_ui::COMPLETION_LEAD_IN_Y + inspector_fonts::Barlow15.line_height <=
          installation_ui::COMPLETION_NAME_Y);
    CHECK(installation_ui::COMPLETION_NAME_Y +
              installation_ui::COMPLETION_NAME_MAX_LINES *
                  inspector_fonts::Barlow15.line_height <=
          contextual_ui::ACTION_Y);
    const contextual_ui::Actions actions = installation_ui::completion_actions();
    CHECK(actions.left == nullptr && actions.center == nullptr);
    CHECK(strcmp(actions.right, "DONE") == 0);
    return true;
}

bool geometry_typography_and_wrapping_fit() {
    CHECK(installation_ui::PROGRESS_X >= 0);
    CHECK(installation_ui::PROGRESS_X + installation_ui::PROGRESS_WIDTH <= contextual_ui::SCREEN_WIDTH);
    CHECK(installation_ui::PROGRESS_Y + installation_ui::PROGRESS_HEIGHT < contextual_ui::ACTION_Y);
    const contextual_ui::Actions actions = installation_ui::confirmation_actions(true);
    for (const char *label : {actions.left, actions.center, actions.right})
        CHECK(ui_type::text_width(inspector_fonts::Barlow15, label) <= contextual_ui::ACTION_LABEL_MAX_WIDTH);
    const contextual_ui::Actions warning_actions = installation_ui::warning_actions();
    for (const char *label : {warning_actions.left, warning_actions.right})
        CHECK(ui_type::text_width(inspector_fonts::Barlow15, label) <= contextual_ui::ACTION_LABEL_MAX_WIDTH);
    help_ui::WrappedText wrapped;
    CHECK(help_ui::wrap_text(inspector_fonts::Barlow15,
          "Transfer completed, but the reconnected FM-1 did not answer.",
          installation_ui::BODY_WIDTH, &wrapped));
    CHECK(wrapped.count > 0 && wrapped.count <= 2);
    for (uint8_t i = 0; i < wrapped.count; ++i)
        CHECK(ui_type::text_width(inspector_fonts::Barlow15, wrapped.lines[i]) <= installation_ui::BODY_WIDTH);
    CHECK(help_ui::wrap_text(inspector_fonts::Barlow15,
          "Transfer complete. Firmware identity differs.",
          installation_ui::BODY_WIDTH, &wrapped));
    CHECK(wrapped.count > 0 && wrapped.count <= 2);
    for (uint8_t i = 0; i < wrapped.count; ++i)
        CHECK(ui_type::text_width(inspector_fonts::Barlow15, wrapped.lines[i]) <= installation_ui::BODY_WIDTH);
    return true;
}

void run(const char *name, bool (*test)()) {
    if (test()) { ++passed; printf("PASS %s\n", name); }
    else { ++failed; printf("FAIL %s\n", name); }
}

}  // namespace

int main() {
    run("confirmation actions and transition guard", confirmation_actions_and_transition_guard);
    run("JamesOS to Shrub warning is exact and advisory", jamesos_to_shrub_warning_is_exact_and_advisory);
    run("unrelated firmware combinations have no warning", unrelated_firmware_combinations_have_no_warning);
    run("measured and indeterminate progress mapping", measured_and_indeterminate_progress_mapping);
    run("inactivity is detected without progress callbacks", inactivity_is_detected_without_progress_callbacks);
    run("writing timer and scanner are serviced periodically", writing_timer_and_scanner_are_serviced_periodically);
    run("measured progress resumes and stage transitions win", measured_progress_resumes_and_stage_transitions_win);
    run("result distinctions are evidence based", result_distinctions_are_evidence_based);
    run("completion headlines rotate and wrap", completion_headlines_rotate_and_wrap);
    run("completion name fallback and geometry fit", completion_name_fallback_and_geometry_fit);
    run("geometry typography and wrapping fit", geometry_typography_and_wrapping_fit);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}