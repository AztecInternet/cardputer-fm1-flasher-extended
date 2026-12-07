#include "battery_policy.h"
#include "battery_ui.h"

#include <stdio.h>
#include <string.h>

namespace {

int passed;
int failed;

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return false; } } while (0)

bool colour_threshold_boundaries() {
    CHECK(battery_ui::COLOR_OUTLINE == battery_ui::rgb565(0xC5, 0xED, 0xE2));
    CHECK(battery_ui::COLOR_GREEN == battery_ui::rgb565(0x4A, 0xDE, 0x80));
    CHECK(battery_ui::COLOR_YELLOW == battery_ui::rgb565(0xFA, 0xCC, 0x15));
    CHECK(battery_ui::COLOR_RED == battery_ui::rgb565(0xFF, 0x45, 0x45));
    CHECK(battery_ui::fill_color(100) == battery_ui::COLOR_GREEN);
    CHECK(battery_ui::fill_color(51) == battery_ui::COLOR_GREEN);
    CHECK(battery_ui::fill_color(50) == battery_ui::COLOR_YELLOW);
    CHECK(battery_ui::fill_color(26) == battery_ui::COLOR_YELLOW);
    CHECK(battery_ui::fill_color(25) == battery_ui::COLOR_RED);
    CHECK(battery_ui::fill_color(0) == battery_ui::COLOR_RED);
    return true;
}

bool fill_is_proportional_and_low_charge_visible() {
    CHECK(battery_ui::proportional_fill_width(0) == 0);
    CHECK(battery_ui::proportional_fill_width(25) == 7);
    CHECK(battery_ui::proportional_fill_width(50) == 13);
    CHECK(battery_ui::proportional_fill_width(100) == battery_ui::INTERIOR.width);
    CHECK(battery_ui::proportional_fill_width(1) == 1);
    return true;
}

bool unknown_is_explicit_and_never_zero() {
    const battery_policy::Reading unknown;
    const battery_ui::Visual state = battery_ui::visual(unknown);
    CHECK(!state.known);
    CHECK(state.fill_width == 0);
    char text[8];
    CHECK(battery_ui::format_percentage(unknown, text, sizeof text));
    CHECK(strcmp(text, "--%") == 0);
    CHECK(strcmp(text, "0%") != 0);
    return true;
}

bool charging_marker_stays_inside_header_and_gauge() {
    const battery_policy::Reading charging = battery_policy::from_percentage(42, true, true);
    const battery_ui::Visual state = battery_ui::visual(charging);
    CHECK(state.charging);
    CHECK(battery_ui::CHARGING_MARKER.y >= 0);
    CHECK(battery_ui::CHARGING_MARKER.y + battery_ui::CHARGING_MARKER.height <= 24);
    CHECK(battery_ui::CHARGING_MARKER.x >= battery_ui::BODY.x);
    CHECK(battery_ui::CHARGING_MARKER.x + battery_ui::CHARGING_MARKER.width <=
          battery_ui::BODY.x + battery_ui::BODY.width);
    CHECK(battery_ui::PERCENT_RIGHT < battery_ui::BODY.x);
    CHECK(battery_ui::REGION_X < battery_ui::PERCENT_RIGHT);
    CHECK(battery_ui::TERMINAL.x + battery_ui::TERMINAL.width <= 240);
    return true;
}

bool visual_redesign_does_not_change_safety_policy() {
    CHECK(battery_policy::level(battery_policy::from_percentage(26)) ==
          battery_policy::LEVEL_NORMAL);
    CHECK(battery_policy::level(battery_policy::from_percentage(25)) ==
          battery_policy::LEVEL_LOW);
    CHECK(battery_policy::start_decision(battery_policy::from_percentage(11), false) ==
          battery_policy::START_ACKNOWLEDGEMENT_REQUIRED);
    CHECK(battery_policy::start_decision(battery_policy::from_percentage(10), true) ==
          battery_policy::START_BLOCKED);
    return true;
}

void run(const char *name, bool (*test)()) {
    if (test()) { ++passed; printf("PASS %s\n", name); }
    else { ++failed; printf("FAIL %s\n", name); }
}

}  // namespace

int main() {
    run("colour threshold boundaries", colour_threshold_boundaries);
    run("fill is proportional and low charge visible", fill_is_proportional_and_low_charge_visible);
    run("unknown is explicit and never zero", unknown_is_explicit_and_never_zero);
    run("charging marker stays inside header and gauge", charging_marker_stays_inside_header_and_gauge);
    run("visual redesign does not change safety policy",
        visual_redesign_does_not_change_safety_policy);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}