#pragma once

#include <stdint.h>

#include "help_ui.h"

namespace advanced_ui {

static constexpr uint8_t ADVANCED_ITEM_COUNT = 8;
static constexpr uint8_t DIAGNOSTIC_ITEM_COUNT = 4;
static constexpr uint8_t VISIBLE_ROWS = 3;
static constexpr int LIST_Y = 27;
static constexpr int ROW_HEIGHT = 25;
static constexpr int ROW_GAP = 2;
static constexpr int LABEL_WIDTH = 216;

enum Menu : uint8_t {
    MENU_ADVANCED = 0,
    MENU_DIAGNOSTICS,
};

enum Action : uint8_t {
    ACTION_NONE = 0,
    ACTION_USB_KEY,
    ACTION_USB_MIDI,
    ACTION_RAW_SD_FLASH,
    ACTION_FIRMWARE_INSPECTOR,
    ACTION_PC_HANDOFF,
    ACTION_DIAGNOSTICS,
    ACTION_FM1_IDENTITY,
    ACTION_USB_PIN_TEST,
    ACTION_USB_PULSE_TEST,
    ACTION_CONSOLE_LOGS,
    ACTION_ABOUT,
    ACTION_LICENCE,
};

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
    INPUT_SHORTCUT_HANDOFF,
    INPUT_SHORTCUT_PIN,
    INPUT_SHORTCUT_PULSE,
    INPUT_SHORTCUT_IDENTITY,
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
    Menu menu = MENU_ADVANCED;
};

const help_ui::HelpTopic &document_topic(Action action);

State initial_state(int selection = 0);
Input map_key(int key);
Effect transition(State *state, Input input, uint8_t *action = nullptr);
bool selection_visible(const State &state);
bool has_above(const State &state);
bool has_below(const State &state);
uint8_t item_count(Menu menu);
const char *title(Menu menu);
const char *label(Menu menu, uint8_t item);
const help_ui::HelpTopic &help_topic(Menu menu, uint8_t item);

}  // namespace advanced_ui