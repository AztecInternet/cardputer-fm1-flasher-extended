#include "wifi_ui.h"

#include <stdio.h>
#include <string.h>

#include "ui_keys.h"

namespace wifi_ui {

namespace {

void normalize(ListState *state, int count) {
    if (!state) return;
    if (count <= 0) {
        *state = ListState{};
        return;
    }
    if (state->selection >= count) state->selection = static_cast<uint8_t>(count - 1);
    const int maximum_first = count > VISIBLE_ROWS ? count - VISIBLE_ROWS : 0;
    if (state->first_visible > maximum_first) state->first_visible = static_cast<uint8_t>(maximum_first);
    if (state->selection < state->first_visible) state->first_visible = state->selection;
    if (state->selection >= state->first_visible + VISIBLE_ROWS) {
        state->first_visible = state->selection - VISIBLE_ROWS + 1;
    }
}

}  // namespace

Input map_key(int key) {
    if (key == '4' || key == 27) return INPUT_BACK;
    if (key == '5' || key == 'r' || key == 'R') return INPUT_RESCAN;
    if (key == '6' || key == '\n') return INPUT_SELECT;
    if (key == 't' || key == 'T') return INPUT_MANUAL;
    if (key == ui_key::UP || key == ';' || key == 'k' || key == ',') return INPUT_UP;
    if (key == ui_key::DOWN || key == '.' || key == 'j' || key == '/') return INPUT_DOWN;
    return INPUT_NONE;
}

bool move(ListState *state, int count, int delta) {
    if (!state || count <= 0 || delta == 0) return false;
    normalize(state, count);
    const uint8_t before = state->selection;
    if (delta < 0 && state->selection > 0) state->selection--;
    if (delta > 0 && state->selection + 1 < count) state->selection++;
    normalize(state, count);
    return state->selection != before;
}

bool selection_visible(const ListState &state) {
    return state.selection >= state.first_visible &&
           state.selection < state.first_visible + VISIBLE_ROWS;
}

bool has_above(const ListState &state) { return state.first_visible > 0; }

bool has_below(const ListState &state, int count) {
    return count > 0 && state.first_visible + VISIBLE_ROWS < count;
}

void format_network_meta(int32_t rssi, bool open, char *output, size_t output_size) {
    if (!output || output_size == 0) return;
    snprintf(output, output_size, "%ld %s", static_cast<long>(rssi), open ? "OPEN" : "LOCK");
}

void mask_password(size_t length, char *output, size_t output_size) {
    if (!output || output_size == 0) return;
    const size_t count = length < output_size - 1 ? length : output_size - 1;
    memset(output, '*', count);
    output[count] = 0;
}

}  // namespace wifi_ui