#include "advanced_ui.h"
#include "development_build.h"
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
static_assert(sizeof(advanced_ui::State) == 3, "Advanced menu state remains fixed and bounded");

bool entries_and_order() {
    static const char *const ADVANCED_LABELS[] = {
        "USB Key Connection", "USB-MIDI Connection", "Raw SD Flash",
        "Firmware Inspector", "PC Handoff", "Diagnostics",
        "About & Credits", "Licence & Copyright",
    };
    static const char *const DIAGNOSTIC_LABELS[] = {
        "FM-1 Identity & OTA", "USB Pin Test", "USB Pulse Test", "Console & Logs",
    };
    CHECK(advanced_ui::item_count(advanced_ui::MENU_ADVANCED) == advanced_ui::ADVANCED_ITEM_COUNT);
    CHECK(advanced_ui::item_count(advanced_ui::MENU_DIAGNOSTICS) == advanced_ui::DIAGNOSTIC_ITEM_COUNT);
    CHECK(strcmp(advanced_ui::title(advanced_ui::MENU_ADVANCED), "Advanced") == 0);
    CHECK(strcmp(advanced_ui::title(advanced_ui::MENU_DIAGNOSTICS), "Diagnostics") == 0);
    for (uint8_t i = 0; i < advanced_ui::ADVANCED_ITEM_COUNT; i++) {
        CHECK(strcmp(advanced_ui::label(advanced_ui::MENU_ADVANCED, i), ADVANCED_LABELS[i]) == 0);
    }
    for (uint8_t i = 0; i < advanced_ui::DIAGNOSTIC_ITEM_COUNT; i++) {
        CHECK(strcmp(advanced_ui::label(advanced_ui::MENU_DIAGNOSTICS, i), DIAGNOSTIC_LABELS[i]) == 0);
    }
    return true;
}

bool initial_selection_and_bounds() {
    CHECK(advanced_ui::initial_state().selection == 0);
    CHECK(advanced_ui::initial_state().first_visible == 0);
    CHECK(advanced_ui::initial_state(5).selection == 5);
    CHECK(advanced_ui::initial_state(5).first_visible == 3);
    CHECK(advanced_ui::initial_state(8).selection == 0);
    advanced_ui::State state = advanced_ui::initial_state();
    CHECK(state.menu == advanced_ui::MENU_ADVANCED);
    CHECK(advanced_ui::transition(&state, advanced_ui::INPUT_UP) == advanced_ui::EFFECT_NONE);
    CHECK(state.selection == 0);
    state = advanced_ui::initial_state(7);
    CHECK(advanced_ui::transition(&state, advanced_ui::INPUT_DOWN) == advanced_ui::EFFECT_NONE);
    CHECK(state.selection == 7);
    return true;
}

bool navigation_and_scrolling() {
    advanced_ui::State state = advanced_ui::initial_state();
    for (uint8_t expected = 1; expected < advanced_ui::ADVANCED_ITEM_COUNT; expected++) {
        CHECK(advanced_ui::transition(&state, advanced_ui::INPUT_DOWN) == advanced_ui::EFFECT_REDRAW);
        CHECK(state.selection == expected);
        CHECK(advanced_ui::selection_visible(state));
        const uint8_t expected_first = expected < advanced_ui::VISIBLE_ROWS ? 0 : expected - advanced_ui::VISIBLE_ROWS + 1;
        CHECK(state.first_visible == expected_first);
    }
    for (int expected = advanced_ui::ADVANCED_ITEM_COUNT - 2; expected >= 0; expected--) {
        CHECK(advanced_ui::transition(&state, advanced_ui::INPUT_UP) == advanced_ui::EFFECT_REDRAW);
        CHECK(state.selection == expected);
        CHECK(advanced_ui::selection_visible(state));
    }
    CHECK(state.first_visible == 0);

    state = advanced_ui::initial_state(5);
    CHECK(advanced_ui::transition(&state, advanced_ui::INPUT_SELECT) == advanced_ui::EFFECT_REDRAW);
    CHECK(state.menu == advanced_ui::MENU_DIAGNOSTICS);
    for (uint8_t expected = 1; expected < advanced_ui::DIAGNOSTIC_ITEM_COUNT; expected++) {
        CHECK(advanced_ui::transition(&state, advanced_ui::INPUT_DOWN) == advanced_ui::EFFECT_REDRAW);
        CHECK(state.selection == expected);
        CHECK(advanced_ui::selection_visible(state));
    }
    CHECK(state.first_visible == 1);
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
    static const uint8_t ADVANCED_ACTIONS[] = {
        advanced_ui::ACTION_USB_KEY, advanced_ui::ACTION_USB_MIDI,
        advanced_ui::ACTION_RAW_SD_FLASH, advanced_ui::ACTION_FIRMWARE_INSPECTOR,
        advanced_ui::ACTION_PC_HANDOFF,
    };
    for (uint8_t item = 0; item < 5; item++) {
        advanced_ui::State state = advanced_ui::initial_state(item);
        uint8_t action = 99;
        CHECK(advanced_ui::transition(&state, advanced_ui::map_key('\n'), &action) == advanced_ui::EFFECT_SELECT);
        CHECK(action == ADVANCED_ACTIONS[item]);
    }

    advanced_ui::State state = advanced_ui::initial_state(5);
    uint8_t action = 99;
    CHECK(advanced_ui::transition(&state, advanced_ui::INPUT_SELECT, &action) == advanced_ui::EFFECT_REDRAW);
    CHECK(state.menu == advanced_ui::MENU_DIAGNOSTICS);
    CHECK(action == 99);
    static const uint8_t DIAGNOSTIC_ACTIONS[] = {
        advanced_ui::ACTION_FM1_IDENTITY, advanced_ui::ACTION_USB_PIN_TEST,
        advanced_ui::ACTION_USB_PULSE_TEST, advanced_ui::ACTION_CONSOLE_LOGS,
    };
    for (uint8_t item = 0; item < advanced_ui::DIAGNOSTIC_ITEM_COUNT; item++) {
        state.selection = item;
        CHECK(advanced_ui::transition(&state, advanced_ui::INPUT_SELECT, &action) == advanced_ui::EFFECT_SELECT);
        CHECK(action == DIAGNOSTIC_ACTIONS[item]);
    }
    return true;
}

bool retained_shortcuts() {
    struct Shortcut { int key; uint8_t action; };
    static const Shortcut SHORTCUTS[] = {
        {'m', advanced_ui::ACTION_USB_MIDI}, {'f', advanced_ui::ACTION_RAW_SD_FLASH},
        {'h', advanced_ui::ACTION_PC_HANDOFF}, {'p', advanced_ui::ACTION_USB_PIN_TEST},
        {'t', advanced_ui::ACTION_USB_PULSE_TEST}, {'d', advanced_ui::ACTION_FM1_IDENTITY},
    };
    for (const Shortcut &shortcut : SHORTCUTS) {
        advanced_ui::State state = advanced_ui::initial_state(5);
        const uint8_t first = state.first_visible;
        uint8_t action = 99;
        CHECK(advanced_ui::transition(&state, advanced_ui::map_key(shortcut.key), &action) ==
              advanced_ui::EFFECT_SELECT);
        CHECK(action == shortcut.action);
        CHECK(state.selection == 5);
        CHECK(state.first_visible == first);
    }
    CHECK(advanced_ui::map_key('w') == advanced_ui::INPUT_NONE);
    CHECK(advanced_ui::map_key('k') == advanced_ui::INPUT_UP);
    CHECK(advanced_ui::map_key('j') == advanced_ui::INPUT_DOWN);
    return true;
}

bool help_and_inspector_shortcut_change() {
    advanced_ui::State state = advanced_ui::initial_state(3);
    const uint8_t first = state.first_visible;
    uint8_t action = 77;
    CHECK(advanced_ui::map_key('i') == advanced_ui::INPUT_HELP);
    CHECK(advanced_ui::transition(&state, advanced_ui::map_key('i'), &action) == advanced_ui::EFFECT_HELP);
    CHECK(state.selection == 3);
    CHECK(state.first_visible == first);
    CHECK(action == 77);
    CHECK(advanced_ui::transition(&state, advanced_ui::INPUT_SELECT, &action) == advanced_ui::EFFECT_SELECT);
    CHECK(action == advanced_ui::ACTION_FIRMWARE_INSPECTOR);
    return true;
}

bool help_topics() {
    static const char *const ADVANCED_TITLES[] = {
        "USB Key", "USB-MIDI", "SD Flash", "Inspector", "PC Handoff", "Diagnostics",
        "About & Credits", "Licence & Copyright",
    };
    static const char *const DIAGNOSTIC_TITLES[] = {
        "FM-1 Identity", "Pin Test", "Pulse Test", "Console & Logs",
    };
    for (uint8_t i = 0; i < advanced_ui::ADVANCED_ITEM_COUNT; i++) {
        const help_ui::HelpTopic &topic = advanced_ui::help_topic(advanced_ui::MENU_ADVANCED, i);
        CHECK(strcmp(topic.title, ADVANCED_TITLES[i]) == 0);
        CHECK(topic.body != nullptr);
        CHECK(strlen(topic.body) < 320);
        help_ui::WrappedText wrapped;
        CHECK(help_ui::wrap_text(inspector_fonts::BarlowMedium18, topic.body, help_ui::topic_body_width(topic), &wrapped));
        CHECK(wrapped.count > 0);
        CHECK(wrapped.count <= help_ui::MAX_LINES);
    }
    for (uint8_t i = 0; i < advanced_ui::DIAGNOSTIC_ITEM_COUNT; i++) {
        const help_ui::HelpTopic &topic = advanced_ui::help_topic(advanced_ui::MENU_DIAGNOSTICS, i);
        CHECK(strcmp(topic.title, DIAGNOSTIC_TITLES[i]) == 0);
        CHECK(topic.body != nullptr);
        CHECK(strlen(topic.body) < 320);
        help_ui::WrappedText wrapped;
        CHECK(help_ui::wrap_text(inspector_fonts::BarlowMedium18, topic.body, help_ui::topic_body_width(topic), &wrapped));
        CHECK(wrapped.count > 0);
        CHECK(wrapped.count <= help_ui::MAX_LINES);
    }
    CHECK(strstr(advanced_ui::help_topic(advanced_ui::MENU_ADVANCED, 2).body, "raw BIN") != nullptr);
    CHECK(strstr(advanced_ui::help_topic(advanced_ui::MENU_ADVANCED, 2).body, "mandatory backup") != nullptr);
    CHECK(strstr(advanced_ui::help_topic(advanced_ui::MENU_ADVANCED, 2).body, "safety confirmations") != nullptr);
    const help_ui::HelpTopic &inspector = advanced_ui::help_topic(advanced_ui::MENU_ADVANCED, 3);
    CHECK(inspector.navigation_triangles);
    CHECK(help_ui::topic_body_width(inspector) + help_ui::NAVIGATION_TEXT_OFFSET == help_ui::BODY_WIDTH);
    help_ui::WrappedText inspector_wrapped;
    CHECK(help_ui::wrap_text(inspector_fonts::BarlowMedium18, inspector.body,
                             help_ui::topic_body_width(inspector), &inspector_wrapped));
    unsigned arrow_lines = 0;
    for (uint8_t i = 0; i < inspector_wrapped.count; ++i) {
        const char *line = inspector_wrapped.lines[i];
        const bool arrow = strncmp(line, "Switch categories", 17) == 0 ||
                           strncmp(line, "Scroll through", 14) == 0;
        if (arrow) ++arrow_lines;
        CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18, line) +
              (arrow ? help_ui::NAVIGATION_TEXT_OFFSET : 0) <= help_ui::BODY_WIDTH);
    }
    CHECK(arrow_lines == 2);
    CHECK(strstr(inspector.body, "Switch categories or result sections") != nullptr);
    CHECK(strstr(inspector.body, "Scroll through files and information") != nullptr);
    CHECK(strstr(inspector.body, "4: Back or Cancel") != nullptr);
    CHECK(strstr(inspector.body, "5: View Details") != nullptr);
    CHECK(strstr(inspector.body, "6: Inspect or Open") != nullptr);
    CHECK(strstr(inspector.body, "cannot modify files or install firmware") != nullptr);
    CHECK(strstr(inspector.body, "A + beside a category title") == nullptr);
    CHECK(strstr(advanced_ui::help_topic(advanced_ui::MENU_ADVANCED, 5).body, "do not install firmware") != nullptr);
    CHECK(strstr(advanced_ui::help_topic(advanced_ui::MENU_DIAGNOSTICS, 0).body, "0x11 and 0x31") != nullptr);
    CHECK(strstr(advanced_ui::help_topic(advanced_ui::MENU_DIAGNOSTICS, 0).body, "does not enter download mode") != nullptr);
    CHECK(strstr(advanced_ui::help_topic(advanced_ui::MENU_DIAGNOSTICS, 1).body, "nothing plugged") != nullptr);
    CHECK(strstr(advanced_ui::help_topic(advanced_ui::MENU_DIAGNOSTICS, 2).body, "nothing plugged") != nullptr);
    CHECK(strstr(advanced_ui::help_topic(advanced_ui::MENU_DIAGNOSTICS, 3).body, "in-memory") != nullptr);
    CHECK(strstr(advanced_ui::help_topic(advanced_ui::MENU_DIAGNOSTICS, 3).body, "per-operation logs") != nullptr);
    return true;
}

bool help_close_and_state_restoration() {
    advanced_ui::State menu = advanced_ui::initial_state(5);
    CHECK(advanced_ui::transition(&menu, advanced_ui::INPUT_SELECT) == advanced_ui::EFFECT_REDRAW);
    menu.selection = 2;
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
    state = advanced_ui::initial_state(5);
    CHECK(advanced_ui::transition(&state, advanced_ui::INPUT_SELECT, &action) == advanced_ui::EFFECT_REDRAW);
    state.selection = 3;
    CHECK(advanced_ui::transition(&state, advanced_ui::INPUT_EXIT, &action) == advanced_ui::EFFECT_REDRAW);
    CHECK(state.menu == advanced_ui::MENU_ADVANCED);
    CHECK(state.selection == 5);
    CHECK(state.first_visible == 3);
    CHECK(action == 88);
    return true;
}

bool measured_text_fit() {
    CHECK(ui_type::text_width(inspector_fonts::Barlow18, "Advanced", 0) <= 170);
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, "8/8", 0) <= 40);
    CHECK(advanced_ui::LIST_Y + advanced_ui::VISIBLE_ROWS * advanced_ui::ROW_HEIGHT +
              (advanced_ui::VISIBLE_ROWS - 1) * advanced_ui::ROW_GAP <= contextual_ui::ACTION_Y);
    for (uint8_t i = 0; i < advanced_ui::ADVANCED_ITEM_COUNT; i++) {
        CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18,
                                  advanced_ui::label(advanced_ui::MENU_ADVANCED, i), 0) <=
              advanced_ui::LABEL_WIDTH);
    }
    for (uint8_t i = 0; i < advanced_ui::DIAGNOSTIC_ITEM_COUNT; i++) {
        CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18,
                                  advanced_ui::label(advanced_ui::MENU_DIAGNOSTICS, i), 0) <=
              advanced_ui::LABEL_WIDTH);
    }
    char shortened[16];
    const int width = ui_type::text_width(inspector_fonts::Barlow15, "Long...", 0);
    CHECK(ui_type::ellipsize(inspector_fonts::Barlow15, "Long Advanced Entry", width, shortened, sizeof shortened));
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, shortened, 0) <= width);
    return true;
}

bool credits_and_licence_documents() {
    for (uint8_t item = 6; item < 8; ++item) {
        advanced_ui::State menu = advanced_ui::initial_state(item);
        const auto before = menu;
        uint8_t action = 0;
        CHECK(advanced_ui::transition(&menu, advanced_ui::INPUT_SELECT, &action) == advanced_ui::EFFECT_SELECT);
        CHECK(action == (item == 6 ? advanced_ui::ACTION_ABOUT : advanced_ui::ACTION_LICENCE));
        const auto &topic = advanced_ui::document_topic(static_cast<advanced_ui::Action>(action));
        CHECK(strcmp(topic.title, advanced_ui::label(menu.menu, item)) == 0);
        CHECK(strstr(topic.body, item == 6 ? development_build::IDENTIFIER : "THE SOFTWARE IS PROVIDED") != nullptr);
        CHECK(strstr(topic.body, item == 6 ? "Sven Trogus" : "Community firmware packages") != nullptr);
        if (item == 7) {
            CHECK(strncmp(topic.body, "FM-1 NINJA\nCopyright (c) 2026 Paul Randall\n", strlen("FM-1 NINJA\nCopyright (c) 2026 Paul Randall\n")) == 0);
            const char *inherited = strstr(topic.body, "Original and inherited code\n");
            CHECK(inherited != nullptr);
            CHECK(strstr(inherited, "Copyright (c) 2026 Julius Vitkauskas") != nullptr);
            CHECK(strstr(inherited, "Copyright (c) 2023 Andrey Grigoryev") != nullptr);
            CHECK(strstr(topic.body, "Copyright (c) 2005-2013 Arduino Team") != nullptr);
            CHECK(strstr(topic.body, "LGPL-2.1-or-later") != nullptr);
            CHECK(strstr(topic.body, "Lucide Icons and Contributors") != nullptr);
            CHECK(strstr(topic.body, "Cole Bemis") != nullptr);
            CHECK(strstr(topic.body, "third_party/lucide/LICENSE.txt") != nullptr);
            CHECK(strstr(topic.body, "LICENSES/Arduino/Arduino-ESP32-LGPL-2.1.md") != nullptr);
        }
        help_ui::WrappedDocument wrapped;
        CHECK(help_ui::wrap_document(inspector_fonts::BarlowMedium18, topic.body, help_ui::BODY_WIDTH, &wrapped));
        CHECK(wrapped.count > help_ui::MAX_LINES);
        for (uint8_t i = 0; i < wrapped.count; ++i) {
            CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18, wrapped.lines[i]) <= help_ui::BODY_WIDTH);
        }
        // Compare non-whitespace characters to catch silent truncation or loss.
        const char *source = topic.body;
        for (uint8_t i = 0; i < wrapped.count; ++i) {
            for (const char *line = wrapped.lines[i]; *line; ++line) {
                if (*line == ' ') continue;
                while (*source == ' ' || *source == '\n') ++source;
                CHECK(*source == *line);
                ++source;
            }
        }
        while (*source == ' ' || *source == '\n') ++source;
        CHECK(*source == 0);
        help_ui::State view;
        while (help_ui::has_below(view, wrapped.count)) {
            CHECK(help_ui::transition(&view, help_ui::INPUT_DOWN, wrapped.count) == help_ui::EFFECT_REDRAW);
        }
        CHECK(view.scroll + help_ui::VISIBLE_LINES == wrapped.count);
        CHECK(help_ui::transition(&view, help_ui::INPUT_DOWN, wrapped.count) == help_ui::EFFECT_NONE);
        while (help_ui::has_above(view)) {
            CHECK(help_ui::transition(&view, help_ui::INPUT_UP, wrapped.count) == help_ui::EFFECT_REDRAW);
        }
        CHECK(help_ui::transition(&view, help_ui::map_key(27), wrapped.count) == help_ui::EFFECT_CLOSE);
        CHECK(help_ui::transition(&view, help_ui::map_key('4'), wrapped.count) == help_ui::EFFECT_CLOSE);
        CHECK(menu.selection == before.selection && menu.first_visible == before.first_visible);
    }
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
    run_test("credits and licence documents", credits_and_licence_documents);
    run_test("Home help regression", home_help_regression);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}