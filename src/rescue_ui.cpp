#include "rescue_ui.h"

namespace rescue_ui {

int map_soft_key(int key, const Actions &actions) {
    if (key == '4') return actions.left;
    if (key == '5') return actions.center;
    if (key == '6') return actions.right;
    return key;
}

const char *label_for_key(int key) {
    if (key == 27) return "BACK";
    if (key == '\n') return "NEXT";
    if (key == 'v') return "DETAILS";
    if (key == '7') return "RETRY";
    if (key == 'c') return "NEXT";
    if (key == 'y') return "RESCUE";
    return nullptr;
}

}  // namespace rescue_ui