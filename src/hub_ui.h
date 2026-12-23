#pragma once

#include <stddef.h>
#include <stdint.h>

#include "contextual_ui.h"
#include "help_ui.h"
#include "hub_sort.h"
#include "ui_typography.h"

namespace hub_ui {

static constexpr uint8_t CATEGORY_COUNT = 6;
static constexpr uint8_t BROWSER_VISIBLE_ROWS = 3;
static constexpr uint8_t OPTIONS_ITEM_COUNT_IDLE = 6;
static constexpr uint8_t OPTIONS_ITEM_COUNT_SEARCH = 7;
static constexpr uint8_t OPTIONS_ITEM_COUNT_MAX = OPTIONS_ITEM_COUNT_SEARCH;
static constexpr uint8_t OPTIONS_VISIBLE_ROWS = 3;
static constexpr uint8_t DETAIL_VISIBLE_LINES = 3;
static constexpr size_t WRAP_LINE_CHARS = 128;
static constexpr int CATEGORY_TILE_X = 4;
static constexpr int CATEGORY_TILE_Y = 27;
static constexpr int CATEGORY_TILE_WIDTH = 75;
static constexpr int CATEGORY_TILE_HEIGHT = 38;
static constexpr int CATEGORY_TILE_X_GAP = 3;
static constexpr int CATEGORY_TILE_Y_GAP = 3;
static constexpr int CATEGORY_TITLE_WIDTH = CATEGORY_TILE_WIDTH - 10;
static constexpr int BROWSER_LIST_Y = 26;
static constexpr int BROWSER_ROW_HEIGHT = 25;
static constexpr int BROWSER_ROW_GAP = 2;
static constexpr int PROGRESS_NAME_Y = 29;
static constexpr int PROGRESS_VERSION_Y = 52;
static constexpr int PROGRESS_ACTIVITY_Y = 71;
static constexpr int PROGRESS_FAILURE_WIDTH = 224;
static constexpr uint8_t PROGRESS_FAILURE_ROWS = 3;
static constexpr int PROGRESS_PERCENT_Y = 71;
static constexpr int PROGRESS_X = 12;
static constexpr int PROGRESS_Y = 95;
static constexpr int PROGRESS_WIDTH = 216;
static constexpr int PROGRESS_HEIGHT = 9;
static constexpr int PROGRESS_SCANNER_WIDTH = 48;
static constexpr uint8_t PROGRESS_SCANNER_PHASES = 15;
static constexpr uint32_t LOADING_FRAME_MS = 80;
static constexpr int LOADING_MESSAGE_Y = 53;
static constexpr char LOADING_MESSAGE[] = "Loading firmware list...";

enum Context : uint8_t {
    CONTEXT_CATEGORIES = 0,
    CONTEXT_BROWSER,
    CONTEXT_DETAIL,
    CONTEXT_OPTIONS,
};

enum Input : uint8_t {
    INPUT_NONE = 0,
    INPUT_UP,
    INPUT_DOWN,
    INPUT_LEFT,
    INPUT_RIGHT,
    INPUT_SELECT,
    INPUT_BACK,
    INPUT_HELP,
    INPUT_SEARCH,
    INPUT_FILTER,
    INPUT_UPDATE,
    INPUT_WIFI,
    INPUT_OPTIONS,
    INPUT_FAVOURITE,
};

enum OptionAction : uint8_t {
    OPTION_ACTION_NONE = 0,
    OPTION_ACTION_UPDATE_CATALOGUE,
    OPTION_ACTION_SEARCH_FIRMWARE,
    OPTION_ACTION_CLEAR_SEARCH,
    OPTION_ACTION_EDIT_SEARCH,
    OPTION_ACTION_SORT_BY,
    OPTION_ACTION_TOGGLE_FILTER,
    OPTION_ACTION_WIFI_SETTINGS,
    OPTION_ACTION_HELP,
};

enum OptionEffect : uint8_t {
    OPTION_EFFECT_NONE = 0,
    OPTION_EFFECT_REDRAW,
    OPTION_EFFECT_SELECT,
    OPTION_EFFECT_BACK,
};

struct ListState {
    uint16_t selection = 0;
    uint16_t first_visible = 0;
};

struct OptionsState {
    uint8_t selection = 0;
    uint8_t first_visible = 0;
};

struct TextLine {
    const char *start = nullptr;
    size_t length = 0;
    const char *next = nullptr;
};

enum TransferKind : uint8_t {
    TRANSFER_FIRMWARE = 0,
    TRANSFER_CATALOGUE,
};

enum TransferStage : uint8_t {
    TRANSFER_CONNECTING_WIFI = 0,
    TRANSFER_CONNECTING_HUB,
    TRANSFER_DOWNLOADING,
    TRANSFER_FINALISING,
    TRANSFER_COMPLETE,
    TRANSFER_CANCELLED,
    TRANSFER_FAILED,
};

struct TransferPresentation {
    const char *title = "Firmware Hub";
    const char *activity = "Connecting to Firmware Hub...";
    bool measured = false;
    bool show_percent = false;
    uint8_t percent = 0;
};

Input map_key(Context context, int key);
// Only a deliberate choice on the completed, verified download may enter installation.
contextual_ui::Actions download_complete_actions();
Input download_complete_input(int key);
bool move_list(ListState *state, int count, int delta, uint8_t visible_rows = BROWSER_VISIBLE_ROWS);
bool selection_visible(const ListState &state, uint8_t visible_rows = BROWSER_VISIBLE_ROWS);
bool has_above(const ListState &state);
bool has_below(const ListState &state, int count, uint8_t visible_rows = BROWSER_VISIBLE_ROWS);

uint8_t options_item_count(bool search_active);
OptionsState initial_options_state(bool search_active, int selection = 0);
OptionEffect options_transition(OptionsState *state, Input input,
                                bool search_active, OptionAction *action = nullptr);
bool options_selection_visible(const OptionsState &state);
bool options_has_above(const OptionsState &state);
bool options_has_below(const OptionsState &state, bool search_active);
const char *option_label(uint8_t item, bool search_active);
bool is_filter_option(uint8_t item, bool search_active);
bool is_sort_option(uint8_t item, bool search_active);
const char *sort_label(hub_sort::Mode mode);
static constexpr uint8_t SORT_MENU_COUNT = hub_sort::MODE_COUNT + 1;
const char *sort_menu_label(uint8_t item);
enum BrowserOption : uint8_t { BROWSER_CANCEL, BROWSER_SEARCH, BROWSER_FAVOURITE, BROWSER_FILTER };
uint8_t browser_option_count(bool selected);
BrowserOption browser_option(uint8_t item, bool selected);
const char *browser_option_label(BrowserOption option, bool starred, bool favourites_only);
const contextual_ui::Actions &detail_actions(bool can_open, bool can_delete = false);
void format_hub_title(const char *search, char *output, size_t output_size);
bool commit_search(char *query, size_t query_size, const char *edited, bool accepted);
bool clear_search(char *query, size_t query_size);

enum SearchOutcome : uint8_t { SEARCH_CANCELLED, SEARCH_CLEARED, SEARCH_RESULTS };
SearchOutcome submit_search(char *query, size_t query_size, const char *edited, bool accepted);
bool matches_search(const hub_catalog::HubEntry &entry, const char *query);
struct BrowserHeaderLayout {
    bool compact;
    bool show_position;
};
void format_browser_title(uint8_t category, hub_sort::Mode mode, bool catalogue_order,
                          const char *search, char *output, size_t output_size);
BrowserHeaderLayout browser_header_layout(const char *title, uint16_t count);

const char *category_name(uint8_t category);
const char *category_subtitle(uint8_t category);
const char *human_kind(const char *kind);
const char *browser_row_secondary(const char *kind, bool available, bool on_sd);
void format_size(uint32_t bytes, char *output, size_t output_size);
void format_metadata(const char *kind, uint32_t bytes, uint16_t stars, char *output, size_t output_size);

// Full description plus creator credit and the written repository URL.
static constexpr size_t DETAIL_DESCRIPTION_SIZE = 448;
void format_detail_description(const hub_catalog::HubEntry &entry, const char *repository,
                               char *output, size_t output_size);

bool next_wrapped_line(const ui_type::Font &font, const char *text, int maximum_width, TextLine *line);
uint16_t wrapped_line_count(const ui_type::Font &font, const char *text, int maximum_width);
bool wrapped_line_at(const ui_type::Font &font, const char *text, int maximum_width, uint16_t index,
                     char *output, size_t output_size);
uint16_t maximum_scroll(uint16_t line_count, uint8_t visible_lines = DETAIL_VISIBLE_LINES);

TransferPresentation transfer_presentation(TransferKind kind, TransferStage stage,
                                           uint32_t downloaded, uint32_t total);
bool transfer_requires_acknowledgement(TransferStage stage);
uint8_t download_percent(uint32_t downloaded, uint32_t total);
int measured_progress_width(uint8_t percent);
int indeterminate_progress_x(uint8_t phase);
uint8_t loading_scanner_phase(uint32_t elapsed_ms);
bool loading_frame_due(uint32_t now_ms, uint32_t last_ms);

const help_ui::HelpTopic &help_topic(Context context);
const contextual_ui::Actions &actions(Context context);

}  // namespace hub_ui