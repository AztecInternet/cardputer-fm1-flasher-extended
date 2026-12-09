// Read-only Firmware Inspector shell for Cardputer ADV.
//
// The production adapter browses SD metadata and dispatches selected files to
// the bounded read-only inspection service. It does not run preflight or expose
// executable actions.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "inspection_presenter.h"
#include "sd_firmware_browser_ui.h"
#include "sd_readonly_core.h"
#include "ui_typography.h"

namespace inspector_ui {

static constexpr uint8_t DETAIL_VISIBLE_LINES = 4;
static constexpr uint8_t BROWSER_VISIBLE_ROWS = 4;

enum Section : uint8_t {
    SECTION_OVERVIEW = 0,
    SECTION_INTEGRITY,
    SECTION_CONTENTS,
    SECTION_COMPATIBILITY,
    SECTION_TECHNICAL,
    SECTION_COUNT,
};

enum ResultClassification : uint8_t {
    RESULT_RECOGNISED = 0,
    RESULT_UNRECOGNISED,
    RESULT_DAMAGED,
    RESULT_UNSUPPORTED,
    RESULT_INCOMPLETE,
    RESULT_CANCELLED,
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
    INPUT_DETAILS,
};

enum BrowserCategory : uint8_t {
    BROWSER_FIRMWARE = 0,
    BROWSER_RAW_IMAGES,
    BROWSER_OTHER_FILES,
    BROWSER_SCAN_ISSUES,
    BROWSER_CATEGORY_COUNT,
};

enum BrowserEffect : uint8_t {
    BROWSER_EFFECT_NONE = 0,
    BROWSER_EFFECT_REDRAW,
    BROWSER_EFFECT_SELECT,
    BROWSER_EFFECT_DETAILS,
    BROWSER_EFFECT_RESCAN,
    BROWSER_EFFECT_CHANGE_CATEGORY,
    BROWSER_EFFECT_NEXT_PAGE,
    BROWSER_EFFECT_PREVIOUS_PAGE,
    BROWSER_EFFECT_EXIT,
};

struct BrowserState {
    BrowserCategory category = BROWSER_FIRMWARE;
    sd_firmware_browser_ui::State files[3] = {};
    char page_cursor[3][sdreadonly::MAX_CATALOG_PATH] = {};
    char selected_path[3][sdreadonly::MAX_CATALOG_PATH] = {};
    sdreadonly::CatalogReport reports[3] = {};
    sdreadonly::CatalogReport issue_report = {};
    bool page_before[3] = {};
    bool has_previous_page[3] = {};
    bool has_next_page[3] = {};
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
    Section section = SECTION_OVERVIEW;
    uint8_t selection[SECTION_COUNT] = {};
    uint8_t first_visible[SECTION_COUNT] = {};
    uint16_t metadata_scroll = 0;
    uint16_t detail_scroll = 0;
    uint8_t component_selection = 0;
    uint8_t component_first_visible = 0;
    uint8_t component_detail_selection = 0;
    uint8_t component_detail_scroll = 0;
};

Input map_key(int key);
bool inspection_cancel_key(int key);
uint16_t browser_item_count(const BrowserState &state, const sdreadonly::FirmwareCatalog &catalog);
bool browser_selected_catalog_index(const BrowserState &state, const sdreadonly::FirmwareCatalog &catalog,
                                    uint16_t *catalog_index);
BrowserEffect browser_transition(BrowserState *state, const sdreadonly::FirmwareCatalog &catalog, Input input,
                                 uint16_t *selected_catalog_index = nullptr);
void browser_restore_selection(BrowserState *state, const sdreadonly::FirmwareCatalog &catalog, const char *path);
uint8_t catalog_issue_line_count(const sdreadonly::CatalogReport &report);
const char *browser_category_name(BrowserCategory category);
sdreadonly::FilterMask browser_category_filter(BrowserCategory category);
const char *extension_hint_name(sdreadonly::ExtensionHint extension);
const char *source_directory_name(uint8_t root_index);
void format_file_size(uint32_t bytes, char *output, size_t output_size);
bool make_file_metadata(const sdreadonly::CatalogEntry &entry, bool file_available, uint32_t current_size,
                        uint32_t maximum_size, FileMetadata *out);
const char *file_metadata_status_name(FileMetadataStatus status);
ResultClassification result_classification(const inspection::Result &result);
const char *result_classification_name(ResultClassification classification);
const char *section_name(Section section);
uint8_t section_row_count(const inspection_presenter::Model &model, Section section);
bool section_row_at(const inspection_presenter::Model &model, Section section, uint8_t index,
                    inspection_presenter::Row *out);
bool section_row_opens_components(const inspection_presenter::Model &model, Section section,
                                  uint8_t index);
uint16_t file_metadata_line_count(const ui_type::Font &font, const FileMetadata &metadata,
                                  int maximum_width);
bool file_metadata_line_at(const ui_type::Font &font, const FileMetadata &metadata,
                           int maximum_width, uint16_t index, char *output, size_t output_size);
LiveState initial_live_state();
void live_inspection_finished(LiveState *state, const inspection::Result &result);
LiveEffect live_transition(LiveState *state, const inspection_presenter::Model *model, Input input,
                           uint16_t detail_line_count = 0, uint16_t metadata_line_count = 0);
uint8_t live_selected_row(const LiveState &state);
uint8_t live_first_visible_row(const LiveState &state);
inspection_presenter::ComponentAccessStatus live_selected_component_detail_row(
    const LiveState &state, const inspection_presenter::Model *model,
    inspection_presenter::Row *out);
uint16_t wrapped_text_line_count(const ui_type::Font &font, const char *text,
                                 int maximum_width);
bool wrapped_text_line_at(const ui_type::Font &font, const char *text, int maximum_width,
                          uint16_t index, char *output, size_t output_size);

// The shell deliberately has no executable action model.
constexpr uint8_t executable_action_count() { return 0; }

#ifdef ARDUINO
// Runs the read-only SD browser until Back is selected.
void run();
#endif

}  // namespace inspector_ui