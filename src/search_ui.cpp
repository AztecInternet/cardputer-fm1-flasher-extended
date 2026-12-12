#include "search_ui.h"

#include <string.h>

namespace search_ui {

State initial_state(char *text, size_t capacity) {
    State state;
    state.text = text;
    state.capacity = capacity;
    if (!text || capacity == 0) return state;
    text[capacity - 1] = 0;
    state.length = strlen(text);
    return state;
}

Effect apply_key(State *state, int key, bool enter, bool backspace, bool escape, bool clear) {
    if (!state || !state->text || state->capacity == 0) return EFFECT_NONE;
    if (escape) return EFFECT_CANCEL;
    if (enter) return EFFECT_ACCEPT;
    if (clear) {
        if (state->length == 0) return EFFECT_NONE;
        state->length = 0;
        state->text[0] = 0;
        return EFFECT_REDRAW;
    }
    if (backspace) {
        if (state->length == 0) return EFFECT_NONE;
        state->text[--state->length] = 0;
        return EFFECT_REDRAW;
    }
    if (key >= 32 && key < 127 && state->length + 1 < state->capacity) {
        state->text[state->length++] = static_cast<char>(key);
        state->text[state->length] = 0;
        return EFFECT_REDRAW;
    }
    return EFFECT_NONE;
}

}  // namespace search_ui