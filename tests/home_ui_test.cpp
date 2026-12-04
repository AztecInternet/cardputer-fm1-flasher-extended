#include "home_ui.h"
#include "inspector_fonts.h"
#include "ui_keys.h"
#include "ui_typography.h"

#include <stdio.h>
#include <string.h>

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

bool initial_selection() {
    CHECK(home_ui::initial_state().selection == 0);
    CHECK(home_ui::initial_state(3).selection == 3);
    CHECK(home_ui::initial_state(-1).selection == 0);
    CHECK(home_ui::initial_state(4).selection == 0);
    return true;
}

bool every_directional_movement() {
    struct Case { uint8_t from; home_ui::Input input; uint8_t to; };
    static const Case CASES[] = {
        {0, home_ui::INPUT_RIGHT, 1}, {0, home_ui::INPUT_DOWN, 2},
        {1, home_ui::INPUT_LEFT, 0},  {1, home_ui::INPUT_DOWN, 3},
        {2, home_ui::INPUT_UP, 0},    {2, home_ui::INPUT_RIGHT, 3},
        {3, home_ui::INPUT_UP, 1},    {3, home_ui::INPUT_LEFT, 2},
    };
    for (const Case &item : CASES) {
        home_ui::State state = home_ui::initial_state(item.from);
        CHECK(home_ui::transition(&state, item.input) == home_ui::EFFECT_REDRAW);
        CHECK(state.selection == item.to);
    }
    return true;
}

bool bounded_without_wrapping() {
    struct Case { uint8_t from; home_ui::Input input; };
    static const Case CASES[] = {
        {0, home_ui::INPUT_UP}, {0, home_ui::INPUT_LEFT}, {1, home_ui::INPUT_UP}, {1, home_ui::INPUT_RIGHT},
        {2, home_ui::INPUT_DOWN}, {2, home_ui::INPUT_LEFT}, {3, home_ui::INPUT_DOWN}, {3, home_ui::INPUT_RIGHT},
    };
    for (const Case &item : CASES) {
        home_ui::State state = home_ui::initial_state(item.from);
        CHECK(home_ui::transition(&state, item.input) == home_ui::EFFECT_NONE);
        CHECK(state.selection == item.from);
    }
    return true;
}

bool direct_and_normalized_navigation() {
    CHECK(home_ui::map_key(';') == home_ui::INPUT_UP);
    CHECK(home_ui::map_key('.') == home_ui::INPUT_DOWN);
    CHECK(home_ui::map_key(',') == home_ui::INPUT_LEFT);
    CHECK(home_ui::map_key('/') == home_ui::INPUT_RIGHT);
    CHECK(home_ui::map_key(ui_key::UP) == home_ui::INPUT_UP);
    CHECK(home_ui::map_key(ui_key::DOWN) == home_ui::INPUT_DOWN);
    CHECK(home_ui::map_key(ui_key::LEFT) == home_ui::INPUT_LEFT);
    CHECK(home_ui::map_key(ui_key::RIGHT) == home_ui::INPUT_RIGHT);
    CHECK(ui_key::normalize_cardputer_arrow(false, ';') == 0);
    CHECK(ui_key::normalize_cardputer_arrow(false, '/') == 0);

    home_ui::State direct = home_ui::initial_state(0);
    CHECK(home_ui::transition(&direct, home_ui::map_key('/')) == home_ui::EFFECT_REDRAW);
    CHECK(direct.selection == 1);
    CHECK(home_ui::transition(&direct, home_ui::map_key('.')) == home_ui::EFFECT_REDRAW);
    CHECK(direct.selection == 3);
    CHECK(home_ui::transition(&direct, home_ui::map_key(',')) == home_ui::EFFECT_REDRAW);
    CHECK(direct.selection == 2);
    CHECK(home_ui::transition(&direct, home_ui::map_key(';')) == home_ui::EFFECT_REDRAW);
    CHECK(direct.selection == 0);

    home_ui::State normalized = home_ui::initial_state(0);
    CHECK(home_ui::transition(&normalized, home_ui::map_key(ui_key::RIGHT)) == home_ui::EFFECT_REDRAW);
    CHECK(normalized.selection == 1);
    CHECK(home_ui::transition(&normalized, home_ui::map_key(ui_key::DOWN)) == home_ui::EFFECT_REDRAW);
    CHECK(normalized.selection == 3);
    CHECK(home_ui::transition(&normalized, home_ui::map_key(ui_key::LEFT)) == home_ui::EFFECT_REDRAW);
    CHECK(normalized.selection == 2);
    CHECK(home_ui::transition(&normalized, home_ui::map_key(ui_key::UP)) == home_ui::EFFECT_REDRAW);
    CHECK(normalized.selection == 0);
    return true;
}

bool enter_and_g0_selection() {
    // ui::read_key() intentionally normalizes both physical Enter and G0 to '\n'.
    home_ui::State enter = home_ui::initial_state(2);
    uint8_t action = 99;
    CHECK(home_ui::transition(&enter, home_ui::map_key('\n'), &action) == home_ui::EFFECT_SELECT);
    CHECK(action == 2);
    home_ui::State g0 = home_ui::initial_state(3);
    action = 99;
    CHECK(home_ui::transition(&g0, home_ui::map_key('\n'), &action) == home_ui::EFFECT_SELECT);
    CHECK(action == 3);
    return true;
}

bool number_shortcuts_and_action_mapping() {
    for (int key = '1'; key <= '4'; ++key) {
        home_ui::State state = home_ui::initial_state(3);
        uint8_t action = 99;
        CHECK(home_ui::transition(&state, home_ui::map_key(key), &action) == home_ui::EFFECT_SELECT);
        CHECK(action == key - '1');
        CHECK(state.selection == 3);
    }
    CHECK(strcmp(home_ui::label(0), "Wi-Fi Hub") == 0);
    CHECK(strcmp(home_ui::label(1), "SD Flash") == 0);
    CHECK(strcmp(home_ui::label(2), "Rescue") == 0);
    CHECK(strcmp(home_ui::label(3), "Advanced") == 0);
    return true;
}

bool legacy_aliases_are_directional() {
    CHECK(home_ui::map_key('w') == home_ui::INPUT_UP);
    CHECK(home_ui::map_key('k') == home_ui::INPUT_UP);
    CHECK(home_ui::map_key('s') == home_ui::INPUT_DOWN);
    CHECK(home_ui::map_key('j') == home_ui::INPUT_DOWN);
    CHECK(home_ui::map_key(' ') == home_ui::INPUT_DOWN);
    CHECK(home_ui::map_key('a') == home_ui::INPUT_LEFT);
    CHECK(home_ui::map_key('h') == home_ui::INPUT_LEFT);
    CHECK(home_ui::map_key('d') == home_ui::INPUT_RIGHT);
    CHECK(home_ui::map_key('l') == home_ui::INPUT_RIGHT);
    return true;
}

bool navigation_never_dispatches() {
    static const home_ui::Input INPUTS[] = {home_ui::INPUT_UP, home_ui::INPUT_DOWN, home_ui::INPUT_LEFT,
                                            home_ui::INPUT_RIGHT};
    for (home_ui::Input input : INPUTS) {
        home_ui::State state = home_ui::initial_state();
        uint8_t action = 77;
        const home_ui::Effect effect = home_ui::transition(&state, input, &action);
        CHECK(effect == home_ui::EFFECT_NONE || effect == home_ui::EFFECT_REDRAW);
        CHECK(action == 77);
    }
    home_ui::State help = home_ui::initial_state(2);
    uint8_t action = 77;
    CHECK(home_ui::map_key('i') == home_ui::INPUT_HELP);
    CHECK(home_ui::transition(&help, home_ui::map_key('i'), &action) == home_ui::EFFECT_HELP);
    CHECK(help.selection == 2);
    CHECK(action == 77);
    CHECK(home_ui::map_key('?') == home_ui::INPUT_NONE);
    return true;
}

bool typography_and_layout_fit() {
    CHECK(home_ui::HEADER_HEIGHT + (home_ui::FOOTER_Y - home_ui::HEADER_HEIGHT) + home_ui::FOOTER_HEIGHT ==
          home_ui::SCREEN_HEIGHT);
    CHECK(home_ui::CARD_WIDTH * 2 + 4 + 10 == home_ui::SCREEN_WIDTH);
    CHECK(ui_type::text_width(inspector_fonts::Barlow18, "FM-1 Flasher", 0) <= 150);
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, "SD OK", 0) <= 50);
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, "NO SD", 0) <= 50);
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, home_ui::footer_text(), 0) <= 228);
    for (uint8_t item = 0; item < home_ui::ITEM_COUNT; ++item) {
        CHECK(ui_type::text_width(inspector_fonts::Barlow15, home_ui::label(item), 0) <= home_ui::CARD_LABEL_WIDTH);
    }
    char shortened[12];
    const int limit = ui_type::text_width(inspector_fonts::Barlow15, "Long...", 0);
    CHECK(ui_type::ellipsize(inspector_fonts::Barlow15, "Long Home Label", limit, shortened, sizeof shortened));
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, shortened, 0) <= limit);
    CHECK(strcmp(shortened + strlen(shortened) - 3, "...") == 0);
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
    run_test("initial selection", initial_selection);
    run_test("every directional movement", every_directional_movement);
    run_test("bounded without wrapping", bounded_without_wrapping);
    run_test("direct and normalized navigation", direct_and_normalized_navigation);
    run_test("enter and G0 selection", enter_and_g0_selection);
    run_test("number shortcuts and action mapping", number_shortcuts_and_action_mapping);
    run_test("legacy aliases are directional", legacy_aliases_are_directional);
    run_test("navigation never dispatches", navigation_never_dispatches);
    run_test("typography and layout fit", typography_and_layout_fit);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}