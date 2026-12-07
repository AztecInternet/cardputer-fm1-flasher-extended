#include "connected_device_ui.h"

#include "inspector_fonts.h"
#include "installation_log_viewer.h"
#include "ui_keys.h"
#include "ui_typography.h"

#include <stdio.h>
#include <string.h>
#include <type_traits>

namespace {

int passed;
int failed;

#define CHECK(condition)                                                                                 \
    do {                                                                                                 \
        if (!(condition)) {                                                                              \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                       \
            return false;                                                                                \
        }                                                                                                \
    } while (0)

template <typename T, typename = void>
struct has_execute : std::false_type {};
template <typename T>
struct has_execute<T, std::void_t<decltype(&T::execute)>> : std::true_type {};

static_assert(!has_execute<connected_device_ui::State>::value,
              "Connected-device UI state cannot execute hardware operations");
static_assert(sizeof(connected_device_ui::State) == 2,
              "Connected-device menu state remains fixed and bounded");

bool entries_and_safety_classification() {
    static const char *const LABELS[] = {
        "Device information", "Flash backup", "Bootloader rescue", "Restart device",
    };
    static const char *const CLASSES[] = {
        "READ ONLY", "SD WRITE", "DANGER", "SESSION",
    };
    for (uint8_t item = 0; item < connected_device_ui::ITEM_COUNT; ++item) {
        CHECK(strcmp(connected_device_ui::label(item), LABELS[item]) == 0);
        CHECK(strcmp(connected_device_ui::classification(item), CLASSES[item]) == 0);
    }
    CHECK(!connected_device_ui::destructive(connected_device_ui::OPERATION_INFORMATION));
    CHECK(!connected_device_ui::destructive(connected_device_ui::OPERATION_BACKUP));
    CHECK(connected_device_ui::destructive(connected_device_ui::OPERATION_RESCUE));
    CHECK(!connected_device_ui::destructive(connected_device_ui::OPERATION_RESTART));
    return true;
}

bool navigation_scrolling_and_bounds() {
    connected_device_ui::State state = connected_device_ui::initial_state();
    CHECK(connected_device_ui::transition(&state, contextual_ui::INPUT_UP) ==
          connected_device_ui::EFFECT_NONE);
    for (uint8_t expected = 1; expected < connected_device_ui::ITEM_COUNT; ++expected) {
        CHECK(connected_device_ui::transition(&state, contextual_ui::INPUT_DOWN) ==
              connected_device_ui::EFFECT_REDRAW);
        CHECK(state.selection == expected);
        CHECK(connected_device_ui::selection_visible(state));
    }
    CHECK(state.first_visible == 1);
    CHECK(connected_device_ui::has_above(state));
    CHECK(!connected_device_ui::has_below(state));
    CHECK(connected_device_ui::transition(&state, contextual_ui::INPUT_DOWN) ==
          connected_device_ui::EFFECT_NONE);
    while (state.selection) {
        CHECK(connected_device_ui::transition(&state, contextual_ui::INPUT_UP) ==
              connected_device_ui::EFFECT_REDRAW);
    }
    CHECK(state.first_visible == 0);
    CHECK(!connected_device_ui::has_above(state));
    CHECK(connected_device_ui::has_below(state));
    return true;
}

bool contextual_actions_and_operation_mapping() {
    CHECK(contextual_ui::map_key('4') == contextual_ui::INPUT_ACTION_LEFT);
    CHECK(contextual_ui::map_key('5') == contextual_ui::INPUT_ACTION_CENTER);
    CHECK(contextual_ui::map_key('6') == contextual_ui::INPUT_ACTION_RIGHT);
    CHECK(contextual_ui::map_key(';') == contextual_ui::INPUT_UP);
    CHECK(contextual_ui::map_key('.') == contextual_ui::INPUT_DOWN);
    CHECK(contextual_ui::map_key(ui_key::UP) == contextual_ui::INPUT_UP);
    CHECK(contextual_ui::map_key(ui_key::DOWN) == contextual_ui::INPUT_DOWN);
    for (uint8_t item = 0; item < connected_device_ui::ITEM_COUNT; ++item) {
        connected_device_ui::State state = connected_device_ui::initial_state(item);
        connected_device_ui::Operation operation = connected_device_ui::OPERATION_NONE;
        CHECK(connected_device_ui::transition(&state, contextual_ui::INPUT_ACTION_RIGHT,
                                              &operation) == connected_device_ui::EFFECT_SELECT);
        CHECK(operation == static_cast<connected_device_ui::Operation>(item));
    }
    return true;
}

bool details_exit_and_active_operation_boundary() {
    connected_device_ui::State state = connected_device_ui::initial_state(2);
    connected_device_ui::Operation operation = connected_device_ui::OPERATION_NONE;
    CHECK(connected_device_ui::transition(&state, contextual_ui::INPUT_ACTION_CENTER,
                                          &operation) == connected_device_ui::EFFECT_DETAILS);
    CHECK(operation == connected_device_ui::OPERATION_NONE);
    CHECK(connected_device_ui::transition(&state, contextual_ui::INPUT_ACTION_LEFT,
                                          &operation, true) == connected_device_ui::EFFECT_NONE);
    CHECK(connected_device_ui::transition(&state, contextual_ui::INPUT_BACK,
                                          &operation, true) == connected_device_ui::EFFECT_NONE);
    CHECK(connected_device_ui::transition(&state, contextual_ui::INPUT_ACTION_LEFT,
                                          &operation, false) == connected_device_ui::EFFECT_EXIT);
    CHECK(operation == connected_device_ui::OPERATION_NONE);
    return true;
}

bool invalid_selection_fails_closed() {
    connected_device_ui::State state;
    state.selection = UINT8_MAX;
    state.first_visible = UINT8_MAX;
    connected_device_ui::Operation operation = connected_device_ui::OPERATION_NONE;
    CHECK(connected_device_ui::transition(&state, contextual_ui::INPUT_NONE, &operation) ==
          connected_device_ui::EFFECT_NONE);
    CHECK(state.selection == 0);
    CHECK(state.first_visible == 0);
    CHECK(operation == connected_device_ui::OPERATION_NONE);
    CHECK(!connected_device_ui::available(connected_device_ui::OPERATION_NONE, true));
    CHECK(!connected_device_ui::available(connected_device_ui::OPERATION_BACKUP, false));
    CHECK(!connected_device_ui::available(connected_device_ui::OPERATION_RESCUE, false));
    CHECK(connected_device_ui::available(connected_device_ui::OPERATION_INFORMATION, false));
    CHECK(connected_device_ui::available(connected_device_ui::OPERATION_RESTART, false));
    return true;
}

bool destructive_confirmation_requires_release_and_second_press() {
    connected_device_ui::ConfirmationState state;
    CHECK(connected_device_ui::confirmation_transition(
              &state, contextual_ui::INPUT_ACTION_RIGHT, true) ==
          connected_device_ui::CONFIRM_REDRAW);
    CHECK(state.armed && state.release_required);
    CHECK(connected_device_ui::confirmation_transition(
              &state, contextual_ui::INPUT_ACTION_RIGHT, true) ==
          connected_device_ui::CONFIRM_NONE);
    CHECK(connected_device_ui::confirmation_transition(
              &state, contextual_ui::INPUT_SELECT, true) ==
          connected_device_ui::CONFIRM_NONE);
    connected_device_ui::confirmation_released(&state);
    CHECK(state.armed && !state.release_required);
    CHECK(connected_device_ui::confirmation_transition(
              &state, contextual_ui::INPUT_ACTION_RIGHT, true) ==
          connected_device_ui::CONFIRM_EXECUTE);
    return true;
}

bool blocked_and_cancelled_confirmation_never_dispatches() {
    connected_device_ui::ConfirmationState state;
    CHECK(connected_device_ui::confirmation_transition(
              &state, contextual_ui::INPUT_ACTION_RIGHT, false) ==
          connected_device_ui::CONFIRM_NONE);
    CHECK(!state.armed);
    CHECK(connected_device_ui::confirmation_transition(
              &state, contextual_ui::INPUT_ACTION_CENTER, true) ==
          connected_device_ui::CONFIRM_DETAILS);
    CHECK(connected_device_ui::confirmation_transition(
              &state, contextual_ui::INPUT_ACTION_RIGHT, true) ==
          connected_device_ui::CONFIRM_REDRAW);
    connected_device_ui::confirmation_released(&state);
    CHECK(connected_device_ui::confirmation_transition(
              &state, contextual_ui::INPUT_ACTION_LEFT, true) ==
          connected_device_ui::CONFIRM_BACK);
    CHECK(!state.armed && !state.release_required);
    return true;
}

bool typography_and_help_are_bounded() {
    CHECK(connected_device_ui::LIST_Y +
              connected_device_ui::VISIBLE_ROWS * connected_device_ui::ROW_HEIGHT +
              (connected_device_ui::VISIBLE_ROWS - 1) * connected_device_ui::ROW_GAP <=
          contextual_ui::ACTION_Y);
    CHECK(connected_device_ui::BODY_Y +
              connected_device_ui::BODY_VISIBLE_LINES *
                  connected_device_ui::BODY_LINE_HEIGHT <=
          contextual_ui::ACTION_Y);
    CHECK(connected_device_ui::BODY_Y +
              connected_device_ui::MESSAGE_VISIBLE_LINES *
                  connected_device_ui::MESSAGE_LINE_HEIGHT <=
          contextual_ui::ACTION_Y);
    for (uint8_t item = 0; item < connected_device_ui::ITEM_COUNT; ++item) {
        const int secondary_width = ui_type::text_width(
            inspector_fonts::Barlow15, connected_device_ui::classification(item), 0);
        const int available_label_width = connected_device_ui::ROW_WIDTH -
                                          connected_device_ui::LABEL_INSET -
                                          secondary_width -
                                          connected_device_ui::SECONDARY_GAP;
        CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18,
                                  connected_device_ui::label(item), 0) <=
              available_label_width);
        CHECK(available_label_width >= connected_device_ui::LABEL_WIDTH);
        const int blocked_width = ui_type::text_width(inspector_fonts::Barlow15,
                                                      "BLOCKED", 0);
        const int blocked_label_width = connected_device_ui::ROW_WIDTH -
                                        connected_device_ui::LABEL_INSET -
                                        blocked_width -
                                        connected_device_ui::SECONDARY_GAP;
        CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18,
                                  connected_device_ui::label(item), 0) <=
              blocked_label_width);
        CHECK(blocked_label_width >= connected_device_ui::LABEL_WIDTH);
        const help_ui::HelpTopic &topic = connected_device_ui::help_topic(item);
        help_ui::WrappedText wrapped;
        CHECK(topic.title && topic.body);
        CHECK(help_ui::wrap_text(inspector_fonts::Barlow15, topic.body,
                                 help_ui::BODY_WIDTH, &wrapped));
        CHECK(wrapped.count > 0 && wrapped.count <= help_ui::MAX_LINES);
    }
    return true;
}

bool measured_body_wrapping_preserves_long_values() {
    static const char LONG_VALUE[] =
        "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    const connected_device_ui::TextBody body = connected_device_ui::text_body(
        "Device identifier", LONG_VALUE,
        "backup-with-an-extremely-long-filename-that-must-remain-readable.fm1backup");
    const uint16_t count = connected_device_ui::wrapped_line_count(
        inspector_fonts::Barlow15, body, 90);
    CHECK(count > connected_device_ui::BODY_VISIBLE_LINES);
    char rebuilt[sizeof LONG_VALUE] = {};
    size_t rebuilt_length = 0;
    bool in_value = false;
    for (uint16_t line_index = 0; line_index < count; ++line_index) {
        char line[connected_device_ui::BODY_LINE_CHARS];
        CHECK(connected_device_ui::wrapped_line_at(
            inspector_fonts::Barlow15, body, 90, line_index, line, sizeof line));
        CHECK(ui_type::text_width(inspector_fonts::Barlow15, line) <= 90);
        if (!in_value && line[0] == '0') in_value = true;
        if (in_value && rebuilt_length < strlen(LONG_VALUE)) {
            const size_t length = strlen(line);
            CHECK(rebuilt_length + length < sizeof rebuilt);
            memcpy(rebuilt + rebuilt_length, line, length);
            rebuilt_length += length;
            rebuilt[rebuilt_length] = 0;
            if (rebuilt_length == strlen(LONG_VALUE)) break;
        }
    }
    CHECK(strcmp(rebuilt, LONG_VALUE) == 0);
    char missing[8];
    CHECK(!connected_device_ui::wrapped_line_at(
        inspector_fonts::Barlow15, body, 90, count, missing, sizeof missing));

    const uint16_t message_count = connected_device_ui::wrapped_line_count(
        inspector_fonts::BarlowMedium18, body, connected_device_ui::BODY_WIDTH);
    CHECK(message_count > connected_device_ui::MESSAGE_VISIBLE_LINES);
    for (uint16_t line_index = 0; line_index < message_count; ++line_index) {
        char line[connected_device_ui::BODY_LINE_CHARS];
        CHECK(connected_device_ui::wrapped_line_at(
            inspector_fonts::BarlowMedium18, body, connected_device_ui::BODY_WIDTH,
            line_index, line, sizeof line));
        CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18, line) <=
              connected_device_ui::BODY_WIDTH);
    }
    return true;
}

bool viewport_boundaries_and_destructive_access_gate() {
    connected_device_ui::TextViewport viewport;
    const uint16_t line_count = connected_device_ui::MESSAGE_VISIBLE_LINES + 3;
    CHECK(connected_device_ui::maximum_scroll(
              line_count, connected_device_ui::MESSAGE_VISIBLE_LINES) == 3);
    CHECK(!connected_device_ui::at_end(
        viewport, line_count, connected_device_ui::MESSAGE_VISIBLE_LINES));
    CHECK(!connected_device_ui::scroll(
        &viewport, -1, line_count, connected_device_ui::MESSAGE_VISIBLE_LINES));

    connected_device_ui::ConfirmationState confirmation;
    CHECK(connected_device_ui::confirmation_transition(
              &confirmation, contextual_ui::INPUT_ACTION_RIGHT,
              connected_device_ui::at_end(
                  viewport, line_count, connected_device_ui::MESSAGE_VISIBLE_LINES)) ==
          connected_device_ui::CONFIRM_NONE);
    CHECK(!confirmation.armed);

    for (uint16_t expected = 1; expected <= 3; ++expected) {
        CHECK(connected_device_ui::scroll(
            &viewport, 1, line_count, connected_device_ui::MESSAGE_VISIBLE_LINES));
        CHECK(viewport.scroll == expected);
    }
    CHECK(!connected_device_ui::scroll(
        &viewport, 1, line_count, connected_device_ui::MESSAGE_VISIBLE_LINES));
    CHECK(connected_device_ui::at_end(
        viewport, line_count, connected_device_ui::MESSAGE_VISIBLE_LINES));
    CHECK(connected_device_ui::confirmation_transition(
              &confirmation, contextual_ui::INPUT_ACTION_RIGHT,
              connected_device_ui::at_end(
                  viewport, line_count, connected_device_ui::MESSAGE_VISIBLE_LINES)) ==
          connected_device_ui::CONFIRM_REDRAW);
    CHECK(confirmation.armed && confirmation.release_required);
    connected_device_ui::confirmation_released(&confirmation);
    CHECK(connected_device_ui::confirmation_transition(
              &confirmation, contextual_ui::INPUT_ACTION_RIGHT, true) ==
          connected_device_ui::CONFIRM_EXECUTE);
    return true;
}

bool selected_entry_marquee_is_bounded() {
    installation_log_viewer::State state = installation_log_viewer::initial_state(100);
    CHECK(installation_log_viewer::marquee_offset(state, 1099, 240, 120) == 0);
    const int moving = installation_log_viewer::marquee_offset(state, 2100, 240, 120);
    CHECK(moving > 0 && moving <= 120);
    CHECK(installation_log_viewer::marquee_offset(state, 2100, 100, 120) == 0);
    return true;
}

bool information_details_are_stable_across_repeated_entry() {
    connected_device_ui::DetailSnapshot information;
    connected_device_ui::DetailSnapshot backup;
    CHECK(connected_device_ui::set_detail(
        &information, connected_device_ui::OPERATION_INFORMATION,
        "Device Information", "VERIFIED",
        "Model: FM-1. Evidence: flash ID, no SMK-37 data",
        "Flash B36014 BoyaMicro BY25Q80",
        "Key 980F Loader 0.11.0",
        "Device ID 0123456789ABCDEF"));

    const connected_device_ui::DetailSnapshot *initial =
        connected_device_ui::detail_for_operation(
            connected_device_ui::OPERATION_INFORMATION, information, backup);
    const connected_device_ui::DetailSnapshot *repeated =
        connected_device_ui::detail_for_operation(
            connected_device_ui::OPERATION_INFORMATION, information, backup);
    CHECK(initial == &information);
    CHECK(repeated == initial);
    CHECK(strcmp(initial->title, repeated->title) == 0);
    CHECK(strcmp(initial->status, repeated->status) == 0);
    CHECK(initial->count == repeated->count);
    for (uint8_t i = 0; i < initial->count; ++i)
        CHECK(strcmp(initial->fields[i], repeated->fields[i]) == 0);

    const connected_device_ui::TextBody body = connected_device_ui::detail_body(*initial);
    const uint16_t line_count = connected_device_ui::wrapped_line_count(
        inspector_fonts::Barlow15, body, 100);
    CHECK(line_count > connected_device_ui::BODY_VISIBLE_LINES);
    connected_device_ui::TextViewport viewport;
    while (connected_device_ui::scroll(&viewport, 1, line_count)) {}
    CHECK(connected_device_ui::at_end(viewport, line_count));
    return true;
}

bool backup_details_replace_help_and_remain_stable() {
    connected_device_ui::DetailSnapshot information;
    connected_device_ui::DetailSnapshot backup;
    CHECK(connected_device_ui::detail_for_operation(
              connected_device_ui::OPERATION_BACKUP, information, backup) == nullptr);

    static const char LONG_PATH[] =
        "/fm1/backup-with-an-extremely-long-unbroken-device-identifier-"
        "0123456789abcdef0123456789abcdef.bin";
    char file[sizeof LONG_PATH + 16];
    snprintf(file, sizeof file, "Saved file: %s", LONG_PATH);
    CHECK(connected_device_ui::set_detail(
        &backup, connected_device_ui::OPERATION_BACKUP,
        "Flash Backup", "COMPLETE",
        "Verified backup saved to SD. Connected flash was not modified.",
        file,
        "OK: CRC32 ABCDEF12 matches the chip. Unit: FM-1"));

    const connected_device_ui::DetailSnapshot *initial =
        connected_device_ui::detail_for_operation(
            connected_device_ui::OPERATION_BACKUP, information, backup);
    const connected_device_ui::DetailSnapshot *repeated =
        connected_device_ui::detail_for_operation(
            connected_device_ui::OPERATION_BACKUP, information, backup);
    CHECK(initial == &backup && repeated == initial);
    CHECK(strstr(initial->fields[1], LONG_PATH) != nullptr);

    const connected_device_ui::TextBody body = connected_device_ui::detail_body(*initial);
    const uint16_t line_count = connected_device_ui::wrapped_line_count(
        inspector_fonts::Barlow15, body, 90);
    CHECK(line_count > connected_device_ui::BODY_VISIBLE_LINES);
    const connected_device_ui::TextBody file_body =
        connected_device_ui::text_body(initial->fields[1]);
    const uint16_t file_lines = connected_device_ui::wrapped_line_count(
        inspector_fonts::Barlow15, file_body, 90);
    char rebuilt[sizeof file] = {};
    size_t rebuilt_length = 0;
    for (uint16_t i = 0; i < file_lines; ++i) {
        char line[connected_device_ui::BODY_LINE_CHARS];
        CHECK(connected_device_ui::wrapped_line_at(
            inspector_fonts::Barlow15, file_body, 90, i, line, sizeof line));
        CHECK(ui_type::text_width(inspector_fonts::Barlow15, line) <= 90);
        const size_t length = strlen(line);
        CHECK(rebuilt_length + length < sizeof rebuilt);
        memcpy(rebuilt + rebuilt_length, line, length);
        rebuilt_length += length;
        rebuilt[rebuilt_length] = 0;
    }
    CHECK(strcmp(rebuilt, file) == 0);
    return true;
}

bool detail_snapshots_fail_closed_on_truncation_or_mismatch() {
    connected_device_ui::DetailSnapshot information;
    connected_device_ui::DetailSnapshot backup;
    char overlong[connected_device_ui::DETAIL_FIELD_CHARS + 8];
    memset(overlong, 'A', sizeof overlong - 1);
    overlong[sizeof overlong - 1] = 0;
    CHECK(!connected_device_ui::set_detail(
        &backup, connected_device_ui::OPERATION_BACKUP,
        "Flash Backup", "FAILED", overlong));
    CHECK(!backup.valid);
    CHECK(connected_device_ui::detail_for_operation(
              connected_device_ui::OPERATION_BACKUP, information, backup) == nullptr);

    CHECK(connected_device_ui::set_detail(
        &information, connected_device_ui::OPERATION_INFORMATION,
        "Device Information", "READ ONLY", "Unknown device"));
    information.operation = connected_device_ui::OPERATION_BACKUP;
    CHECK(connected_device_ui::detail_for_operation(
              connected_device_ui::OPERATION_INFORMATION, information, backup) == nullptr);
    return true;
}

void run(const char *name, bool (*test)()) {
    if (test()) {
        ++passed;
        printf("PASS %s\n", name);
    } else {
        ++failed;
        printf("FAIL %s\n", name);
    }
}

}  // namespace

int main() {
    run("entries and safety classification", entries_and_safety_classification);
    run("navigation scrolling and bounds", navigation_scrolling_and_bounds);
    run("contextual actions and operation mapping", contextual_actions_and_operation_mapping);
    run("details exit and active operation boundary", details_exit_and_active_operation_boundary);
    run("invalid selection fails closed", invalid_selection_fails_closed);
    run("destructive confirmation release guard",
        destructive_confirmation_requires_release_and_second_press);
    run("blocked and cancelled confirmation", blocked_and_cancelled_confirmation_never_dispatches);
    run("typography and help bounded", typography_and_help_are_bounded);
    run("measured body wrapping preserves long values",
        measured_body_wrapping_preserves_long_values);
    run("viewport boundaries and destructive access gate",
        viewport_boundaries_and_destructive_access_gate);
    run("selected entry marquee is bounded", selected_entry_marquee_is_bounded);
    run("information details stable across repeated entry",
        information_details_are_stable_across_repeated_entry);
    run("backup details replace help and remain stable",
        backup_details_replace_help_and_remain_stable);
    run("detail snapshots fail closed",
        detail_snapshots_fail_closed_on_truncation_or_mismatch);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}