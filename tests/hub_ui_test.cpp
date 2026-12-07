#include "advanced_ui.h"
#include "help_ui.h"
#include "home_ui.h"
#include "hub_ui.h"
#include "inspector_fonts.h"
#include "search_ui.h"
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

static_assert(!has_execute<hub_ui::ListState>::value, "Hub UI state cannot execute firmware actions");
static_assert(sizeof(hub_ui::ListState) == 4, "Hub list state remains fixed and bounded");

bool category_order_and_labels() {
    static const char *const NAMES[] = {"All", "Synth", "Groove", "Drums", "Tracker", "Chords+"};
    for (uint8_t i = 0; i < hub_ui::CATEGORY_COUNT; i++) {
        CHECK(strcmp(hub_ui::category_name(i), NAMES[i]) == 0);
        CHECK(hub_ui::category_subtitle(i)[0] != 0);
        CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18, hub_ui::category_name(i)) <=
              hub_ui::CATEGORY_TITLE_WIDTH);
    }
    CHECK(hub_ui::CATEGORY_TILE_X + 3 * hub_ui::CATEGORY_TILE_WIDTH +
              2 * hub_ui::CATEGORY_TILE_X_GAP <= contextual_ui::SCREEN_WIDTH);
    CHECK(hub_ui::CATEGORY_TILE_Y + 2 * hub_ui::CATEGORY_TILE_HEIGHT +
              hub_ui::CATEGORY_TILE_Y_GAP <= contextual_ui::ACTION_Y);
    CHECK(hub_ui::BROWSER_LIST_Y + hub_ui::BROWSER_VISIBLE_ROWS * hub_ui::BROWSER_ROW_HEIGHT +
              (hub_ui::BROWSER_VISIBLE_ROWS - 1) * hub_ui::BROWSER_ROW_GAP <= contextual_ui::ACTION_Y);
    return true;
}

bool context_local_key_mapping() {
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_CATEGORIES, ';') == hub_ui::INPUT_UP);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_CATEGORIES, '.') == hub_ui::INPUT_DOWN);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_CATEGORIES, ',') == hub_ui::INPUT_LEFT);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_CATEGORIES, '/') == hub_ui::INPUT_RIGHT);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_CATEGORIES, ui_key::UP) == hub_ui::INPUT_UP);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_CATEGORIES, ui_key::RIGHT) == hub_ui::INPUT_RIGHT);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_CATEGORIES, 'w') == hub_ui::INPUT_WIFI);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_BROWSER, 's') == hub_ui::INPUT_SEARCH);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_BROWSER, '/') == hub_ui::INPUT_RIGHT);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_DETAIL, '/') == hub_ui::INPUT_RIGHT);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_BROWSER, 'i') == hub_ui::INPUT_HELP);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_DETAIL, '\n') == hub_ui::INPUT_SELECT);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_DETAIL, 27) == hub_ui::INPUT_BACK);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_CATEGORIES, '4') == hub_ui::INPUT_BACK);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_CATEGORIES, '5') == hub_ui::INPUT_HELP);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_CATEGORIES, '6') == hub_ui::INPUT_SELECT);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_BROWSER, '4') == hub_ui::INPUT_BACK);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_BROWSER, '5') == hub_ui::INPUT_SEARCH);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_BROWSER, '6') == hub_ui::INPUT_SELECT);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_DETAIL, '4') == hub_ui::INPUT_BACK);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_DETAIL, '5') == hub_ui::INPUT_HELP);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_DETAIL, '6') == hub_ui::INPUT_SELECT);
    return true;
}

bool firmware_list_navigation_and_preservation() {
    hub_ui::ListState state;
    for (int expected = 1; expected < 10; expected++) {
        CHECK(hub_ui::move_list(&state, 10, 1));
        CHECK(state.selection == expected);
        CHECK(hub_ui::selection_visible(state));
        const uint16_t expected_first = expected < hub_ui::BROWSER_VISIBLE_ROWS
                                            ? 0
                                            : expected - hub_ui::BROWSER_VISIBLE_ROWS + 1;
        CHECK(state.first_visible == expected_first);
    }
    CHECK(!hub_ui::move_list(&state, 10, 1));
    CHECK(state.selection == 9);
    const hub_ui::ListState before_help = state;
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_BROWSER, 'i') == hub_ui::INPUT_HELP);
    CHECK(state.selection == before_help.selection);
    CHECK(state.first_visible == before_help.first_visible);
    for (int expected = 8; expected >= 0; expected--) {
        CHECK(hub_ui::move_list(&state, 10, -1));
        CHECK(state.selection == expected);
    }
    CHECK(!hub_ui::move_list(&state, 10, -1));
    CHECK(state.first_visible == 0);
    return true;
}

bool metadata_and_file_sizes() {
    char output[96];
    hub_ui::format_size(609649, output, sizeof output);
    CHECK(strcmp(output, "595 KB") == 0);
    hub_ui::format_size(1023, output, sizeof output);
    CHECK(strcmp(output, "1023 B") == 0);
    hub_ui::format_size(1024U * 1024U, output, sizeof output);
    CHECK(strcmp(output, "1.0 MB") == 0);
    hub_ui::format_size(0, output, sizeof output);
    CHECK(output[0] == 0);

    hub_ui::format_metadata("groove", 609649, 858, output, sizeof output);
    CHECK(strcmp(output, "Groovebox   595 KB   * 858") == 0);
    hub_ui::format_metadata("tracker", 0, 0, output, sizeof output);
    CHECK(strcmp(output, "Tracker") == 0);
    hub_ui::format_metadata("", 2048, 0, output, sizeof output);
    CHECK(strcmp(output, "2 KB") == 0);
    hub_ui::format_metadata(nullptr, 0, 12, output, sizeof output);
    CHECK(strcmp(output, "* 12") == 0);
    CHECK(strcmp(hub_ui::human_kind("dev"), "Tools") == 0);
    CHECK(strcmp(hub_ui::human_kind("custom"), "custom") == 0);
    return true;
}

bool measured_description_wrapping() {
    static const char TEXT[] = "Measured Hub descriptions wrap by proportional pixel width without dropping words.";
    const int width = ui_type::text_width(inspector_fonts::Barlow15, "Measured Hub", 0);
    const uint16_t count = hub_ui::wrapped_line_count(inspector_fonts::Barlow15, TEXT, width);
    CHECK(count > 1);
    for (uint16_t line = 0; line < count; line++) {
        char output[hub_ui::WRAP_LINE_CHARS];
        CHECK(hub_ui::wrapped_line_at(inspector_fonts::Barlow15, TEXT, width, line, output, sizeof output));
        CHECK(ui_type::text_width(inspector_fonts::Barlow15, output) <= width);
        CHECK(strlen(output) < sizeof output);
    }
    return true;
}

bool long_description_has_no_ui_line_cap() {
    static const char LONG_TEXT[] =
        "one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen "
        "eighteen nineteen twenty twenty-one twenty-two twenty-three twenty-four twenty-five twenty-six twenty-seven "
        "twenty-eight twenty-nine thirty thirty-one thirty-two thirty-three thirty-four thirty-five thirty-six thirty-seven "
        "thirty-eight thirty-nine forty forty-one forty-two forty-three forty-four forty-five forty-six forty-seven "
        "forty-eight forty-nine fifty fifty-one fifty-two fifty-three fifty-four fifty-five fifty-six fifty-seven fifty-eight";
    const int width = ui_type::text_width(inspector_fonts::Barlow15, "one two", 0);
    const uint16_t count = hub_ui::wrapped_line_count(inspector_fonts::Barlow15, LONG_TEXT, width);
    CHECK(count > 24);
    CHECK(hub_ui::maximum_scroll(count) == count - hub_ui::DETAIL_VISIBLE_LINES);
    char last[hub_ui::WRAP_LINE_CHARS];
    CHECK(hub_ui::wrapped_line_at(inspector_fonts::Barlow15, LONG_TEXT, width, count - 1, last, sizeof last));
    CHECK(last[0] != 0);
    CHECK(!hub_ui::wrapped_line_at(inspector_fonts::Barlow15, LONG_TEXT, width, count, last, sizeof last));
    return true;
}

bool help_topics_and_action_isolation() {
    static const char *const TITLES[] = {"Hub Categories", "Hub Browser", "Firmware Details"};
    for (uint8_t i = 0; i < 3; i++) {
        const help_ui::HelpTopic &topic = hub_ui::help_topic(static_cast<hub_ui::Context>(i));
        CHECK(strcmp(topic.title, TITLES[i]) == 0);
        CHECK(topic.body != nullptr);
        CHECK(strlen(topic.body) < 320);
        help_ui::WrappedText wrapped;
        CHECK(help_ui::wrap_text(inspector_fonts::Barlow15, topic.body, help_ui::BODY_WIDTH, &wrapped));
        CHECK(wrapped.count > 0);
    }
    CHECK(strstr(hub_ui::help_topic(hub_ui::CONTEXT_CATEGORIES).body, "do not prove compatibility") != nullptr);
    CHECK(strstr(hub_ui::help_topic(hub_ui::CONTEXT_BROWSER).body, "do not download or flash") != nullptr);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_BROWSER, 'i') == hub_ui::INPUT_HELP);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_BROWSER, 'i') != hub_ui::INPUT_SELECT);
    return true;
}

bool shared_help_regressions() {
    home_ui::State home = home_ui::initial_state(2);
    uint8_t action = 77;
    CHECK(home_ui::transition(&home, home_ui::map_key('i'), &action) == home_ui::EFFECT_HELP);
    CHECK(home.selection == 2);
    CHECK(action == 77);

    advanced_ui::State advanced = advanced_ui::initial_state(5);
    const uint8_t first = advanced.first_visible;
    CHECK(advanced_ui::transition(&advanced, advanced_ui::map_key('i'), &action) == advanced_ui::EFFECT_HELP);
    CHECK(advanced.selection == 5);
    CHECK(advanced.first_visible == first);
    CHECK(action == 77);

    help_ui::State help;
    CHECK(help_ui::transition(&help, help_ui::map_key('i'), 8) == help_ui::EFFECT_CLOSE);
    CHECK(help_ui::transition(&help, help_ui::map_key(27), 8) == help_ui::EFFECT_CLOSE);
    return true;
}

bool contextual_actions_fit() {
    static const char *const EXPECTED[3][3] = {
        {"BACK", "HELP", "OPEN"},
        {"BACK", "SEARCH", "VIEW"},
        {"BACK", "HELP", "OPEN"},
    };
    for (uint8_t context = 0; context < 3; context++) {
        const contextual_ui::Actions &actions = hub_ui::actions(static_cast<hub_ui::Context>(context));
        for (uint8_t action = 0; action < 3; action++) {
            const char *label = contextual_ui::action_label(actions, action);
            CHECK(label != nullptr);
            CHECK(strcmp(label, EXPECTED[context][action]) == 0);
            CHECK(strlen(label) <= 7);
            CHECK(ui_type::text_width(inspector_fonts::Barlow15, label) <=
                  contextual_ui::ACTION_LABEL_MAX_WIDTH);
        }
    }
    return true;
}

bool numeric_search_input_is_not_a_soft_key() {
    char text[16] = "FM";
    search_ui::State state = search_ui::initial_state(text, sizeof text);
    CHECK(search_ui::apply_key(&state, '4', false, false, false) == search_ui::EFFECT_REDRAW);
    CHECK(search_ui::apply_key(&state, '5', false, false, false) == search_ui::EFFECT_REDRAW);
    CHECK(search_ui::apply_key(&state, '6', false, false, false) == search_ui::EFFECT_REDRAW);
    CHECK(strcmp(text, "FM456") == 0);
    CHECK(search_ui::apply_key(&state, 8, false, true, false) == search_ui::EFFECT_REDRAW);
    CHECK(strcmp(text, "FM45") == 0);
    CHECK(search_ui::apply_key(&state, '\n', true, false, false) == search_ui::EFFECT_ACCEPT);
    CHECK(search_ui::apply_key(&state, 27, false, false, true) == search_ui::EFFECT_CANCEL);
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
    run_test("category order and labels", category_order_and_labels);
    run_test("context-local key mapping", context_local_key_mapping);
    run_test("firmware list navigation and preservation", firmware_list_navigation_and_preservation);
    run_test("metadata and file sizes", metadata_and_file_sizes);
    run_test("measured description wrapping", measured_description_wrapping);
    run_test("long description has no UI line cap", long_description_has_no_ui_line_cap);
    run_test("help topics and action isolation", help_topics_and_action_isolation);
    run_test("shared help regressions", shared_help_regressions);
    run_test("contextual actions fit", contextual_actions_fit);
    run_test("numeric search input is not a soft key", numeric_search_input_is_not_a_soft_key);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}