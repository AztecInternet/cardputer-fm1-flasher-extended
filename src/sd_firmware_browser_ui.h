#pragma once

#include <stdint.h>

#include "contextual_ui.h"
#include "sd_readonly_core.h"
#include "sd_catalog_page.h"
#include "firmware_favourites.h"
#include "ui_presentation.h"

namespace sdreadonly { class SessionIndex; }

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
    EFFECT_PREVIOUS_PAGE,
    EFFECT_NEXT_PAGE,
};

struct State {
    uint16_t selection = 0;
    uint16_t first_visible = 0;
};

struct CatalogView {
    const sdreadonly::FirmwareCatalog *catalog = nullptr;
    sdreadonly::FilterMask filters = sdreadonly::FILTER_INSPECTOR;
    const bool *favourite_rows = nullptr;  // Indexed by retained catalogue entry.
    bool favourites_only = false;
    const ui_present::ListIcon *category_rows = nullptr;  // Optional descriptive hints.
    const sdreadonly::CatalogPage *page = nullptr;  // Installer paging only.
    const sdreadonly::SessionIndex *session_index = nullptr;  // Optional full-list counter.
};

enum OptionAction : uint8_t {
    OPTION_CANCEL, OPTION_DETAILS, OPTION_FAVOURITE, OPTION_FILTER
};

uint8_t option_count(bool has_selected);
OptionAction option_action(uint8_t index, bool has_selected);
const char *option_label(OptionAction action, bool starred, bool favourites_only);
bool is_favourite(const CatalogView &view, const sdreadonly::CatalogEntry &entry);
ui_present::ListIcon row_icon(const CatalogView &view, const sdreadonly::CatalogEntry &entry);

enum DetailEffect : uint8_t {
    DETAIL_EFFECT_NONE = 0,
    DETAIL_EFFECT_REDRAW,
    DETAIL_EFFECT_BACK,
    DETAIL_EFFECT_DELETE,
};

struct DetailState {
    uint16_t scroll = 0;
};

State initial_state(uint16_t item_count, uint16_t selection = 0,
                    uint8_t visible_rows = VISIBLE_ROWS);
Effect transition(State *state, uint16_t item_count, contextual_ui::Input input,
                  uint16_t *selected_index = nullptr, uint8_t visible_rows = VISIBLE_ROWS);
bool selection_visible(const State &state, uint16_t item_count,
                       uint8_t visible_rows = VISIBLE_ROWS);
uint16_t item_count(const CatalogView &view);
bool catalog_index(const CatalogView &view, uint16_t item_index, uint16_t *catalog_index);
const sdreadonly::CatalogEntry *entry(const CatalogView &view, uint16_t item_index);
void format_position(const CatalogView &view, const State &state, char *output, size_t size);
State initial_state(const CatalogView &view, uint16_t selection = 0,
                    uint8_t visible_rows = VISIBLE_ROWS);
Effect transition(State *state, const CatalogView &view, contextual_ui::Input input,
                  uint16_t *selected_catalog_index = nullptr,
                  uint8_t visible_rows = VISIBLE_ROWS);
bool selection_visible(const State &state, const CatalogView &view,
                       uint8_t visible_rows = VISIBLE_ROWS);
bool restore_path(State *state, const CatalogView &view, const char *path,
                  uint8_t visible_rows = VISIBLE_ROWS);
DetailEffect detail_transition(DetailState *state, uint16_t line_count, contextual_ui::Input input,
                               bool allow_delete = false);
uint16_t maximum_detail_scroll(uint16_t line_count);
const char *file_type_hint(sdreadonly::ExtensionHint extension);
const char *source_directory_name(uint8_t root_index);
void format_file_size(uint32_t bytes, char *output, size_t output_size);

#ifdef ARDUINO
OptionAction show_options(bool has_selected, bool starred, bool favourites_only);
void draw_browser(const char *title, const CatalogView &view, const State &state,
                  const contextual_ui::Actions &actions, const char *empty_message);
// True requests a fresh SD scan after a deletion attempt. Default is read-only.
bool show_file_details(const sdreadonly::CatalogEntry &entry, const char *title = "File Details",
                       bool allow_delete = false);
#endif

}  // namespace sd_firmware_browser_ui