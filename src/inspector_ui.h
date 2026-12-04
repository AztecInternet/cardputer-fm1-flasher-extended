// Read-only Firmware Inspector shell for Cardputer ADV.
//
// The production adapter browses SD metadata and dispatches selected files to
// the bounded read-only inspection service. The existing fixed DEMO remains
// separate. Neither path runs preflight or exposes executable actions.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "inspection_presenter.h"
#include "sd_readonly_core.h"
#include "ui_typography.h"

namespace inspector_ui {

static constexpr uint8_t SECTION_COUNT = 4;
static constexpr uint8_t ENTRY_ITEM_COUNT = 3;
static constexpr uint8_t MAX_PARTS = 2;
static constexpr uint8_t DETAIL_VISIBLE_LINES = 4;
static constexpr uint8_t BROWSER_VISIBLE_ROWS = 4;

enum View : uint8_t {
    VIEW_ENTRY = 0,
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
    INPUT_RESCAN,
};

enum Effect : uint8_t {
    EFFECT_NONE = 0,
    EFFECT_REDRAW,
    EFFECT_EXIT,
    EFFECT_BROWSE_SD,
};

enum BrowserCategory : uint8_t {
    BROWSER_FIRMWARE = 0,
    BROWSER_OTHER_FILES,
    BROWSER_SCAN_ISSUES,
    BROWSER_CATEGORY_COUNT,
};

enum BrowserEffect : uint8_t {
    BROWSER_EFFECT_NONE = 0,
    BROWSER_EFFECT_REDRAW,
    BROWSER_EFFECT_SELECT,
    BROWSER_EFFECT_RESCAN,
    BROWSER_EFFECT_EXIT,
};

struct BrowserState {
    BrowserCategory category = BROWSER_FIRMWARE;
    uint16_t selection[2] = {};
    uint16_t first_visible[2] = {};
    uint8_t issue_scroll = 0;
};

enum FileMetadataStatus : uint8_t {
    FILE_METADATA_READY = 0,
    FILE_METADATA_UNAVAILABLE,
    FILE_METADATA_CHANGED,
};

struct FileMetadata {
    char name[sdreadonly::MAX_CATALOG_NAME] = {};
    char path[sdreadonly::MAX_CATALOG_PATH] = {};
    uint32_t catalog_size = 0;
    uint32_t current_size = 0;
    sdreadonly::ExtensionHint extension = sdreadonly::EXTENSION_OTHER;
    uint8_t root_index = 0;
    bool within_inspection_limit = false;
    FileMetadataStatus status = FILE_METADATA_UNAVAILABLE;
};

enum LiveView : uint8_t {
    LIVE_METADATA = 0,
    LIVE_RUNNING,
    LIVE_RESULTS,
    LIVE_FAILURE,
    LIVE_CANCELLED,
    LIVE_ROW_DETAIL,
    LIVE_COMPONENT_LIST,
    LIVE_COMPONENT_DETAIL,
    LIVE_COMPONENT_FIELD_DETAIL,
    LIVE_VIEW_COUNT,
};

enum LiveEffect : uint8_t {
    LIVE_EFFECT_NONE = 0,
    LIVE_EFFECT_REDRAW,
    LIVE_EFFECT_START_INSPECTION,
    LIVE_EFFECT_REQUEST_CANCEL,
    LIVE_EFFECT_BACK_TO_BROWSER,
};

struct LiveState {
    LiveView view = LIVE_METADATA;
    LiveView detail_return_view = LIVE_RESULTS;
    inspection_presenter::Section section = inspection_presenter::SECTION_FILE;
    uint8_t selection[inspection_presenter::SECTION_COUNT] = {};
    uint8_t first_visible[inspection_presenter::SECTION_COUNT] = {};
    uint16_t detail_scroll = 0;
    uint8_t component_selection = 0;
    uint8_t component_first_visible = 0;
    uint8_t component_detail_selection = 0;
    uint8_t component_detail_scroll = 0;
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
uint16_t browser_item_count(const BrowserState &state, const sdreadonly::FirmwareCatalog &catalog);
bool browser_selected_catalog_index(const BrowserState &state, const sdreadonly::FirmwareCatalog &catalog,
                                    uint16_t *catalog_index);
BrowserEffect browser_transition(BrowserState *state, const sdreadonly::FirmwareCatalog &catalog, Input input,
                                 uint16_t *selected_catalog_index = nullptr);
void browser_restore_selection(BrowserState *state, const sdreadonly::FirmwareCatalog &catalog, const char *path);
uint8_t catalog_issue_line_count(const sdreadonly::CatalogReport &report);
const char *browser_category_name(BrowserCategory category);
const char *extension_hint_name(sdreadonly::ExtensionHint extension);
const char *source_directory_name(uint8_t root_index);
void format_file_size(uint32_t bytes, char *output, size_t output_size);
bool make_file_metadata(const sdreadonly::CatalogEntry &entry, bool file_available, uint32_t current_size,
                        uint32_t maximum_size, FileMetadata *out);
const char *file_metadata_status_name(FileMetadataStatus status);
LiveState initial_live_state();
void live_inspection_finished(LiveState *state, const inspection::Result &result);
LiveEffect live_transition(LiveState *state, const inspection_presenter::Model *model, Input input,
                           uint16_t detail_line_count = 0);
uint8_t live_selected_row(const LiveState &state);
uint8_t live_first_visible_row(const LiveState &state);
inspection_presenter::ComponentAccessStatus live_selected_component_detail_row(
    const LiveState &state, const inspection_presenter::Model *model,
    inspection_presenter::Row *out);
uint16_t wrapped_text_line_count(const ui_type::Font &font, const char *text,
                                 int maximum_width);
bool wrapped_text_line_at(const ui_type::Font &font, const char *text, int maximum_width,
                          uint16_t index, char *output, size_t output_size);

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