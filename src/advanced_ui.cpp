#include "advanced_ui.h"

#include "ui_keys.h"

namespace advanced_ui {

namespace {

static const char *const LABELS[ITEM_COUNT] = {
    "USB Key Connection", "USB-MIDI Connection", "Raw SD Flash", "Firmware Hub", "PC Handoff",
    "USB Pin Test", "USB Pulse Test", "Firmware Inspector", "Install Firmware", "Home",
};

static const help_ui::HelpTopic TOPICS[ITEM_COUNT] = {
    {
        "USB Key",
        "Connect with the unit switched off, then switch it on while the Cardputer sends the existing USB key and "
        "starts the loader connection. Cancel if the cable or unit state is not correct; connection is not guaranteed.",
    },
    {
        "USB-MIDI",
        "Connect a powered-on unit over USB-C. The Cardputer sends the existing USB-MIDI soft key, waits for download "
        "mode and then starts the loader connection. Unlike USB Key, the unit begins switched on.",
    },
    {
        "SD Flash",
        "Open the existing SD firmware selection and flashing workflow for .fwsc or .bin files. File and device checks, "
        "warnings and safety confirmations still apply before any write.",
    },
    {
        "Wi-Fi Hub",
        "Open the firmware catalog browser and download interface. Catalog descriptions and downloads do not establish "
        "device compatibility and do not authorise flashing.",
    },
    {
        "PC Handoff",
        "Send the existing USB key to place the connected unit in download mode, then move the cable from the Cardputer "
        "to a PC while keeping the unit on. The PC must provide any later compatible host tooling.",
    },
    {
        "Pin Test",
        "Check the USB key pin states and report the measured high and low counts. Run this diagnostic only with nothing "
        "plugged into the Cardputer USB-C port.",
    },
    {
        "Pulse Test",
        "Run the existing three-second USB pulse diagnostic and report edge count, period and timing error. Run it only "
        "with nothing plugged into the Cardputer USB-C port.",
    },
    {
        "Inspector",
        "Open the read-only Firmware Inspector. It detects SD content first and reports bounded structure, integrity and "
        "recognition evidence. It does not connect to a device, run preflight or grant installation authority.",
    },
    {
        "Install Firmware",
        "Select and validate an FWSC package, calculate its actual SHA-256, identify the original FM-1 over read-only "
        "USB-MIDI and review legacy OTA suitability. A compatible package can be installed only after the final explicit "
        "confirmation; keep both devices powered and connected throughout.",
    },
    {
        "Home",
        "Return to the main Home menu. This leaves Advanced without starting a connection, diagnostic or firmware "
        "operation.",
    },
};

static void normalize(State *state) {
    if (state->selection >= ITEM_COUNT) state->selection = 0;
    const uint8_t maximum_first = ITEM_COUNT > VISIBLE_ROWS ? ITEM_COUNT - VISIBLE_ROWS : 0;
    if (state->first_visible > maximum_first) state->first_visible = maximum_first;
    if (state->selection < state->first_visible) state->first_visible = state->selection;
    if (state->selection >= state->first_visible + VISIBLE_ROWS) {
        state->first_visible = state->selection - VISIBLE_ROWS + 1;
    }
}

static uint8_t shortcut_action(Input input) {
    switch (input) {
        case INPUT_SHORTCUT_MIDI: return 1;
        case INPUT_SHORTCUT_SD: return 2;
        case INPUT_SHORTCUT_HUB: return 3;
        case INPUT_SHORTCUT_HANDOFF: return 4;
        case INPUT_SHORTCUT_PIN: return 5;
        case INPUT_SHORTCUT_PULSE: return 6;
        default: return ITEM_COUNT;
    }
}

}  // namespace

State initial_state(int selection) {
    State state;
    state.selection = selection >= 0 && selection < ITEM_COUNT ? static_cast<uint8_t>(selection) : 0;
    normalize(&state);
    return state;
}

Input map_key(int key) {
    if (key == '4') return INPUT_EXIT;
    if (key == '5') return INPUT_HELP;
    if (key == '6') return INPUT_SELECT;
    if (key == ui_key::UP || key == ';' || key == 'k') return INPUT_UP;
    if (key == ui_key::DOWN || key == '.' || key == 'j') return INPUT_DOWN;
    if (key == ui_key::LEFT || key == ',') return INPUT_LEFT;
    if (key == ui_key::RIGHT || key == '/') return INPUT_RIGHT;
    if (key == '\n') return INPUT_SELECT;
    if (key == 'i') return INPUT_HELP;
    if (key == 27) return INPUT_EXIT;
    if (key == 'm') return INPUT_SHORTCUT_MIDI;
    if (key == 'f') return INPUT_SHORTCUT_SD;
    if (key == 'w') return INPUT_SHORTCUT_HUB;
    if (key == 'h') return INPUT_SHORTCUT_HANDOFF;
    if (key == 'p') return INPUT_SHORTCUT_PIN;
    if (key == 't') return INPUT_SHORTCUT_PULSE;
    return INPUT_NONE;
}

Effect transition(State *state, Input input, uint8_t *action) {
    if (!state) return EFFECT_NONE;
    normalize(state);
    if (input == INPUT_UP && state->selection > 0) {
        state->selection--;
        normalize(state);
        return EFFECT_REDRAW;
    }
    if (input == INPUT_DOWN && state->selection + 1 < ITEM_COUNT) {
        state->selection++;
        normalize(state);
        return EFFECT_REDRAW;
    }
    if (input == INPUT_SELECT) {
        if (action) *action = state->selection;
        return EFFECT_SELECT;
    }
    if (input == INPUT_HELP) return EFFECT_HELP;
    if (input == INPUT_EXIT) return EFFECT_EXIT;
    const uint8_t direct = shortcut_action(input);
    if (direct < ITEM_COUNT) {
        if (action) *action = direct;
        return EFFECT_SELECT;
    }
    // Left and Right are deliberately no-ops in this vertical list.
    return EFFECT_NONE;
}

bool selection_visible(const State &state) {
    return state.selection >= state.first_visible && state.selection < state.first_visible + VISIBLE_ROWS;
}

bool has_above(const State &state) { return state.first_visible > 0; }

bool has_below(const State &state) { return state.first_visible + VISIBLE_ROWS < ITEM_COUNT; }

const char *label(uint8_t item) { return item < ITEM_COUNT ? LABELS[item] : ""; }

const help_ui::HelpTopic &help_topic(uint8_t item) { return TOPICS[item < ITEM_COUNT ? item : 0]; }

}  // namespace advanced_ui