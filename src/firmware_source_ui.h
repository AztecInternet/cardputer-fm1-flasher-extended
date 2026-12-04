#pragma once

#include <stdint.h>

#include "contextual_ui.h"

namespace firmware_source_ui {

static constexpr uint8_t ITEM_COUNT = 2;

enum Effect : uint8_t {
    EFFECT_NONE = 0,
    EFFECT_REDRAW,
    EFFECT_SELECT,
    EFFECT_BACK,
};

struct State {
    uint8_t selection = 0;
};

State initial_state(int selection = 0);
Effect transition(State *state, contextual_ui::Input input, uint8_t *action = nullptr);
const char *label(uint8_t item);

}  // namespace firmware_source_ui