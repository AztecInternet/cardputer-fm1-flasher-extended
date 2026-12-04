#pragma once

#include <stdint.h>

#include "contextual_ui.h"

namespace home_ui {

static constexpr uint8_t ITEM_COUNT = 4;
static constexpr int LIST_X = 6;
static constexpr int LIST_Y = 24;
static constexpr int ROW_WIDTH = 228;
static constexpr int ROW_HEIGHT = 21;
static constexpr int ROW_GAP = 0;
static constexpr int LABEL_X = 30;
static constexpr int LABEL_WIDTH = 198;

enum Input : uint8_t {
    INPUT_NONE = 0,
    INPUT_UP,
    INPUT_DOWN,
    INPUT_SELECT,
    INPUT_HELP,
};

enum Effect : uint8_t {
    EFFECT_NONE = 0,
    EFFECT_REDRAW,
    EFFECT_SELECT,
    EFFECT_HELP,
};

struct State {
    uint8_t selection = 0;
};

State initial_state(int selection = 0);
Input map_key(int key);
Input map_context_input(contextual_ui::Input input);
Effect transition(State *state, Input input, uint8_t *action = nullptr);
const char *label(uint8_t item);

}  // namespace home_ui