#include "home_ui.h"

#include "ui_keys.h"

namespace home_ui {

namespace {

static const char *const LABELS[ITEM_COUNT] = {"Install Firmware", "Rescue", "Advanced", "Settings"};

}  // namespace

State initial_state(int selection) {
    State state;
    state.selection = selection >= 0 && selection < ITEM_COUNT ? static_cast<uint8_t>(selection) : 0;
    return state;
}

Input map_key(int key) {
    return map_context_input(contextual_ui::map_key(key));
}

Input map_context_input(contextual_ui::Input input) {
    if (input == contextual_ui::INPUT_UP || input == contextual_ui::INPUT_LEFT) return INPUT_UP;
    if (input == contextual_ui::INPUT_DOWN || input == contextual_ui::INPUT_RIGHT) return INPUT_DOWN;
    if (input == contextual_ui::INPUT_SELECT || input == contextual_ui::INPUT_ACTION_RIGHT) return INPUT_SELECT;
    if (input == contextual_ui::INPUT_HELP || input == contextual_ui::INPUT_ACTION_LEFT) return INPUT_HELP;
    return INPUT_NONE;
}

Effect transition(State *state, Input input, uint8_t *action) {
    if (!state) return EFFECT_NONE;
    if (state->selection >= ITEM_COUNT) state->selection = 0;

    const uint8_t previous = state->selection;
    if (input == INPUT_UP && state->selection > 0) state->selection--;
    else if (input == INPUT_DOWN && state->selection + 1 < ITEM_COUNT) state->selection++;
    else if (input == INPUT_HELP) return EFFECT_HELP;
    else if (input == INPUT_SELECT) {
        if (action) *action = state->selection;
        return EFFECT_SELECT;
    }
    return state->selection != previous ? EFFECT_REDRAW : EFFECT_NONE;
}

const char *label(uint8_t item) { return item < ITEM_COUNT ? LABELS[item] : ""; }

}  // namespace home_ui