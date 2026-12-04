#pragma once

#include <stdint.h>

#include "contextual_ui.h"
#include "sd_readonly_core.h"

namespace sd_firmware_browser_ui {

static constexpr uint8_t VISIBLE_ROWS = 3;
static constexpr int LIST_X = 5;
static constexpr int LIST_Y = 27;
static constexpr int ROW_WIDTH = 230;
static constexpr int ROW_HEIGHT = 26;
static constexpr int ROW_GAP = 1;
static constexpr uint8_t DETAIL_VISIBLE_LINES = 3;

enum Effect : uint8_t {
    EFFECT_NONE = 0,
    EFFECT_REDRAW,
    EFFECT_SELECT,
    EFFECT_DETAILS,
    EFFECT_BACK,
};

struct State {
    uint16_t selection = 0;
    uint16_t first_visible = 0;
};

enum DetailEffect : uint8_t {
    DETAIL_EFFECT_NONE = 0,
    DETAIL_EFFECT_REDRAW,
    DETAIL_EFFECT_BACK,
};

struct DetailState {
    uint16_t scroll = 0;
};

State initial_state(uint16_t item_count, uint16_t selection = 0);
Effect transition(State *state, uint16_t item_count, contextual_ui::Input input,
                  uint16_t *selected_index = nullptr);
bool selection_visible(const State &state, uint16_t item_count);
DetailEffect detail_transition(DetailState *state, uint16_t line_count, contextual_ui::Input input);
uint16_t maximum_detail_scroll(uint16_t line_count);
const char *file_type_hint(sdreadonly::ExtensionHint extension);

}  // namespace sd_firmware_browser_ui