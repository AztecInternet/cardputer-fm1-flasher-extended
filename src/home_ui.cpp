#include "home_ui.h"

#include "ui_keys.h"

namespace home_ui {

namespace {

static const char *const LABELS[ITEM_COUNT] = {"Wi-Fi Hub", "SD Flash", "Rescue", "Advanced"};
static constexpr char FOOTER[] = ";,./ MOVE  ENTER  I:HELP";

}  // namespace

State initial_state(int selection) {
    State state;
    state.selection = selection >= 0 && selection < ITEM_COUNT ? static_cast<uint8_t>(selection) : 0;
    return state;
}

Input map_key(int key) {
    // Punctuation is interpreted as navigation only by the Home loop. The
    // global keyboard reader continues to return ordinary punctuation.
    if (key == ui_key::UP || key == ';' || key == 'w' || key == 'k') return INPUT_UP;
    if (key == ui_key::DOWN || key == '.' || key == 's' || key == 'j' || key == ' ') return INPUT_DOWN;
    if (key == ui_key::LEFT || key == ',' || key == 'a' || key == 'h') return INPUT_LEFT;
    if (key == ui_key::RIGHT || key == '/' || key == 'd' || key == 'l') return INPUT_RIGHT;
    if (key == '\n') return INPUT_SELECT;
    if (key == 'i') return INPUT_HELP;
    if (key >= '1' && key <= '4') return static_cast<Input>(INPUT_DIRECT_1 + key - '1');
    return INPUT_NONE;
}

Effect transition(State *state, Input input, uint8_t *action) {
    if (!state) return EFFECT_NONE;
    if (state->selection >= ITEM_COUNT) state->selection = 0;

    const uint8_t previous = state->selection;
    if (input == INPUT_UP && state->selection >= 2) state->selection -= 2;
    else if (input == INPUT_DOWN && state->selection < 2) state->selection += 2;
    else if (input == INPUT_LEFT && (state->selection & 1U)) state->selection--;
    else if (input == INPUT_RIGHT && !(state->selection & 1U)) state->selection++;
    else if (input == INPUT_HELP) return EFFECT_HELP;
    else if (input == INPUT_SELECT) {
        if (action) *action = state->selection;
        return EFFECT_SELECT;
    } else if (input >= INPUT_DIRECT_1 && input <= INPUT_DIRECT_4) {
        if (action) *action = static_cast<uint8_t>(input - INPUT_DIRECT_1);
        return EFFECT_SELECT;
    }
    return state->selection != previous ? EFFECT_REDRAW : EFFECT_NONE;
}

const char *label(uint8_t item) { return item < ITEM_COUNT ? LABELS[item] : ""; }

const char *footer_text() { return FOOTER; }

}  // namespace home_ui