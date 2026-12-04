#include "sd_firmware_browser_ui.h"

namespace sd_firmware_browser_ui {

namespace {

void normalize(State *state, uint16_t item_count) {
    if (!state) return;
    if (!item_count) {
        *state = State{};
        return;
    }
    if (state->selection >= item_count) state->selection = item_count - 1;
    const uint16_t maximum_first = item_count > VISIBLE_ROWS ? item_count - VISIBLE_ROWS : 0;
    if (state->first_visible > maximum_first) state->first_visible = maximum_first;
    if (state->selection < state->first_visible) state->first_visible = state->selection;
    if (state->selection >= state->first_visible + VISIBLE_ROWS)
        state->first_visible = state->selection - VISIBLE_ROWS + 1;
}

}  // namespace

State initial_state(uint16_t item_count, uint16_t selection) {
    State state;
    state.selection = selection;
    normalize(&state, item_count);
    return state;
}

Effect transition(State *state, uint16_t item_count, contextual_ui::Input input,
                  uint16_t *selected_index) {
    if (!state) return EFFECT_NONE;
    normalize(state, item_count);
    const State previous = *state;
    if ((input == contextual_ui::INPUT_UP || input == contextual_ui::INPUT_LEFT) && state->selection > 0)
        --state->selection;
    else if ((input == contextual_ui::INPUT_DOWN || input == contextual_ui::INPUT_RIGHT) &&
             state->selection + 1 < item_count)
        ++state->selection;
    else if (input == contextual_ui::INPUT_BACK || input == contextual_ui::INPUT_ACTION_LEFT)
        return EFFECT_BACK;
    else if (item_count && input == contextual_ui::INPUT_ACTION_CENTER) {
        if (selected_index) *selected_index = state->selection;
        return EFFECT_DETAILS;
    }
    else if (item_count && (input == contextual_ui::INPUT_SELECT || input == contextual_ui::INPUT_ACTION_RIGHT)) {
        if (selected_index) *selected_index = state->selection;
        return EFFECT_SELECT;
    }
    normalize(state, item_count);
    return state->selection != previous.selection || state->first_visible != previous.first_visible
               ? EFFECT_REDRAW : EFFECT_NONE;
}

bool selection_visible(const State &state, uint16_t item_count) {
    return item_count && state.selection < item_count && state.selection >= state.first_visible &&
           state.selection < state.first_visible + VISIBLE_ROWS;
}

uint16_t maximum_detail_scroll(uint16_t line_count) {
    return line_count > DETAIL_VISIBLE_LINES ? line_count - DETAIL_VISIBLE_LINES : 0;
}

DetailEffect detail_transition(DetailState *state, uint16_t line_count, contextual_ui::Input input) {
    if (!state) return DETAIL_EFFECT_NONE;
    const uint16_t maximum = maximum_detail_scroll(line_count);
    if (state->scroll > maximum) state->scroll = maximum;
    if ((input == contextual_ui::INPUT_UP || input == contextual_ui::INPUT_LEFT) && state->scroll > 0) {
        --state->scroll;
        return DETAIL_EFFECT_REDRAW;
    }
    if ((input == contextual_ui::INPUT_DOWN || input == contextual_ui::INPUT_RIGHT) && state->scroll < maximum) {
        ++state->scroll;
        return DETAIL_EFFECT_REDRAW;
    }
    if (input == contextual_ui::INPUT_BACK || input == contextual_ui::INPUT_ACTION_LEFT)
        return DETAIL_EFFECT_BACK;
    return DETAIL_EFFECT_NONE;
}

const char *file_type_hint(sdreadonly::ExtensionHint extension) {
    if (extension == sdreadonly::EXTENSION_FWSC) return "FWSC (extension hint)";
    if (extension == sdreadonly::EXTENSION_UFW) return "UFW (extension hint)";
    if (extension == sdreadonly::EXTENSION_BIN) return "BIN (extension hint)";
    return "Unknown extension";
}

}  // namespace sd_firmware_browser_ui