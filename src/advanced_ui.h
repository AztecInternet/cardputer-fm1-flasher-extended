#pragma once

#include <stdint.h>

#include "help_ui.h"

namespace advanced_ui {

static constexpr uint8_t ITEM_COUNT = 10;
static constexpr uint8_t VISIBLE_ROWS = 3;
static constexpr int LIST_Y = 27;
static constexpr int ROW_HEIGHT = 25;
static constexpr int ROW_GAP = 2;
static constexpr int LABEL_WIDTH = 216;

enum Input : uint8_t {
    INPUT_NONE = 0,
    INPUT_UP,
    INPUT_DOWN,
    INPUT_LEFT,
    INPUT_RIGHT,
    INPUT_SELECT,
    INPUT_HELP,
    INPUT_EXIT,
    INPUT_SHORTCUT_MIDI,
    INPUT_SHORTCUT_SD,
    INPUT_SHORTCUT_HUB,
    INPUT_SHORTCUT_HANDOFF,
    INPUT_SHORTCUT_PIN,
    INPUT_SHORTCUT_PULSE,
};

enum Effect : uint8_t {
    EFFECT_NONE = 0,
    EFFECT_REDRAW,
    EFFECT_SELECT,
    EFFECT_HELP,
    EFFECT_EXIT,
};

struct State {
    uint8_t selection = 0;
    uint8_t first_visible = 0;
};

State initial_state(int selection = 0);
Input map_key(int key);
Effect transition(State *state, Input input, uint8_t *action = nullptr);
bool selection_visible(const State &state);
bool has_above(const State &state);
bool has_below(const State &state);
const char *label(uint8_t item);
const help_ui::HelpTopic &help_topic(uint8_t item);

}  // namespace advanced_ui