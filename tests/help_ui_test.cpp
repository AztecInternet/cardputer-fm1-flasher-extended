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
struct has_callback : std::false_type {};
template <typename T>
struct has_callback<T, std::void_t<decltype(&T::callback)>> : std::true_type {};

template <typename T, typename = void>
struct has_execute : std::false_type {};
template <typename T>
struct has_execute<T, std::void_t<decltype(&T::execute)>> : std::true_type {};

static_assert(!has_callback<help_ui::HelpTopic>::value, "Help topics cannot call operational code");
static_assert(!has_execute<help_ui::State>::value, "Help state cannot execute actions");
static_assert(help_ui::executable_action_count() == 0, "Help exposes no executable actions");
static_assert(sizeof(help_ui::WrappedText) <= help_ui::MAX_LINES * help_ui::MAX_LINE_CHARS + 1,
              "Wrapped help storage remains fixed and bounded");

bool topics_are_correct_and_bounded() {
    static const char *const TITLES[] = {"Wi-Fi Hub", "SD Flash", "Rescue", "Advanced"};
    for (uint8_t i = 0; i < help_ui::TOPIC_COUNT; i++) {
        const help_ui::HelpTopic &topic = help_ui::topic_for_home(i);
        CHECK(strcmp(topic.title, TITLES[i]) == 0);
        CHECK(topic.body != nullptr);
        CHECK(strlen(topic.body) < 320);
    }
    CHECK(strstr(help_ui::topic_for_home(0).body, "does not prove device compatibility") != nullptr);
    CHECK(strstr(help_ui::topic_for_home(0).body, "does not authorise flashing") != nullptr);
    CHECK(strstr(help_ui::topic_for_home(1).body, "checks the file and connected device") != nullptr);
    CHECK(strstr(help_ui::topic_for_home(1).body, "Unknown firmware or devices") != nullptr);
    CHECK(strstr(help_ui::topic_for_home(2).body, "may erase") != nullptr);
    CHECK(strstr(help_ui::topic_for_home(2).body, "not risk-free") != nullptr);
    CHECK(strstr(help_ui::topic_for_home(3).body, "read-only Firmware Inspector") != nullptr);
    CHECK(strstr(help_ui::topic_for_home(3).body, "not production inspection") != nullptr);
    CHECK(strcmp(help_ui::topic_for_home(99).title, "Wi-Fi Hub") == 0);
    return true;
}

bool home_i_opens_without_dispatch() {
    home_ui::State state = home_ui::initial_state(3);
    uint8_t action = 99;
    CHECK(home_ui::map_key('i') == home_ui::INPUT_HELP);
    CHECK(home_ui::transition(&state, home_ui::map_key('i'), &action) == home_ui::EFFECT_HELP);
    CHECK(state.selection == 3);
    CHECK(action == 99);
    return true;
}

bool close_inputs() {
    help_ui::State state;
    CHECK(help_ui::map_key('i') == help_ui::INPUT_CLOSE);
    CHECK(help_ui::transition(&state, help_ui::map_key('i'), 10) == help_ui::EFFECT_CLOSE);
    CHECK(help_ui::map_key(27) == help_ui::INPUT_CLOSE);
    CHECK(help_ui::transition(&state, help_ui::map_key(27), 10) == help_ui::EFFECT_CLOSE);
    return true;
}

bool direct_and_fn_scrolling() {
    help_ui::State state;
    CHECK(help_ui::map_key(';') == help_ui::INPUT_UP);
    CHECK(help_ui::map_key('.') == help_ui::INPUT_DOWN);
    CHECK(help_ui::map_key(ui_key::UP) == help_ui::INPUT_UP);
    CHECK(help_ui::map_key(ui_key::DOWN) == help_ui::INPUT_DOWN);
    CHECK(help_ui::transition(&state, help_ui::map_key('.'), 8) == help_ui::EFFECT_REDRAW);
    CHECK(state.scroll == 1);
    CHECK(help_ui::transition(&state, help_ui::map_key(ui_key::DOWN), 8) == help_ui::EFFECT_REDRAW);
    CHECK(state.scroll == 2);
    CHECK(help_ui::transition(&state, help_ui::map_key(';'), 8) == help_ui::EFFECT_REDRAW);
    CHECK(state.scroll == 1);
    CHECK(help_ui::transition(&state, help_ui::map_key(ui_key::UP), 8) == help_ui::EFFECT_REDRAW);
    CHECK(state.scroll == 0);
    return true;
}

bool scroll_bounds_and_indicators() {
    help_ui::State state;
    CHECK(help_ui::transition(&state, help_ui::INPUT_UP, 9) == help_ui::EFFECT_NONE);
    CHECK(!help_ui::has_above(state));
    CHECK(help_ui::has_below(state, 9));
    for (int i = 0; i < 8; i++) help_ui::transition(&state, help_ui::INPUT_DOWN, 9);
    CHECK(state.scroll == 4);
    CHECK(help_ui::transition(&state, help_ui::INPUT_DOWN, 9) == help_ui::EFFECT_NONE);
    CHECK(help_ui::has_above(state));
    CHECK(!help_ui::has_below(state, 9));
    state.scroll = 20;
    CHECK(help_ui::transition(&state, help_ui::INPUT_NONE, 6) == help_ui::EFFECT_NONE);
    CHECK(state.scroll == 1);
    return true;
}

bool measured_word_wrapping() {
    help_ui::WrappedText wrapped;
    const int width = ui_type::text_width(inspector_fonts::Barlow15, "Measured words", 0);
    CHECK(help_ui::wrap_text(inspector_fonts::Barlow15, "Measured words wrap by pixel width", width, &wrapped));
    CHECK(wrapped.count >= 2);
    for (uint8_t i = 0; i < wrapped.count; i++) {
        CHECK(ui_type::text_width(inspector_fonts::Barlow15, wrapped.lines[i], 0) <= width);
        CHECK(strlen(wrapped.lines[i]) < help_ui::MAX_LINE_CHARS);
    }
    CHECK(strcmp(wrapped.lines[0], "Measured words") == 0);
    return true;
}

bool long_text_is_bounded() {
    static const char LONG_TEXT[] =
        "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA "
        "more words repeated more words repeated more words repeated more words repeated more words repeated "
        "more words repeated more words repeated more words repeated more words repeated more words repeated "
        "more words repeated more words repeated more words repeated more words repeated more words repeated";
    help_ui::WrappedText wrapped;
    help_ui::wrap_text(inspector_fonts::Barlow15, LONG_TEXT, 70, &wrapped);
    CHECK(wrapped.count > 0);
    CHECK(wrapped.count <= help_ui::MAX_LINES);
    for (uint8_t i = 0; i < wrapped.count; i++) {
        CHECK(strlen(wrapped.lines[i]) < help_ui::MAX_LINE_CHARS);
        CHECK(ui_type::text_width(inspector_fonts::Barlow15, wrapped.lines[i], 0) <= 70);
    }
    return true;
}

bool repeated_open_close_preserves_home() {
    home_ui::State home = home_ui::initial_state(2);
    for (int cycle = 0; cycle < 4; cycle++) {
        uint8_t action = 55;
        CHECK(home_ui::transition(&home, home_ui::INPUT_HELP, &action) == home_ui::EFFECT_HELP);
        help_ui::State help;
        CHECK(help_ui::transition(&help, help_ui::INPUT_CLOSE, 12) == help_ui::EFFECT_CLOSE);
        CHECK(home.selection == 2);
        CHECK(action == 55);
    }
    return true;
}

bool help_isolates_home_actions() {
    static const int KEYS[] = {'1', '2', '3', '4', '\n', '/', ',', 'w', 's', 'x'};
    help_ui::State state;
    for (int key : KEYS) {
        const help_ui::Input input = help_ui::map_key(key);
        CHECK(input == help_ui::INPUT_NONE || input == help_ui::INPUT_UP || input == help_ui::INPUT_DOWN);
        CHECK(help_ui::transition(&state, input, 12) != help_ui::EFFECT_CLOSE);
    }
    CHECK(help_ui::executable_action_count() == 0);
    return true;
}

bool help_mapping_is_context_local() {
    CHECK(ui_key::normalize_cardputer_arrow(false, 'i') == 0);
    CHECK(home_ui::map_key('i') == home_ui::INPUT_HELP);
    CHECK(help_ui::map_key('i') == help_ui::INPUT_CLOSE);
    CHECK(home_ui::map_key('?') == home_ui::INPUT_NONE);
    return true;
}

bool footer_and_topics_fit() {
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, help_ui::footer_text(), 0) <= 228);
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, home_ui::footer_text(), 0) <= 228);
    for (uint8_t i = 0; i < help_ui::TOPIC_COUNT; i++) {
        CHECK(ui_type::text_width(inspector_fonts::Barlow18, help_ui::topic_for_home(i).title, 0) <= 170);
        help_ui::WrappedText wrapped;
        CHECK(help_ui::wrap_text(inspector_fonts::Barlow15, help_ui::topic_for_home(i).body, help_ui::BODY_WIDTH,
                                 &wrapped));
        CHECK(wrapped.count > help_ui::VISIBLE_LINES);
        CHECK(wrapped.count <= help_ui::MAX_LINES);
    }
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
    run_test("topics are correct and bounded", topics_are_correct_and_bounded);
    run_test("Home I opens without dispatch", home_i_opens_without_dispatch);
    run_test("I and Esc close", close_inputs);
    run_test("direct and Fn scrolling", direct_and_fn_scrolling);
    run_test("scroll bounds and indicators", scroll_bounds_and_indicators);
    run_test("measured word wrapping", measured_word_wrapping);
    run_test("long text is bounded", long_text_is_bounded);
    run_test("repeated open close preserves Home", repeated_open_close_preserves_home);
    run_test("help isolates Home actions", help_isolates_home_actions);
    run_test("help mapping is context local", help_mapping_is_context_local);
    run_test("footer and topics fit", footer_and_topics_fit);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}