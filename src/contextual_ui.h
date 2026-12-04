#pragma once

#include <stdint.h>

namespace contextual_ui {

static constexpr int SCREEN_WIDTH = 240;
static constexpr int SCREEN_HEIGHT = 135;
static constexpr int HEADER_HEIGHT = 24;
static constexpr int ACTION_Y = 109;
static constexpr int ACTION_HEIGHT = 26;
static constexpr int ACTION_WIDTH = 80;
static constexpr int ACTION_LABEL_Y = 110;
static constexpr int ACTION_ARROW_Y = 128;
static constexpr int ACTION_ARROW_X[3] = {69, 122, 176};
static constexpr int ACTION_LABEL_CENTER_X[3] = {40, 120, 200};
static constexpr int ACTION_LABEL_MAX_WIDTH = 76;

enum Input : uint8_t {
    INPUT_NONE = 0,
    INPUT_UP,
    INPUT_DOWN,
    INPUT_LEFT,
    INPUT_RIGHT,
    INPUT_SELECT,
    INPUT_BACK,
    INPUT_HELP,
    INPUT_ACTION_LEFT,
    INPUT_ACTION_CENTER,
    INPUT_ACTION_RIGHT,
};

struct Actions {
    const char *left = nullptr;
    const char *center = nullptr;
    const char *right = nullptr;
};

Input map_key(int key);
bool action_available(const Actions &actions, Input input);
const char *action_label(const Actions &actions, uint8_t index);

}  // namespace contextual_ui