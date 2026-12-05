#include "advanced_ui.h"
#include "contextual_ui.h"
#include "help_ui.h"
#include "home_ui.h"
#include "inspector_fonts.h"
#include "ui_keys.h"
#include "ui_typography.h"

#include <stdio.h>
#include <string.h>

#include <type_traits>

namespace {

static int passed;
static int failed;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                                      \
            return false;                                                                                              \
        }                                                                                                              \
    } while (0)

template <typename T, typename = void>
struct has_execute : std::false_type {};
template <typename T>
struct has_execute<T, std::void_t<decltype(&T::execute)>> : std::true_type {};

static_assert(!has_execute<advanced_ui::State>::value, "Advanced menu state cannot execute operations");
static_assert(sizeof(advanced_ui::State) == 2, "Advanced menu state remains fixed and bounded");

bool entries_and_order() {
    static const char *const LABELS[] = {
        "USB Key Connection", "USB-MIDI Connection", "Raw SD Flash", "Firmware Hub", "PC Handoff",
        "USB Pin Test", "USB Pulse Test", "Firmware Inspector", "Install Firmware", "Home",
    };
    for (uint8_t i = 0; i < advanced_ui::ITEM_COUNT; i++) CHECK(strcmp(advanced_ui::label(i), LABELS[i]) == 0);
    return true;
}

bool initial_selection_and_bounds() {
    CHECK(advanced_ui::initial_state().selection == 0);
    CHECK(advanced_ui::initial_state().first_visible == 0);
    CHECK(advanced_ui::initial_state(9).selection == 9);
    CHECK(advanced_ui::initial_state(9).first_visible == 7);
    CHECK(advanced_ui::initial_state(10).selection == 0);
    advanced_ui::State state = advanced_ui::initial_state();
    CHECK(advanced_ui::transition(&state, advanced_ui::INPUT_UP) == advanced_ui::EFFECT_NONE);
    CHECK(state.selection == 0);
    state = advanced_ui::initial_state(9);
    CHECK(advanced_ui::transition(&state, advanced_ui::INPUT_DOWN) == advanced_ui::EFFECT_NONE);
    CHECK(state.selection == 9);
    return true;
}

bool navigation_and_scrolling() {
    advanced_ui::State state = advanced_ui::initial_state();
    for (uint8_t expected = 1; expected < advanced_ui::ITEM_COUNT; expected++) {
        CHECK(advanced_ui::transition(&state, advanced_ui::INPUT_DOWN) == advanced_ui::EFFECT_REDRAW);
        CHECK(state.selection == expected);
        CHECK(advanced_ui::selection_visible(state));
        const uint8_t expected_first = expected < advanced_ui::VISIBLE_ROWS ? 0 : expected - advanced_ui::VISIBLE_ROWS + 1;
        CHECK(state.first_visible == expected_first);
    }
    for (int expected = advanced_ui::ITEM_COUNT - 2; expected >= 0; expected--) {
        CHECK(advanced_ui::transition(&state, advanced_ui::INPUT_UP) == advanced_ui::EFFECT_REDRAW);
        CHECK(state.selection == expected);
        CHECK(advanced_ui::selection_visible(state));
    }
    CHECK(state.first_visible == 0);
    return true;
}

bool input_mapping_and_left_right_noop() {
    CHECK(advanced_ui::map_key(';') == advanced_ui::INPUT_UP);
    CHECK(advanced_ui::map_key('.') == advanced_ui::INPUT_DOWN);
    CHECK(advanced_ui::map_key(ui_key::UP) == advanced_ui::INPUT_UP);
    CHECK(advanced_ui::map_key(ui_key::DOWN) == advanced_ui::INPUT_DOWN);
    CHECK(advanced_ui::map_key(',') == advanced_ui::INPUT_LEFT);
    CHECK(advanced_ui::map_key('/') == advanced_ui::INPUT_RIGHT);
    CHECK(advanced_ui::map_key(ui_key::LEFT) == advanced_ui::INPUT_LEFT);
    CHECK(advanced_ui::map_key(ui_key::RIGHT) == advanced_ui::INPUT_RIGHT);
    CHECK(advanced_ui::map_key('4') == advanced_ui::INPUT_EXIT);
    CHECK(advanced_ui::map_key('5') == advanced_ui::INPUT_HELP);
    CHECK(advanced_ui::map_key('6') == advanced_ui::INPUT_SELECT);
    advanced_ui::State state = advanced_ui::initial_state(4);
    CHECK(advanced_ui::transition(&state, advanced_ui::INPUT_LEFT) == advanced_ui::EFFECT_NONE);
    CHECK(advanced_ui::transition(&state, advanced_ui::INPUT_RIGHT) == advanced_ui::EFFECT_NONE);
    CHECK(state.selection == 4);
    CHECK(state.first_visible == 2);
    return true;
}

bool selection_and_action_mapping() {
    for (uint8_t item = 0; item < advanced_ui::ITEM_COUNT; item++) {
        advanced_ui::State state = advanced_ui::initial_state(item);
        uint8_t action = 99;
        CHECK(advanced_ui::transition(&state, advanced_ui::map_key('\n'), &action) == advanced_ui::EFFECT_SELECT);
        CHECK(action == item);
    }
    return true;
}

bool retained_shortcuts() {
    struct Shortcut { int key; uint8_t action; };
    static const Shortcut SHORTCUTS[] = {{'m', 1}, {'f', 2}, {'w', 3}, {'h', 4}, {'p', 5}, {'t', 6}};
    for (const Shortcut &shortcut : SHORTCUTS) {
        advanced_ui::State state = advanced_ui::initial_state(9);
        const uint8_t first = state.first_visible;
        uint8_t action = 99;
        CHECK(advanced_ui::transition(&state, advanced_ui::map_key(shortcut.key), &action) ==
              advanced_ui::EFFECT_SELECT);
        CHECK(action == shortcut.action);
        CHECK(state.selection == 9);
        CHECK(state.first_visible == first);
    }
    CHECK(advanced_ui::map_key('k') == advanced_ui::INPUT_UP);
    CHECK(advanced_ui::map_key('j') == advanced_ui::INPUT_DOWN);
    return true;
}

bool help_and_inspector_shortcut_change() {
    advanced_ui::State state = advanced_ui::initial_state(7);
    const uint8_t first = state.first_visible;
    uint8_t action = 77;
    CHECK(advanced_ui::map_key('i') == advanced_ui::INPUT_HELP);
    CHECK(advanced_ui::transition(&state, advanced_ui::map_key('i'), &action) == advanced_ui::EFFECT_HELP);
    CHECK(state.selection == 7);
    CHECK(state.first_visible == first);
    CHECK(action == 77);
    CHECK(advanced_ui::transition(&state, advanced_ui::INPUT_SELECT, &action) == advanced_ui::EFFECT_SELECT);
    CHECK(action == 7);
    return true;
}

bool help_topics() {
    static const char *const TITLES[] = {
        "USB Key", "USB-MIDI", "SD Flash", "Wi-Fi Hub", "PC Handoff",
        "Pin Test", "Pulse Test", "Inspector", "Install Firmware", "Home",
    };
    for (uint8_t i = 0; i < advanced_ui::ITEM_COUNT; i++) {
        const help_ui::HelpTopic &topic = advanced_ui::help_topic(i);
        CHECK(strcmp(topic.title, TITLES[i]) == 0);
        CHECK(topic.body != nullptr);
        CHECK(strlen(topic.body) < 320);
        help_ui::WrappedText wrapped;
        CHECK(help_ui::wrap_text(inspector_fonts::Barlow15, topic.body, help_ui::BODY_WIDTH, &wrapped));
        CHECK(wrapped.count > 0);
        CHECK(wrapped.count <= help_ui::MAX_LINES);
    }
    CHECK(strstr(advanced_ui::help_topic(2).body, "safety confirmations") != nullptr);
    CHECK(strstr(advanced_ui::help_topic(3).body, "do not authorise flashing") != nullptr);
    CHECK(strstr(advanced_ui::help_topic(5).body, "nothing plugged") != nullptr);
    CHECK(strstr(advanced_ui::help_topic(6).body, "nothing plugged") != nullptr);
    CHECK(strstr(advanced_ui::help_topic(7).body, "detects SD content first") != nullptr);
    CHECK(strstr(advanced_ui::help_topic(7).body, "does not connect to a device") != nullptr);
    CHECK(strstr(advanced_ui::help_topic(7).body, "grant installation authority") != nullptr);
    CHECK(strstr(advanced_ui::help_topic(8).body, "final explicit confirmation") != nullptr);
    CHECK(strstr(advanced_ui::help_topic(8).body, "powered and connected throughout") != nullptr);
    return true;
}

bool help_close_and_state_restoration() {
    advanced_ui::State menu = advanced_ui::initial_state(6);
    const advanced_ui::State before = menu;
    help_ui::State help;
    CHECK(help_ui::transition(&help, help_ui::map_key('i'), 10) == help_ui::EFFECT_CLOSE);
    CHECK(menu.selection == before.selection);
    CHECK(menu.first_visible == before.first_visible);
    CHECK(help_ui::transition(&help, help_ui::map_key(27), 10) == help_ui::EFFECT_CLOSE);
    return true;
}

bool exit_and_no_accidental_dispatch() {
    advanced_ui::State state = advanced_ui::initial_state(3);
    uint8_t action = 88;
    CHECK(advanced_ui::transition(&state, advanced_ui::map_key(27), &action) == advanced_ui::EFFECT_EXIT);
    CHECK(action == 88);
    CHECK(advanced_ui::transition(&state, advanced_ui::INPUT_LEFT, &action) == advanced_ui::EFFECT_NONE);
    CHECK(action == 88);
    return true;
}

bool measured_text_fit() {
    CHECK(ui_type::text_width(inspector_fonts::Barlow18, "Advanced", 0) <= 170);
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, "10/10", 0) <= 40);
    CHECK(advanced_ui::LIST_Y + advanced_ui::VISIBLE_ROWS * advanced_ui::ROW_HEIGHT +
              (advanced_ui::VISIBLE_ROWS - 1) * advanced_ui::ROW_GAP <= contextual_ui::ACTION_Y);
    for (uint8_t i = 0; i < advanced_ui::ITEM_COUNT; i++) {
        CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18, advanced_ui::label(i), 0) <=
              advanced_ui::LABEL_WIDTH);
    }
    char shortened[16];
    const int width = ui_type::text_width(inspector_fonts::Barlow15, "Long...", 0);
    CHECK(ui_type::ellipsize(inspector_fonts::Barlow15, "Long Advanced Entry", width, shortened, sizeof shortened));
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, shortened, 0) <= width);
    return true;
}

bool home_help_regression() {
    home_ui::State home = home_ui::initial_state(3);
    uint8_t action = 44;
    CHECK(home_ui::transition(&home, home_ui::map_key('i'), &action) == home_ui::EFFECT_HELP);
    CHECK(home.selection == 3);
    CHECK(action == 44);
    return true;
}

void run_test(const char *name, bool (*test)()) {
    if (test()) {
        passed++;
        printf("PASS %s\n", name);
    } else {
        failed++;
        printf("FAIL %s\n", name);
    }
}

}  // namespace

int main() {
    run_test("entries and order", entries_and_order);
    run_test("initial selection and bounds", initial_selection_and_bounds);
    run_test("navigation and scrolling", navigation_and_scrolling);
    run_test("input mapping and Left Right no-op", input_mapping_and_left_right_noop);
    run_test("selection and action mapping", selection_and_action_mapping);
    run_test("retained shortcuts", retained_shortcuts);
    run_test("help and Inspector shortcut change", help_and_inspector_shortcut_change);
    run_test("help topics", help_topics);
    run_test("help close and state restoration", help_close_and_state_restoration);
    run_test("exit and no accidental dispatch", exit_and_no_accidental_dispatch);
    run_test("measured text fit", measured_text_fit);
    run_test("Home help regression", home_help_regression);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}