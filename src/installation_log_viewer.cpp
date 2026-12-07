#include "installation_log_viewer.h"

namespace installation_log_viewer {

State initial_state(uint32_t now_ms) {
    State state;
    state.marquee_started_ms = now_ms;
    return state;
}

void reset_marquee(State *state, uint32_t now_ms) {
    if (state) state->marquee_started_ms = now_ms;
}

bool move_normal(State *state, int delta, uint32_t line_count, uint32_t now_ms) {
    if (!state || state->mode != MODE_NORMAL || !line_count || !delta) return false;
    uint32_t next = state->selected_line;
    if (delta < 0) {
        if (!next) return false;
        --next;
    } else {
        if (next + 1 >= line_count) return false;
        ++next;
    }
    state->selected_line = next;
    if (next < state->first_visible_line) state->first_visible_line = next;
    if (next >= state->first_visible_line + VISIBLE_ROWS)
        state->first_visible_line = next - VISIBLE_ROWS + 1;
    reset_marquee(state, now_ms);
    return true;
}

bool move_wrapped(State *state, int delta, uint32_t line_count,
                  uint16_t current_segment_count, uint16_t previous_segment_count) {
    if (!state || state->mode != MODE_WRAPPED || !line_count || !delta) return false;
    if (!current_segment_count) current_segment_count = 1;
    if (delta > 0) {
        if (state->wrapped_segment + 1 < current_segment_count) {
            ++state->wrapped_segment;
            return true;
        }
        if (state->wrapped_line + 1 >= line_count) return false;
        ++state->wrapped_line;
        state->wrapped_segment = 0;
        return true;
    }
    if (state->wrapped_segment) {
        --state->wrapped_segment;
        return true;
    }
    if (!state->wrapped_line) return false;
    --state->wrapped_line;
    state->wrapped_segment = previous_segment_count ? previous_segment_count - 1 : 0;
    return true;
}

void toggle_mode(State *state, uint32_t line_count, uint32_t now_ms) {
    if (!state) return;
    if (state->mode == MODE_NORMAL) {
        state->mode = MODE_WRAPPED;
        state->wrapped_line = line_count && state->selected_line < line_count
                                  ? state->selected_line : 0;
        state->wrapped_segment = 0;
        return;
    }
    state->mode = MODE_NORMAL;
    state->selected_line = line_count && state->wrapped_line < line_count
                               ? state->wrapped_line : 0;
    state->first_visible_line = state->selected_line;
    if (line_count > VISIBLE_ROWS &&
        state->first_visible_line + VISIBLE_ROWS > line_count)
        state->first_visible_line = line_count - VISIBLE_ROWS;
    reset_marquee(state, now_ms);
}

int marquee_offset(const State &state, uint32_t now_ms, int text_width, int available_width) {
    if (state.mode != MODE_NORMAL || text_width <= available_width || available_width <= 0) return 0;
    const uint32_t elapsed = now_ms - state.marquee_started_ms;
    if (elapsed < MARQUEE_START_DELAY_MS) return 0;
    const uint32_t overflow = static_cast<uint32_t>(text_width - available_width);
    const uint32_t travel_ms = (overflow * 1000u + MARQUEE_PIXELS_PER_SECOND - 1u) /
                               MARQUEE_PIXELS_PER_SECOND;
    const uint32_t cycle_ms = MARQUEE_START_DELAY_MS + travel_ms + MARQUEE_END_PAUSE_MS;
    const uint32_t phase = cycle_ms ? elapsed % cycle_ms : 0;
    if (phase < MARQUEE_START_DELAY_MS) return 0;
    const uint32_t moving = phase - MARQUEE_START_DELAY_MS;
    if (moving >= travel_ms) return static_cast<int>(overflow);
    const uint32_t offset = moving * MARQUEE_PIXELS_PER_SECOND / 1000u;
    return static_cast<int>(offset < overflow ? offset : overflow);
}

uint16_t wrapped_segment_count(const ui_type::Font &font, const char *text, int maximum_width) {
    const uint16_t count = ui_type::wrapped_line_count(font, text ? text : "", maximum_width);
    return count ? count : 1;
}

bool wrapped_segment_at(const ui_type::Font &font, const char *text, int maximum_width,
                        uint16_t segment, char *output, size_t output_size) {
    if (!output || !output_size) return false;
    if ((!text || !text[0]) && segment == 0) {
        output[0] = 0;
        return true;
    }
    return ui_type::wrapped_line_at(font, text, maximum_width, segment, output, output_size);
}

contextual_ui::Actions actions(Mode mode) {
    return {"BACK", nullptr, mode == MODE_WRAPPED ? "UNWRAP" : "WRAP"};
}

}  // namespace installation_log_viewer