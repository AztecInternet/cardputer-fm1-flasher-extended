#pragma once

#include <stdint.h>

namespace home_ui {

static constexpr uint8_t ITEM_COUNT = 4;
static constexpr int SCREEN_WIDTH = 240;
static constexpr int SCREEN_HEIGHT = 135;
static constexpr int HEADER_HEIGHT = 24;
static constexpr int FOOTER_Y = 116;
static constexpr int FOOTER_HEIGHT = 19;
static constexpr int CARD_WIDTH = 113;
static constexpr int CARD_HEIGHT = 41;
static constexpr int CARD_LABEL_WIDTH = 74;

enum Input : uint8_t {
    INPUT_NONE = 0,
    INPUT_LEFT,
    INPUT_RIGHT,
    INPUT_UP,
    INPUT_DOWN,
    INPUT_SELECT,
    INPUT_HELP,
    INPUT_DIRECT_1,
    INPUT_DIRECT_2,
    INPUT_DIRECT_3,
    INPUT_DIRECT_4,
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
Effect transition(State *state, Input input, uint8_t *action = nullptr);
const char *label(uint8_t item);
const char *footer_text();

}  // namespace home_ui