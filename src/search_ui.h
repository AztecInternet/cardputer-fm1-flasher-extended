#pragma once

#include <stddef.h>
#include <stdint.h>

namespace search_ui {

enum Effect : uint8_t {
    EFFECT_NONE = 0,
    EFFECT_REDRAW,
    EFFECT_ACCEPT,
    EFFECT_CANCEL,
};

struct State {
    char *text = nullptr;
    size_t capacity = 0;
    size_t length = 0;
};

State initial_state(char *text, size_t capacity);
Effect apply_key(State *state, int key, bool enter, bool backspace, bool escape,
                 bool clear = false);

}  // namespace search_ui