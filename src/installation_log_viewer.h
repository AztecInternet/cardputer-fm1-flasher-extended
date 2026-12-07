#pragma once

#include <stddef.h>
#include <stdint.h>

#include "contextual_ui.h"
#include "ui_typography.h"

namespace installation_log_viewer {

static constexpr uint8_t VISIBLE_ROWS = 4;
static constexpr uint32_t MARQUEE_START_DELAY_MS = 1000;
static constexpr uint32_t MARQUEE_END_PAUSE_MS = 1500;
static constexpr uint16_t MARQUEE_PIXELS_PER_SECOND = 24;

enum Mode : uint8_t {
    MODE_NORMAL = 0,
    MODE_WRAPPED,
};

struct State {
    Mode mode = MODE_NORMAL;
    uint32_t selected_line = 0;
    uint32_t first_visible_line = 0;
    uint32_t wrapped_line = 0;
    uint16_t wrapped_segment = 0;
    uint32_t marquee_started_ms = 0;
};

State initial_state(uint32_t now_ms = 0);
bool move_normal(State *state, int delta, uint32_t line_count, uint32_t now_ms);
bool move_wrapped(State *state, int delta, uint32_t line_count,
                  uint16_t current_segment_count, uint16_t previous_segment_count = 0);
void toggle_mode(State *state, uint32_t line_count, uint32_t now_ms);
void reset_marquee(State *state, uint32_t now_ms);
int marquee_offset(const State &state, uint32_t now_ms, int text_width, int available_width);
uint16_t wrapped_segment_count(const ui_type::Font &font, const char *text, int maximum_width);
bool wrapped_segment_at(const ui_type::Font &font, const char *text, int maximum_width,
                        uint16_t segment, char *output, size_t output_size);
contextual_ui::Actions actions(Mode mode);

}  // namespace installation_log_viewer