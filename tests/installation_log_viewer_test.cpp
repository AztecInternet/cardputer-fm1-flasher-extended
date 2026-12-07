#include "installation_log_viewer.h"

#include <stdio.h>
#include <string.h>

#include "inspector_fonts.h"

namespace {

int passed;
int failed;

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); return false; } } while (0)

bool selection_and_visibility() {
    installation_log_viewer::State state = installation_log_viewer::initial_state(100);
    CHECK(state.selected_line == 0 && state.first_visible_line == 0);
    for (uint32_t expected = 1; expected < 7; ++expected) {
        CHECK(installation_log_viewer::move_normal(&state, 1, 7, 100 + expected));
        CHECK(state.selected_line == expected);
        CHECK(state.first_visible_line == (expected < 4 ? 0 : expected - 3));
        CHECK(state.marquee_started_ms == 100 + expected);
    }
    CHECK(!installation_log_viewer::move_normal(&state, 1, 7, 200));
    CHECK(installation_log_viewer::move_normal(&state, -1, 7, 201));
    CHECK(state.selected_line == 5);
    return true;
}

bool horizontal_scrolling_state() {
    installation_log_viewer::State state = installation_log_viewer::initial_state(500);
    CHECK(installation_log_viewer::marquee_offset(state, 1499, 300, 180) == 0);
    CHECK(installation_log_viewer::marquee_offset(state, 2500, 300, 180) == 24);
    CHECK(installation_log_viewer::marquee_offset(state, 6500, 300, 180) == 120);
    CHECK(installation_log_viewer::marquee_offset(state, 7999, 300, 180) == 120);
    CHECK(installation_log_viewer::marquee_offset(state, 8000, 300, 180) == 0);
    CHECK(installation_log_viewer::marquee_offset(state, 9000, 170, 180) == 0);
    CHECK(installation_log_viewer::move_normal(&state, 1, 3, 9000));
    CHECK(installation_log_viewer::marquee_offset(state, 9000, 300, 180) == 0);
    return true;
}

bool measured_wrapping_and_long_strings() {
    const char *text = "Package SHA-256: 0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    const int width = 90;
    const uint16_t count = installation_log_viewer::wrapped_segment_count(
        inspector_fonts::Barlow15, text, width);
    CHECK(count > 2);
    char segment[192];
    bool saw_hash_tail = false;
    for (uint16_t i = 0; i < count; ++i) {
        CHECK(installation_log_viewer::wrapped_segment_at(
            inspector_fonts::Barlow15, text, width, i, segment, sizeof segment));
        CHECK(ui_type::text_width(inspector_fonts::Barlow15, segment) <= width);
        if (strstr(segment, "abcdef")) saw_hash_tail = true;
    }
    CHECK(saw_hash_tail);
    CHECK(installation_log_viewer::wrapped_segment_count(
              inspector_fonts::Barlow15, "", width) == 1);
    CHECK(installation_log_viewer::wrapped_segment_at(
        inspector_fonts::Barlow15, "", width, 0, segment, sizeof segment));
    CHECK(segment[0] == 0);
    return true;
}

bool wrapped_navigation_and_position_preservation() {
    installation_log_viewer::State state = installation_log_viewer::initial_state(0);
    CHECK(installation_log_viewer::move_normal(&state, 1, 8, 1));
    CHECK(installation_log_viewer::move_normal(&state, 1, 8, 2));
    installation_log_viewer::toggle_mode(&state, 8, 3);
    CHECK(state.mode == installation_log_viewer::MODE_WRAPPED);
    CHECK(state.wrapped_line == 2 && state.wrapped_segment == 0);
    CHECK(installation_log_viewer::move_wrapped(&state, 1, 8, 3));
    CHECK(state.wrapped_line == 2 && state.wrapped_segment == 1);
    CHECK(installation_log_viewer::move_wrapped(&state, 1, 8, 3));
    CHECK(state.wrapped_segment == 2);
    CHECK(installation_log_viewer::move_wrapped(&state, 1, 8, 3));
    CHECK(state.wrapped_line == 3 && state.wrapped_segment == 0);
    CHECK(installation_log_viewer::move_wrapped(&state, -1, 8, 1, 3));
    CHECK(state.wrapped_line == 2 && state.wrapped_segment == 2);
    installation_log_viewer::toggle_mode(&state, 8, 20);
    CHECK(state.mode == installation_log_viewer::MODE_NORMAL);
    CHECK(state.selected_line == 2);
    CHECK(state.marquee_started_ms == 20);
    CHECK(strcmp(installation_log_viewer::actions(state.mode).right, "WRAP") == 0);
    installation_log_viewer::toggle_mode(&state, 8, 21);
    CHECK(strcmp(installation_log_viewer::actions(state.mode).right, "UNWRAP") == 0);
    return true;
}

void run(const char *name, bool (*test)()) {
    if (test()) { ++passed; printf("PASS %s\n", name); }
    else { ++failed; printf("FAIL %s\n", name); }
}

}  // namespace

int main() {
    run("selection and visibility", selection_and_visibility);
    run("horizontal scrolling state", horizontal_scrolling_state);
    run("measured wrapping and long strings", measured_wrapping_and_long_strings);
    run("wrapped navigation and position preservation", wrapped_navigation_and_position_preservation);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}