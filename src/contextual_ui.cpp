#include "contextual_ui.h"

#include "ui_keys.h"

namespace contextual_ui {

Input map_key(int key) {
    if (key == '4') return INPUT_ACTION_LEFT;
    if (key == '5') return INPUT_ACTION_CENTER;
    if (key == '6') return INPUT_ACTION_RIGHT;
    if (key == ui_key::UP || key == ';' || key == 'w' || key == 'k') return INPUT_UP;
    if (key == ui_key::DOWN || key == '.' || key == 's' || key == 'j' || key == ' ') return INPUT_DOWN;
    if (key == ui_key::LEFT || key == ',' || key == 'a' || key == 'h') return INPUT_LEFT;
    if (key == ui_key::RIGHT || key == '/' || key == 'd' || key == 'l') return INPUT_RIGHT;
    if (key == '\n') return INPUT_SELECT;
    if (key == 27) return INPUT_BACK;
    if (key == 'i') return INPUT_HELP;
    return INPUT_NONE;
}

bool action_available(const Actions &actions, Input input) {
    if (input == INPUT_ACTION_LEFT) return actions.left && actions.left[0];
    if (input == INPUT_ACTION_CENTER) return actions.center && actions.center[0];
    if (input == INPUT_ACTION_RIGHT) return actions.right && actions.right[0];
    return false;
}

const char *action_label(const Actions &actions, uint8_t index) {
    if (index == 0) return actions.left;
    if (index == 1) return actions.center;
    if (index == 2) return actions.right;
    return nullptr;
}

}  // namespace contextual_ui