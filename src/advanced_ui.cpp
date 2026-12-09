#include "advanced_ui.h"

#include "ui_keys.h"

namespace advanced_ui {

namespace {

static const char *const ADVANCED_LABELS[ADVANCED_ITEM_COUNT] = {
    "USB Key Connection", "USB-MIDI Connection", "Raw SD Flash",
    "Firmware Inspector", "PC Handoff", "Diagnostics",
};

static const Action ADVANCED_ACTIONS[ADVANCED_ITEM_COUNT] = {
    ACTION_USB_KEY, ACTION_USB_MIDI, ACTION_RAW_SD_FLASH,
    ACTION_FIRMWARE_INSPECTOR, ACTION_PC_HANDOFF, ACTION_DIAGNOSTICS,
};

static const char *const DIAGNOSTIC_LABELS[DIAGNOSTIC_ITEM_COUNT] = {
    "FM-1 Identity & OTA", "USB Pin Test", "USB Pulse Test", "Console & Logs",
};

static const Action DIAGNOSTIC_ACTIONS[DIAGNOSTIC_ITEM_COUNT] = {
    ACTION_FM1_IDENTITY, ACTION_USB_PIN_TEST, ACTION_USB_PULSE_TEST, ACTION_CONSOLE_LOGS,
};

static const help_ui::HelpTopic ADVANCED_TOPICS[ADVANCED_ITEM_COUNT] = {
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
        "Open the Advanced raw BIN workflow. FWSC packages use Install Firmware instead. Content checks, mandatory "
        "backup, protected ranges, warnings and safety confirmations still apply before any raw write.",
    },
    {
        "Inspector",
        "Switch categories or result sections.\n\n"
        "Scroll through files and information.\n\n"
        "4: Back or Cancel.\n5: View Details.\n6: Inspect or Open.\n\n"
        "Inspector is read-only. It cannot modify files or install firmware.",
        true,
    },
    {
        "PC Handoff",
        "Send the existing USB key to place the connected unit in download mode, then move the cable from the Cardputer "
        "to a PC while keeping the unit on. The PC must provide any later compatible host tooling.",
    },
    {
        "Diagnostics",
        "Open specialist read-only and electrical diagnostics: FM-1 identity and OTA capability, USB pin and pulse tests, "
        "and the existing in-memory diagnostic console. These tools do not install firmware.",
    },
};

static const help_ui::HelpTopic DIAGNOSTIC_TOPICS[DIAGNOSTIC_ITEM_COUNT] = {
    {
        "FM-1 Identity",
        "Run the existing read-only USB-MIDI identity and OTA capability query using commands 0x11 and 0x31. It reports "
        "observed capability values but does not enter download mode, erase or write firmware.",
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
        "Console & Logs",
        "Open the recent in-memory diagnostic console or browse retained per-operation logs from the SD card. "
        "Viewing logs does not start a connection, diagnostic or firmware operation.",
    },
};

static Action action_for(Menu menu, uint8_t item) {
    if (menu == MENU_DIAGNOSTICS) {
        return item < DIAGNOSTIC_ITEM_COUNT ? DIAGNOSTIC_ACTIONS[item] : ACTION_NONE;
    }
    return item < ADVANCED_ITEM_COUNT ? ADVANCED_ACTIONS[item] : ACTION_NONE;
}

static void normalize(State *state) {
    if (state->menu != MENU_ADVANCED && state->menu != MENU_DIAGNOSTICS) state->menu = MENU_ADVANCED;
    const uint8_t count = item_count(state->menu);
    if (state->selection >= count) state->selection = 0;
    const uint8_t maximum_first = count > VISIBLE_ROWS ? count - VISIBLE_ROWS : 0;
    if (state->first_visible > maximum_first) state->first_visible = maximum_first;
    if (state->selection < state->first_visible) state->first_visible = state->selection;
    if (state->selection >= state->first_visible + VISIBLE_ROWS) {
        state->first_visible = state->selection - VISIBLE_ROWS + 1;
    }
}

static Action shortcut_action(Input input) {
    switch (input) {
        case INPUT_SHORTCUT_MIDI: return ACTION_USB_MIDI;
        case INPUT_SHORTCUT_SD: return ACTION_RAW_SD_FLASH;
        case INPUT_SHORTCUT_HANDOFF: return ACTION_PC_HANDOFF;
        case INPUT_SHORTCUT_PIN: return ACTION_USB_PIN_TEST;
        case INPUT_SHORTCUT_PULSE: return ACTION_USB_PULSE_TEST;
        case INPUT_SHORTCUT_IDENTITY: return ACTION_FM1_IDENTITY;
        default: return ACTION_NONE;
    }
}

}  // namespace

State initial_state(int selection) {
    State state;
    state.selection = selection >= 0 && selection < ADVANCED_ITEM_COUNT ? static_cast<uint8_t>(selection) : 0;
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
    if (key == 'h') return INPUT_SHORTCUT_HANDOFF;
    if (key == 'p') return INPUT_SHORTCUT_PIN;
    if (key == 't') return INPUT_SHORTCUT_PULSE;
    if (key == 'd') return INPUT_SHORTCUT_IDENTITY;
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
    if (input == INPUT_DOWN && state->selection + 1 < item_count(state->menu)) {
        state->selection++;
        normalize(state);
        return EFFECT_REDRAW;
    }
    if (input == INPUT_SELECT) {
        const Action selected = action_for(state->menu, state->selection);
        if (selected == ACTION_DIAGNOSTICS) {
            state->menu = MENU_DIAGNOSTICS;
            state->selection = 0;
            state->first_visible = 0;
            return EFFECT_REDRAW;
        }
        if (action) *action = selected;
        return EFFECT_SELECT;
    }
    if (input == INPUT_HELP) return EFFECT_HELP;
    if (input == INPUT_EXIT) {
        if (state->menu == MENU_DIAGNOSTICS) {
            state->menu = MENU_ADVANCED;
            state->selection = ADVANCED_ITEM_COUNT - 1;
            normalize(state);
            return EFFECT_REDRAW;
        }
        return EFFECT_EXIT;
    }
    const Action direct = shortcut_action(input);
    if (direct != ACTION_NONE) {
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

bool has_below(const State &state) { return state.first_visible + VISIBLE_ROWS < item_count(state.menu); }

uint8_t item_count(Menu menu) {
    return menu == MENU_DIAGNOSTICS ? DIAGNOSTIC_ITEM_COUNT : ADVANCED_ITEM_COUNT;
}

const char *title(Menu menu) { return menu == MENU_DIAGNOSTICS ? "Diagnostics" : "Advanced"; }

const char *label(Menu menu, uint8_t item) {
    if (menu == MENU_DIAGNOSTICS) {
        return item < DIAGNOSTIC_ITEM_COUNT ? DIAGNOSTIC_LABELS[item] : "";
    }
    return item < ADVANCED_ITEM_COUNT ? ADVANCED_LABELS[item] : "";
}

const help_ui::HelpTopic &help_topic(Menu menu, uint8_t item) {
    if (menu == MENU_DIAGNOSTICS) {
        return DIAGNOSTIC_TOPICS[item < DIAGNOSTIC_ITEM_COUNT ? item : 0];
    }
    return ADVANCED_TOPICS[item < ADVANCED_ITEM_COUNT ? item : 0];
}

}  // namespace advanced_ui