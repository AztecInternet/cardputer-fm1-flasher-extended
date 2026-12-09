#include "backup_recovery_ui.h"

#include <stdio.h>
#include <string.h>
#include <initializer_list>
#include <string>

#include "inspector_fonts.h"
#include "ui_typography.h"

namespace {

int passed;
int failed;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return false; } } while (0)

bool progress_is_measured_and_truthful() {
    auto view = backup_recovery_ui::progress_presentation(
        backup_recovery_ui::OPERATION_FLASH_BACKUP,
        backup_recovery_ui::STAGE_READING_AND_SAVING_BACKUP, 512, 1024);
    CHECK(view.measured);
    CHECK(view.percent == 50);
    CHECK(strstr(view.status, "Reading") != nullptr);
    CHECK(strstr(view.detail, "Saving") != nullptr);
    view = backup_recovery_ui::progress_presentation(
        backup_recovery_ui::OPERATION_RESCUE_BACKUP,
        backup_recovery_ui::STAGE_VERIFYING_BACKUP, 1024, 1024);
    CHECK(view.percent == 100);
    CHECK(strstr(view.status, "Verifying") != nullptr);
    CHECK(strstr(view.detail, "SD") != nullptr);
    view = backup_recovery_ui::progress_presentation(
        backup_recovery_ui::OPERATION_GUIDED_RESCUE,
        backup_recovery_ui::STAGE_PREPARING_RECOVERY, 32, 255);
    CHECK(strstr(view.status, "Preparing") != nullptr);
    CHECK(strstr(view.detail, "sectors") != nullptr);
    view = backup_recovery_ui::progress_presentation(
        backup_recovery_ui::OPERATION_ADVANCED_RESCUE,
        backup_recovery_ui::STAGE_ERASING_WRITING_VERIFYING, 3, 7);
    CHECK(strstr(view.detail, "Erase") != nullptr);
    CHECK(strstr(view.detail, "verify") != nullptr);
    return true;
}

bool progress_bounds_and_cancellation_availability() {
    CHECK(backup_recovery_ui::measured_percent(0, 0) == 0);
    CHECK(backup_recovery_ui::measured_percent(1, 3) == 33);
    CHECK(backup_recovery_ui::measured_percent(4, 3) == 100);
    const auto view = backup_recovery_ui::progress_presentation(
        backup_recovery_ui::OPERATION_RAW_INSTALL,
        backup_recovery_ui::STAGE_ERASING_WRITING_VERIFYING, 1, 2);
    CHECK(!view.cancellable);
    const contextual_ui::Actions actions = backup_recovery_ui::progress_actions(view);
    CHECK(actions.left == nullptr && actions.center == nullptr && actions.right == nullptr);
    return true;
}

bool completion_requires_deliberate_acknowledgement() {
    const auto result = backup_recovery_ui::result_presentation(
        backup_recovery_ui::OPERATION_FLASH_BACKUP,
        backup_recovery_ui::OUTCOME_SUCCESS, true, true, false);
    CHECK(strcmp(result.status, "DONE") == 0);
    CHECK(strstr(result.verification, "passed") != nullptr);
    CHECK(backup_recovery_ui::result_effect(0, result) == backup_recovery_ui::RESULT_EFFECT_NONE);
    CHECK(backup_recovery_ui::result_effect('4', result) == backup_recovery_ui::RESULT_EFFECT_NONE);
    CHECK(backup_recovery_ui::result_effect('5', result) == backup_recovery_ui::RESULT_EFFECT_DETAILS);
    CHECK(backup_recovery_ui::result_effect('6', result) == backup_recovery_ui::RESULT_EFFECT_ACKNOWLEDGE);
    CHECK(backup_recovery_ui::result_effect('\n', result) == backup_recovery_ui::RESULT_EFFECT_ACKNOWLEDGE);
    const contextual_ui::Actions actions = backup_recovery_ui::result_actions(result);
    CHECK(actions.left == nullptr);
    CHECK(strcmp(actions.center, "DETAILS") == 0);
    CHECK(strcmp(actions.right, "DONE") == 0);
    return true;
}

bool outcomes_remain_distinct() {
    using namespace backup_recovery_ui;
    CHECK(strcmp(result_presentation(OPERATION_GUIDED_RESCUE, OUTCOME_CANCELLED,
                                     true, false, false).status, "CANCELLED") == 0);
    CHECK(strcmp(result_presentation(OPERATION_RESCUE_BACKUP, OUTCOME_BACKUP_FAILED,
                                     false, false, false).status, "BACKUP FAIL") == 0);
    CHECK(strcmp(result_presentation(OPERATION_ADVANCED_RESCUE, OUTCOME_RECOVERY_FAILED,
                                     true, false, false).status, "FAILED") == 0);
    CHECK(strcmp(result_presentation(OPERATION_ADVANCED_RESCUE, OUTCOME_VERIFICATION_FAILED,
                                     true, false, false).status, "VERIFY FAILED") == 0);
    CHECK(recovery_failure_outcome("final check: protected area changed") == OUTCOME_VERIFICATION_FAILED);
    CHECK(recovery_failure_outcome("0x00000-0x00FFF reads back CRC 1, not 2") == OUTCOME_VERIFICATION_FAILED);
    CHECK(recovery_failure_outcome("USB transfer failed") == OUTCOME_RECOVERY_FAILED);
    return true;
}

bool continuation_and_geometry_fit() {
    const auto result = backup_recovery_ui::result_presentation(
        backup_recovery_ui::OPERATION_RAW_INSTALL_BACKUP,
        backup_recovery_ui::OUTCOME_SUCCESS, true, true, false, true, true);
    CHECK(strcmp(result.acknowledge_label, "CONTINUE") == 0);
    CHECK(backup_recovery_ui::PROGRESS_X >= 0);
    CHECK(backup_recovery_ui::PROGRESS_X + backup_recovery_ui::PROGRESS_WIDTH <= contextual_ui::SCREEN_WIDTH);
    CHECK(backup_recovery_ui::PROGRESS_Y + backup_recovery_ui::PROGRESS_HEIGHT < contextual_ui::ACTION_Y);
    for (const char *label : {"DETAILS", "CONTINUE", "DONE"})
        CHECK(ui_type::text_width(inspector_fonts::Barlow15, label) <= contextual_ui::ACTION_LABEL_MAX_WIDTH);
    return true;
}

bool all_fixed_presentations_fit_measured_regions() {
    using namespace backup_recovery_ui;
    const Operation operations[] = {
        OPERATION_FLASH_BACKUP, OPERATION_RAW_INSTALL_BACKUP, OPERATION_RESCUE_BACKUP,
        OPERATION_GUIDED_RESCUE, OPERATION_ADVANCED_RESCUE, OPERATION_RAW_INSTALL,
    };
    const Stage stages[] = {
        STAGE_READING_AND_SAVING_BACKUP, STAGE_VERIFYING_BACKUP,
        STAGE_PREPARING_RECOVERY, STAGE_ERASING_WRITING_VERIFYING,
        STAGE_RESTARTING_DEVICE,
    };
    const Outcome outcomes[] = {
        OUTCOME_SUCCESS, OUTCOME_CANCELLED, OUTCOME_BACKUP_FAILED,
        OUTCOME_RECOVERY_FAILED, OUTCOME_VERIFICATION_FAILED, OUTCOME_BLOCKED,
        OUTCOME_NO_CHANGE, OUTCOME_RESTART_FAILED,
    };
    for (Operation operation : operations) {
        for (Stage stage : stages) {
            const auto progress = progress_presentation(operation, stage, 1, 2);
            CHECK(ui_type::text_width(inspector_fonts::Barlow18, progress.title) <=
                  header_title_width(inspector_fonts::Barlow15, "WORKING"));
            CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18, progress.status) <=
                  RESULT_BODY_WIDTH);
            CHECK(ui_type::text_width(inspector_fonts::Barlow15, progress.detail) <=
                  RESULT_BODY_WIDTH);
        }
        for (Outcome outcome : outcomes) {
            const auto result = result_presentation(operation, outcome, true, true, true);
            CHECK(ui_type::text_width(inspector_fonts::Barlow18, result.header) <=
                  header_title_width(inspector_fonts::Barlow15, result.status));
            for (const char *line : {result.summary, result.verification, result.next_action})
                CHECK(ui_type::text_width(inspector_fonts::Barlow15, line) <= RESULT_BODY_WIDTH);
            const contextual_ui::Actions actions = result_actions(result);
            for (const char *label : {actions.left, actions.center, actions.right}) {
                if (label) CHECK(ui_type::text_width(inspector_fonts::Barlow15, label) <=
                                 contextual_ui::ACTION_LABEL_MAX_WIDTH);
            }
        }
    }
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, "LOW BATTERY - DO NOT DISCONNECT") <=
          RESULT_BODY_WIDTH);
    return true;
}

bool details_wrap_long_paths_and_unbroken_strings_losslessly() {
    using namespace backup_recovery_ui;
    const char *path = "/fm1/backups/performer-stage-rig/backup-very-long-name-011.bin";
    const char *error = "USBTRANSFERFAILEDWITHOUTANYBREAKCHARACTERS0123456789ABCDEF";
    const auto result = result_presentation(
        OPERATION_RAW_INSTALL, OUTCOME_RESTART_FAILED, true, true, false);
    const DetailsText text = details_text(result, path, error, "Final diagnostic text.");
    CHECK(text.count >= 6);
    const uint16_t count = details_line_count(inspector_fonts::Barlow15, text);
    CHECK(count > DETAILS_VISIBLE_LINES);
    std::string rebuilt;
    for (uint16_t line = 0; line < count; ++line) {
        char output[DETAILS_LINE_CHARS];
        CHECK(details_line_at(inspector_fonts::Barlow15, text, line, output, sizeof output));
        CHECK(ui_type::text_width(inspector_fonts::Barlow15, output) <= DETAILS_BODY_WIDTH);
        rebuilt += output;
    }
    CHECK(rebuilt.find(path) != std::string::npos);
    CHECK(rebuilt.find(error) != std::string::npos);
    CHECK(rebuilt.find("Final diagnostic text.") != std::string::npos);
    return true;
}

bool details_scrolling_and_back_boundaries() {
    using namespace backup_recovery_ui;
    DetailsViewport viewport;
    CHECK(details_maximum_scroll(3) == 0);
    CHECK(!scroll_details(&viewport, -1, 10));
    for (uint16_t i = 0; i < details_maximum_scroll(10); ++i)
        CHECK(scroll_details(&viewport, 1, 10));
    CHECK(viewport.scroll == details_maximum_scroll(10));
    CHECK(!scroll_details(&viewport, 1, 10));
    CHECK(scroll_details(&viewport, -1, 10));
    CHECK(details_back_requested('4'));
    CHECK(details_back_requested(27));
    CHECK(!details_back_requested('6'));
    return true;
}

void run(const char *name, bool (*test)()) {
    if (test()) { ++passed; printf("PASS %s\n", name); }
    else { ++failed; printf("FAIL %s\n", name); }
}

}  // namespace

int main() {
    run("progress is measured and truthful", progress_is_measured_and_truthful);
    run("progress bounds and cancellation availability", progress_bounds_and_cancellation_availability);
    run("completion requires deliberate acknowledgement", completion_requires_deliberate_acknowledgement);
    run("outcomes remain distinct", outcomes_remain_distinct);
    run("continuation and geometry fit", continuation_and_geometry_fit);
    run("all fixed presentations fit measured regions", all_fixed_presentations_fit_measured_regions);
    run("details wrap long paths and strings losslessly", details_wrap_long_paths_and_unbroken_strings_losslessly);
    run("details scrolling and back boundaries", details_scrolling_and_back_boundaries);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}