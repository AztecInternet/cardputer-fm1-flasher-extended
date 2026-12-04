#include "firmware_source_ui.h"

namespace firmware_source_ui {

namespace {

static const char *const LABELS[ITEM_COUNT] = {"SD Card", "Firmware Hub"};

}  // namespace

State initial_state(int selection) {
    State state;
    state.selection = selection >= 0 && selection < ITEM_COUNT ? static_cast<uint8_t>(selection) : 0;
    return state;
}

Effect transition(State *state, contextual_ui::Input input, uint8_t *action) {
    if (!state) return EFFECT_NONE;
    if (state->selection >= ITEM_COUNT) state->selection = 0;
    const uint8_t previous = state->selection;
    if ((input == contextual_ui::INPUT_UP || input == contextual_ui::INPUT_LEFT) && state->selection > 0)
        --state->selection;
    else if ((input == contextual_ui::INPUT_DOWN || input == contextual_ui::INPUT_RIGHT) &&
             state->selection + 1 < ITEM_COUNT)
        ++state->selection;
    else if (input == contextual_ui::INPUT_BACK || input == contextual_ui::INPUT_ACTION_LEFT)
        return EFFECT_BACK;
    else if (input == contextual_ui::INPUT_SELECT || input == contextual_ui::INPUT_ACTION_RIGHT) {
        if (action) *action = state->selection;
        return EFFECT_SELECT;
    }
    return state->selection != previous ? EFFECT_REDRAW : EFFECT_NONE;
}

const char *label(uint8_t item) { return item < ITEM_COUNT ? LABELS[item] : ""; }

}  // namespace firmware_source_ui