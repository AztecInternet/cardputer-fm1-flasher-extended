// Read-only Firmware Inspector demonstration shell for Cardputer ADV.
//
// This module presents fixed DEMO data only. It does not inspect files, access
// SD storage, recognise firmware, run preflight or expose executable actions.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace inspector_ui {

static constexpr uint8_t SECTION_COUNT = 4;
static constexpr uint8_t ENTRY_ITEM_COUNT = 3;
static constexpr uint8_t MAX_PARTS = 2;
static constexpr uint8_t DETAIL_VISIBLE_LINES = 4;

enum View : uint8_t {
    VIEW_ENTRY = 0,
    VIEW_BROWSE_PLACEHOLDER,
    VIEW_DEMO,
    VIEW_DETAIL,
    VIEW_ABOUT,
};

enum Section : uint8_t {
    SECTION_FILE = 0,
    SECTION_IDENTITY,
    SECTION_PARTS,
    SECTION_SAFETY,
};

enum Input : uint8_t {
    INPUT_NONE = 0,
    INPUT_LEFT,
    INPUT_RIGHT,
    INPUT_UP,
    INPUT_DOWN,
    INPUT_ENTER,
    INPUT_ESCAPE,
};

enum Effect : uint8_t {
    EFFECT_NONE = 0,
    EFFECT_REDRAW,
    EFFECT_EXIT,
};

enum DetailKind : uint8_t {
    DETAIL_NONE = 0,
    DETAIL_FILE,
    DETAIL_IDENTITY,
    DETAIL_PART,
    DETAIL_SAFETY,
};

struct State {
    View view = VIEW_ENTRY;
    Section section = SECTION_FILE;
    uint8_t entry_selection = 0;
    uint8_t section_selection[SECTION_COUNT] = {};
    uint8_t detail_scroll = 0;
    DetailKind detail = DETAIL_NONE;
    uint8_t detail_part = 0;
};

struct DemoPart {
    const char *label;
    const char *identifier;
    const char *type;
    const char *size;
    const char *role;
};

struct DemoFixture {
    bool demo_only;
    const char *file_name;
    const char *format;
    const char *size;
    const char *integrity;
    const char *device;
    const char *identity;
    const char *evidence;
    const char *identity_status;
    DemoPart parts[MAX_PARTS];
    const char *safety_status;
    const char *safety_summary;
};

const DemoFixture &demo_fixture();
State initial_state();
Effect transition(State *state, Input input);
uint8_t selection_count(Section section);
uint8_t detail_line_count(const State &state);
const char *section_name(Section section);
Input map_key(int key);

// Character-bounded shortening used before rendering labels. The output is
// always NUL-terminated when output_size is non-zero. Returns true if shortened.
bool truncate_label(const char *input, char *output, size_t output_size, size_t max_chars);

// The shell deliberately has no executable action model.
constexpr uint8_t executable_action_count() { return 0; }

#ifdef ARDUINO
// Runs until ESC is pressed on the Inspector entry screen.
void run();
#endif

}  // namespace inspector_ui