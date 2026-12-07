#include "connected_device_ui.h"

#include <string.h>

namespace connected_device_ui {

namespace {

static const char *const LABELS[ITEM_COUNT] = {
    "Device information", "Flash backup", "Bootloader rescue", "Restart device",
};

static const char *const CLASSIFICATIONS[ITEM_COUNT] = {
    "READ ONLY", "SD WRITE", "DANGER", "SESSION",
};

static const help_ui::HelpTopic TOPICS[ITEM_COUNT] = {
    {
        "Device Information",
        "Show the identity already established by the connected loader session, including model evidence, flash chip, "
        "chip key and loader version. This operation does not erase or write the connected device.",
    },
    {
        "Flash Backup",
        "Read the complete connected flash into a numbered SD backup, verify it against the device CRC and read the "
        "saved file back. The connected flash is not modified, but the SD card is written.",
    },
    {
        "Bootloader Rescue",
        "Destructive FM-1 recovery. The existing rescue image, device identity, backup policy, protected top region, "
        "write plan, battery gate and final confirmation remain mandatory. Firmware, presets and settings may be erased.",
    },
    {
        "Restart Device",
        "Leave loader download mode and ask the connected unit to boot its installed firmware. This ends the current "
        "connected session and does not write flash contents.",
    },
};

void normalize(State *state) {
    if (state->selection >= ITEM_COUNT) state->selection = 0;
    const uint8_t maximum_first = ITEM_COUNT > VISIBLE_ROWS ? ITEM_COUNT - VISIBLE_ROWS : 0;
    if (state->first_visible > maximum_first) state->first_visible = maximum_first;
    if (state->selection < state->first_visible) state->first_visible = state->selection;
    if (state->selection >= state->first_visible + VISIBLE_ROWS) {
        state->first_visible = state->selection - VISIBLE_ROWS + 1;
    }
}

}  // namespace

State initial_state(int selection) {
    State state;
    state.selection = selection >= 0 && selection < ITEM_COUNT ? static_cast<uint8_t>(selection) : 0;
    normalize(&state);
    return state;
}

Effect transition(State *state, contextual_ui::Input input, Operation *operation,
                  bool operation_active) {
    if (!state) return EFFECT_NONE;
    normalize(state);
    if (input == contextual_ui::INPUT_UP && state->selection > 0) {
        state->selection--;
        normalize(state);
        return EFFECT_REDRAW;
    }
    if (input == contextual_ui::INPUT_DOWN && state->selection + 1 < ITEM_COUNT) {
        state->selection++;
        normalize(state);
        return EFFECT_REDRAW;
    }
    if (input == contextual_ui::INPUT_ACTION_CENTER || input == contextual_ui::INPUT_HELP)
        return EFFECT_DETAILS;
    if (input == contextual_ui::INPUT_ACTION_RIGHT || input == contextual_ui::INPUT_SELECT) {
        if (operation) *operation = static_cast<Operation>(state->selection);
        return EFFECT_SELECT;
    }
    if (input == contextual_ui::INPUT_ACTION_LEFT || input == contextual_ui::INPUT_BACK) {
        return operation_active ? EFFECT_NONE : EFFECT_EXIT;
    }
    return EFFECT_NONE;
}

bool selection_visible(const State &state) {
    return state.selection >= state.first_visible &&
           state.selection < state.first_visible + VISIBLE_ROWS;
}

bool has_above(const State &state) { return state.first_visible > 0; }

bool has_below(const State &state) {
    return state.first_visible + VISIBLE_ROWS < ITEM_COUNT;
}

const char *label(uint8_t item) { return item < ITEM_COUNT ? LABELS[item] : ""; }

const char *classification(uint8_t item) {
    return item < ITEM_COUNT ? CLASSIFICATIONS[item] : "";
}

bool destructive(Operation operation) { return operation == OPERATION_RESCUE; }

bool available(Operation operation, bool fm1_allowed) {
    if (operation == OPERATION_INFORMATION || operation == OPERATION_RESTART) return true;
    if (operation == OPERATION_BACKUP || operation == OPERATION_RESCUE) return fm1_allowed;
    return false;
}

const help_ui::HelpTopic &help_topic(uint8_t item) {
    return TOPICS[item < ITEM_COUNT ? item : 0];
}

TextBody text_body(const char *line1, const char *line2,
                   const char *line3, const char *line4) {
    TextBody body;
    const char *const fields[BODY_FIELD_LIMIT] = {line1, line2, line3, line4};
    for (uint8_t i = 0; i < BODY_FIELD_LIMIT; ++i) {
        if (fields[i] && fields[i][0]) body.fields[body.count++] = fields[i];
    }
    return body;
}

uint16_t wrapped_line_count(const ui_type::Font &font, const TextBody &body,
                            int maximum_width) {
    uint16_t total = 0;
    for (uint8_t i = 0; i < body.count; ++i) {
        const uint16_t count = ui_type::wrapped_line_count(font, body.fields[i], maximum_width);
        if (UINT16_MAX - total < count) return UINT16_MAX;
        total = static_cast<uint16_t>(total + count);
    }
    return total;
}

bool wrapped_line_at(const ui_type::Font &font, const TextBody &body,
                     int maximum_width, uint16_t line_index,
                     char *output, size_t output_size) {
    if (!output || !output_size) return false;
    output[0] = 0;
    for (uint8_t i = 0; i < body.count; ++i) {
        const uint16_t count = ui_type::wrapped_line_count(font, body.fields[i], maximum_width);
        if (line_index < count) {
            return ui_type::wrapped_line_at(font, body.fields[i], maximum_width,
                                            line_index, output, output_size);
        }
        line_index = static_cast<uint16_t>(line_index - count);
    }
    return false;
}

uint16_t maximum_scroll(uint16_t line_count, uint8_t visible_lines) {
    return line_count > visible_lines ? static_cast<uint16_t>(line_count - visible_lines) : 0;
}

bool scroll(TextViewport *viewport, int delta, uint16_t line_count,
            uint8_t visible_lines) {
    if (!viewport || !delta) return false;
    const uint16_t maximum = maximum_scroll(line_count, visible_lines);
    if (viewport->scroll > maximum) viewport->scroll = maximum;
    if (delta < 0) {
        if (!viewport->scroll) return false;
        --viewport->scroll;
        return true;
    }
    if (viewport->scroll >= maximum) return false;
    ++viewport->scroll;
    return true;
}

bool at_end(const TextViewport &viewport, uint16_t line_count,
            uint8_t visible_lines) {
    return viewport.scroll >= maximum_scroll(line_count, visible_lines);
}

bool set_detail(DetailSnapshot *snapshot, Operation operation,
                const char *title, const char *status,
                const char *line1, const char *line2,
                const char *line3, const char *line4) {
    if (!snapshot) return false;
    *snapshot = DetailSnapshot{};
    snapshot->operation = operation;
    bool complete = true;
    const auto copy = [&complete](char *output, size_t output_size, const char *value) {
        if (!output || !output_size) return;
        const char *source = value ? value : "";
        const size_t length = strlen(source);
        const size_t copied = length < output_size - 1 ? length : output_size - 1;
        memcpy(output, source, copied);
        output[copied] = 0;
        if (copied != length) complete = false;
    };
    copy(snapshot->title, sizeof snapshot->title, title);
    copy(snapshot->status, sizeof snapshot->status, status);
    const char *const fields[BODY_FIELD_LIMIT] = {line1, line2, line3, line4};
    for (uint8_t i = 0; i < BODY_FIELD_LIMIT; ++i) {
        if (!fields[i] || !fields[i][0]) continue;
        copy(snapshot->fields[snapshot->count],
             sizeof snapshot->fields[snapshot->count], fields[i]);
        ++snapshot->count;
    }
    snapshot->valid = complete && snapshot->count > 0;
    return snapshot->valid;
}

TextBody detail_body(const DetailSnapshot &snapshot) {
    TextBody body;
    if (!snapshot.valid) return body;
    for (uint8_t i = 0; i < snapshot.count && i < BODY_FIELD_LIMIT; ++i) {
        body.fields[body.count++] = snapshot.fields[i];
    }
    return body;
}

const DetailSnapshot *detail_for_operation(Operation operation,
                                           const DetailSnapshot &information,
                                           const DetailSnapshot &backup) {
    const DetailSnapshot *snapshot = nullptr;
    if (operation == OPERATION_INFORMATION) snapshot = &information;
    else if (operation == OPERATION_BACKUP) snapshot = &backup;
    return snapshot && snapshot->valid && snapshot->operation == operation ? snapshot : nullptr;
}

ConfirmationEffect confirmation_transition(ConfirmationState *state,
                                           contextual_ui::Input input, bool ready) {
    if (!state) return CONFIRM_NONE;
    if (input == contextual_ui::INPUT_ACTION_LEFT || input == contextual_ui::INPUT_BACK) {
        state->armed = false;
        state->release_required = false;
        return CONFIRM_BACK;
    }
    if (input == contextual_ui::INPUT_ACTION_CENTER || input == contextual_ui::INPUT_HELP)
        return CONFIRM_DETAILS;
    if (!ready) return CONFIRM_NONE;
    if (input != contextual_ui::INPUT_ACTION_RIGHT && input != contextual_ui::INPUT_SELECT)
        return CONFIRM_NONE;
    if (!state->armed) {
        state->armed = true;
        state->release_required = true;
        return CONFIRM_REDRAW;
    }
    if (state->release_required) return CONFIRM_NONE;
    return CONFIRM_EXECUTE;
}

void confirmation_released(ConfirmationState *state) {
    if (state && state->armed) state->release_required = false;
}

}  // namespace connected_device_ui