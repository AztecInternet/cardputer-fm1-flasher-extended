#include "hub_ui.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "inspector_fonts.h"
#include "ui_keys.h"
#include "ui_presentation.h"

namespace hub_ui {

namespace {

static const char *const CATEGORY_NAMES[CATEGORY_COUNT] = {
    "All", "Synth", "Groove", "Drums", "Tracker", "Chords+",
};

static const char *const CATEGORY_SUBTITLES[CATEGORY_COUNT] = {
    "All matching firmware",
    "Leads, FM, poly & wavetable",
    "Sequencers & grooveboxes",
    "Drum machines & samplers",
    "Pattern & hex trackers",
    "Chord engines, MIDI & tools",
};

static const help_ui::HelpTopic HELP_TOPICS[] = {
    {
        "Hub Categories",
        "Firmware list: The Firmware Hub\nhttps://thefirmwarehub.com\nCC BY 4.0. Filtered for FM-1.\n"
        "Choose a category. 4 Back, 5 Options, 6 Open. Use Options to search, sort or filter. "
        "C toggles the filter, U updates the list, W opens Wi-Fi. Ninja checks the firmware and your FM-1 before installation.",
    },
    {
        "Hub Browser",
        "Browse with Up and Down. 4 Back, 5 Options, 6 View. F toggles favourite, S searches. C filters; U updates. "
        "On SD means a saved file with matching name and size. Ninja checks it before use. Search and Help do not install firmware.",
    },
    {
        "Firmware Details",
        "Scroll with Up and Down. 4 Back, 5 Delete for a saved file (otherwise Help), 6 Open if available. "
        "Press i for Help. After a download, choose Back or Install. For manual entries, follow the developer's instructions. Use SD Card for supported FWSC files.",
    },
    {
        "Hub Options",
        "Sort By and Installable Only are remembered. Favourites filters the list. Search covers all categories. "
        "Installable Only hides entries without a download route or saved file. "
        "One catalogue update attempt per 24 hours. Firmware downloads are unaffected and come from creators. "
        "Saved lists work offline. GeoJS uses your public IP for local time (https://www.geojs.io/privacy/). Only timezone and lookup time are saved. Otherwise Ninja shows a countdown.\n"
        "Firmware list: The Firmware Hub\nhttps://thefirmwarehub.com\nCC BY 4.0. Filtered for FM-1.",
    },
};

static const contextual_ui::Actions ACTIONS[] = {
    {"BACK", "OPTIONS", "OPEN"},
    {"BACK", "OPTIONS", "VIEW"},
    {"BACK", "HELP", "OPEN"},
    {"BACK", nullptr, "SELECT"},
};

static const char *const OPTION_LABELS_IDLE[OPTIONS_ITEM_COUNT_IDLE] = {
    "Update Catalogue",
    "Search Firmware",
    "Sort By",
    "Installable Only",
    "Wi-Fi Settings",
    "Help",
};

static const OptionAction OPTION_ACTIONS_IDLE[OPTIONS_ITEM_COUNT_IDLE] = {
    OPTION_ACTION_UPDATE_CATALOGUE,
    OPTION_ACTION_SEARCH_FIRMWARE,
    OPTION_ACTION_SORT_BY,
    OPTION_ACTION_TOGGLE_FILTER,
    OPTION_ACTION_WIFI_SETTINGS,
    OPTION_ACTION_HELP,
};

static const char *const OPTION_LABELS_SEARCH[OPTIONS_ITEM_COUNT_SEARCH] = {
    "Update Catalogue",
    "Clear Search",
    "Edit Search",
    "Sort By",
    "Installable Only",
    "Wi-Fi Settings",
    "Help",
};

static const OptionAction OPTION_ACTIONS_SEARCH[OPTIONS_ITEM_COUNT_SEARCH] = {
    OPTION_ACTION_UPDATE_CATALOGUE,
    OPTION_ACTION_CLEAR_SEARCH,
    OPTION_ACTION_EDIT_SEARCH,
    OPTION_ACTION_SORT_BY,
    OPTION_ACTION_TOGGLE_FILTER,
    OPTION_ACTION_WIFI_SETTINGS,
    OPTION_ACTION_HELP,
};

static bool equals_ignore_case(const char *left, const char *right) {
    if (!left || !right) return false;
    while (*left && *right) {
        char a = *left++;
        char b = *right++;
        if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z') b = static_cast<char>(b - 'A' + 'a');
        if (a != b) return false;
    }
    return *left == 0 && *right == 0;
}

static void normalize(ListState *state, int count, uint8_t visible_rows) {
    if (!state) return;
    if (count <= 0) {
        state->selection = 0;
        state->first_visible = 0;
        return;
    }
    if (state->selection >= static_cast<uint16_t>(count)) state->selection = count - 1;
    const uint16_t maximum_first = count > visible_rows ? count - visible_rows : 0;
    if (state->first_visible > maximum_first) state->first_visible = maximum_first;
    if (state->selection < state->first_visible) state->first_visible = state->selection;
    if (state->selection >= state->first_visible + visible_rows) {
        state->first_visible = state->selection - visible_rows + 1;
    }
}

static void normalize_options(OptionsState *state, uint8_t count) {
    if (!state) return;
    if (state->selection >= count) state->selection = count ? count - 1 : 0;
    const uint8_t maximum_first = count > OPTIONS_VISIBLE_ROWS
                                      ? count - OPTIONS_VISIBLE_ROWS : 0;
    if (state->first_visible > maximum_first) state->first_visible = maximum_first;
    if (state->selection < state->first_visible) state->first_visible = state->selection;
    if (state->selection >= state->first_visible + OPTIONS_VISIBLE_ROWS) {
        state->first_visible = state->selection - OPTIONS_VISIBLE_ROWS + 1;
    }
}

}  // namespace

Input map_key(Context context, int key) {
    if (key == '4') return INPUT_BACK;
    if (key == '5') {
        if (context == CONTEXT_CATEGORIES) return INPUT_OPTIONS;
        if (context == CONTEXT_BROWSER) return INPUT_OPTIONS;
        if (context == CONTEXT_DETAIL) return INPUT_HELP;
        return INPUT_NONE;
    }
    if (key == '6') return INPUT_SELECT;
    if (key == 'i') return INPUT_HELP;
    if (key == 27) return INPUT_BACK;
    if (key == '\n') return INPUT_SELECT;
    if ((key == 'f' || key == 'F') && context == CONTEXT_BROWSER) return INPUT_FAVOURITE;
    if (key == 'c' || key == 'C') return INPUT_FILTER;
    if (key == 'u' || key == 'U') return INPUT_UPDATE;
    if (context == CONTEXT_CATEGORIES) {
        if (key == ui_key::UP || key == ';' || key == 'k') return INPUT_UP;
        if (key == ui_key::DOWN || key == '.' || key == 'j' || key == 's') return INPUT_DOWN;
        if (key == ui_key::LEFT || key == ',' || key == 'a' || key == 'h') return INPUT_LEFT;
        if (key == ui_key::RIGHT || key == '/' || key == 'd' || key == 'l') return INPUT_RIGHT;
        if (key == 'w' || key == 'W') return INPUT_WIFI;
    } else if (context == CONTEXT_BROWSER) {
        if (key == ui_key::UP || key == ';' || key == 'k') return INPUT_UP;
        if (key == ui_key::DOWN || key == '.' || key == 'j') return INPUT_DOWN;
        if (key == ui_key::LEFT || key == ',') return INPUT_LEFT;
        if (key == ui_key::RIGHT || key == '/') return INPUT_RIGHT;
        if (key == 's' || key == 'S') return INPUT_SEARCH;
    } else if (context == CONTEXT_OPTIONS) {
        if (key == ui_key::UP || key == ';' || key == 'k') return INPUT_UP;
        if (key == ui_key::DOWN || key == '.' || key == 'j') return INPUT_DOWN;
        if (key == 's' || key == 'S') return INPUT_SEARCH;
        if (key == 'w' || key == 'W') return INPUT_WIFI;
    } else {
        if (key == ui_key::UP || key == ';' || key == 'k') return INPUT_UP;
        if (key == ui_key::DOWN || key == '.' || key == 'j') return INPUT_DOWN;
        if (key == ui_key::LEFT || key == ',') return INPUT_LEFT;
        if (key == ui_key::RIGHT || key == '/') return INPUT_RIGHT;
    }
    return INPUT_NONE;
}

contextual_ui::Actions download_complete_actions() {
    return {"BACK", nullptr, "INSTALL"};
}

Input download_complete_input(int key) {
    if (key == '4' || key == 27) return INPUT_BACK;
    if (key == '6' || key == '\n') return INPUT_SELECT;
    return INPUT_NONE;
}

bool move_list(ListState *state, int count, int delta, uint8_t visible_rows) {
    if (!state || count <= 0 || delta == 0 || visible_rows == 0) return false;
    normalize(state, count, visible_rows);
    const uint16_t before = state->selection;
    if (delta < 0 && state->selection > 0) state->selection--;
    if (delta > 0 && state->selection + 1 < static_cast<uint16_t>(count)) state->selection++;
    normalize(state, count, visible_rows);
    return state->selection != before;
}

bool selection_visible(const ListState &state, uint8_t visible_rows) {
    return state.selection >= state.first_visible && state.selection < state.first_visible + visible_rows;
}

bool has_above(const ListState &state) { return state.first_visible > 0; }

bool has_below(const ListState &state, int count, uint8_t visible_rows) {
    return count > 0 && state.first_visible + visible_rows < static_cast<uint16_t>(count);
}

uint8_t options_item_count(bool search_active) {
    return search_active ? OPTIONS_ITEM_COUNT_SEARCH : OPTIONS_ITEM_COUNT_IDLE;
}

OptionsState initial_options_state(bool search_active, int selection) {
    OptionsState state;
    const uint8_t count = options_item_count(search_active);
    state.selection = selection >= 0 && selection < count
                          ? static_cast<uint8_t>(selection) : 0;
    normalize_options(&state, count);
    return state;
}

OptionEffect options_transition(OptionsState *state, Input input, bool search_active, OptionAction *action) {
    if (!state) return OPTION_EFFECT_NONE;
    const uint8_t count = options_item_count(search_active);
    normalize_options(state, count);
    if (input == INPUT_UP && state->selection > 0) {
        state->selection--;
        normalize_options(state, count);
        return OPTION_EFFECT_REDRAW;
    }
    if (input == INPUT_DOWN && state->selection + 1 < count) {
        state->selection++;
        normalize_options(state, count);
        return OPTION_EFFECT_REDRAW;
    }
    if (input == INPUT_SELECT) {
        if (action) {
            *action = search_active ? OPTION_ACTIONS_SEARCH[state->selection]
                                    : OPTION_ACTIONS_IDLE[state->selection];
        }
        return OPTION_EFFECT_SELECT;
    }
    OptionAction shortcut = OPTION_ACTION_NONE;
    if (input == INPUT_UPDATE) shortcut = OPTION_ACTION_UPDATE_CATALOGUE;
    else if (input == INPUT_SEARCH) shortcut = search_active ? OPTION_ACTION_EDIT_SEARCH
                                                              : OPTION_ACTION_SEARCH_FIRMWARE;
    else if (input == INPUT_FILTER) shortcut = OPTION_ACTION_TOGGLE_FILTER;
    else if (input == INPUT_WIFI) shortcut = OPTION_ACTION_WIFI_SETTINGS;
    else if (input == INPUT_HELP) shortcut = OPTION_ACTION_HELP;
    if (shortcut != OPTION_ACTION_NONE) {
        if (action) *action = shortcut;
        return OPTION_EFFECT_SELECT;
    }
    if (input == INPUT_BACK) return OPTION_EFFECT_BACK;
    return OPTION_EFFECT_NONE;
}

bool options_selection_visible(const OptionsState &state) {
    return state.selection >= state.first_visible &&
           state.selection < state.first_visible + OPTIONS_VISIBLE_ROWS;
}

bool options_has_above(const OptionsState &state) { return state.first_visible > 0; }

bool options_has_below(const OptionsState &state, bool search_active) {
    return state.first_visible + OPTIONS_VISIBLE_ROWS < options_item_count(search_active);
}

const char *option_label(uint8_t item, bool search_active) {
    if (item >= options_item_count(search_active)) return "";
    return search_active ? OPTION_LABELS_SEARCH[item] : OPTION_LABELS_IDLE[item];
}

bool is_filter_option(uint8_t item, bool search_active) {
    return item == (search_active ? 4 : 3);
}

bool is_sort_option(uint8_t item, bool search_active) {
    return item == (search_active ? 3 : 2);
}

const char *sort_label(hub_sort::Mode mode) {
    switch (mode) {
        case hub_sort::MOST_INSTALLED: return "Most Installed";
        case hub_sort::TRENDING: return "Trending (7 Days)";
        case hub_sort::NEW_TO_HUB: return "New to the Hub";
        case hub_sort::ALPHABETICAL: return "A-Z";
        default: return "Recently Updated";
    }
}

const char *sort_menu_label(uint8_t item) {
    if (item == hub_sort::MODE_COUNT) return "Favourites";
    return sort_label(static_cast<hub_sort::Mode>(item));
}

uint8_t browser_option_count(bool selected) { return selected ? 3 : 2; }
BrowserOption browser_option(uint8_t item, bool selected) {
    if (item == 0) return BROWSER_SEARCH;
    if (selected && item == 1) return BROWSER_FAVOURITE;
    if (item == (selected ? 2 : 1)) return BROWSER_FILTER;
    return BROWSER_CANCEL;
}
const char *browser_option_label(BrowserOption option, bool starred, bool favourites_only) {
    if (option == BROWSER_SEARCH) return "Search Firmware";
    if (option == BROWSER_FAVOURITE) return starred ? "Unfavourite" : "Favourite";
    if (option == BROWSER_FILTER) return favourites_only ? "Show All" : "Favourites Only";
    return "";
}

const contextual_ui::Actions &detail_actions(bool can_open, bool can_delete) {
    static const contextual_ui::Actions local = {"BACK", "DELETE", "OPEN"};
    static const contextual_ui::Actions local_manual = {"BACK", "DELETE", nullptr};
    if (can_delete) return can_open ? local : local_manual;
    static const contextual_ui::Actions manual = {"BACK", "HELP", nullptr};
    return can_open ? ACTIONS[CONTEXT_DETAIL] : manual;
}

void format_hub_title(const char *search, char *output, size_t output_size) {
    if (!output || output_size == 0) return;
    if (!search || !search[0]) {
        snprintf(output, output_size, "Firmware Hub");
        return;
    }
    char candidate[64];
    snprintf(candidate, sizeof candidate, "Hub: %s", search);
    if (ui_type::text_width(inspector_fonts::Barlow18, candidate) <= 148) {
        snprintf(output, output_size, "%s", candidate);
    } else {
        snprintf(output, output_size, "Hub: SEARCH");
    }
}

bool commit_search(char *query, size_t query_size, const char *edited, bool accepted) {
    if (!query || query_size == 0 || !edited || !accepted) return false;
    const bool changed = strncmp(query, edited, query_size) != 0;
    snprintf(query, query_size, "%s", edited);
    return changed;
}

bool clear_search(char *query, size_t query_size) {
    if (!query || query_size == 0 || !query[0]) return false;
    query[0] = 0;
    return true;
}

SearchOutcome submit_search(char *query, size_t query_size, const char *edited, bool accepted) {
    if (!query || !query_size || !edited || !accepted) return SEARCH_CANCELLED;
    commit_search(query, query_size, edited, true);
    return query[0] ? SEARCH_RESULTS : SEARCH_CLEARED;
}

static bool contains_ignore_case(const char *haystack, const char *query) {
    const size_t length = strlen(query);
    for (size_t i = 0; haystack[i]; ++i) {
        size_t j = 0;
        while (j < length && haystack[i + j] &&
               tolower(static_cast<unsigned char>(haystack[i + j])) ==
               tolower(static_cast<unsigned char>(query[j]))) ++j;
        if (j == length) return true;
    }
    return length == 0;
}

bool matches_search(const hub_catalog::HubEntry &entry, const char *query) {
    if (!query || !query[0]) return true;
    const char *basename = strrchr(entry.pkg, '/');
    basename = basename ? basename + 1 : entry.pkg;
    return contains_ignore_case(entry.name, query) || contains_ignore_case(entry.author, query) ||
           contains_ignore_case(entry.kind, query) || contains_ignore_case(entry.what, query) ||
           contains_ignore_case(basename, query) || contains_ignore_case(entry.version, query);
}

void format_browser_title(uint8_t category, hub_sort::Mode mode, bool catalogue_order,
                          const char *search, char *output, size_t output_size) {
    if (!output || !output_size) return;
    if (search && search[0]) {
        snprintf(output, output_size, "Search: %s", search);
        return;
    }
    static const char *const names[CATEGORY_COUNT] = {
        "All", "Synths", "Groove", "Drums", "Trackers", "Chords+",
    };
    const char *order = "Updated";
    switch (mode) {
        case hub_sort::MOST_INSTALLED: order = "Most Installed"; break;
        case hub_sort::TRENDING: order = "Trending"; break;
        case hub_sort::NEW_TO_HUB: order = "New to Hub"; break;
        case hub_sort::ALPHABETICAL: order = "A-Z"; break;
        default: break;
    }
    if (catalogue_order) order = "Catalogue order";
    snprintf(output, output_size, "%s %s", category < CATEGORY_COUNT ? names[category] : names[0], order);
}

BrowserHeaderLayout browser_header_layout(const char *title, uint16_t count) {
    // Reserve the widest digits for this list's counter so the title does not
    // change size or lose the counter when scrolling into double/triple digits.
    unsigned digits = 1;
    for (uint16_t n = count; n >= 10; n /= 10) ++digits;
    char widest[12]{};
    memset(widest, '4', digits * 2 + 1);
    widest[digits] = '/';
    const int status_width = ui_type::text_width(inspector_fonts::Barlow15, widest);
    const int available = ui_present::browser_title_width(status_width);
    const int large = ui_type::text_width(inspector_fonts::Barlow18, title);
    const int small = ui_type::text_width(inspector_fonts::Barlow15, title);
    if (large <= available) return {false, true};
    if (small <= available) return {true, true};
    if (large <= ui_present::browser_title_width(0)) return {false, false};
    return {true, false}; // Long search terms are fitted by the renderer.
}

const char *category_name(uint8_t category) { return category < CATEGORY_COUNT ? CATEGORY_NAMES[category] : ""; }

const char *category_subtitle(uint8_t category) {
    return category < CATEGORY_COUNT ? CATEGORY_SUBTITLES[category] : "";
}

const char *human_kind(const char *kind) {
    if (!kind || !*kind) return nullptr;
    if (equals_ignore_case(kind, "synth")) return "Synth";
    if (equals_ignore_case(kind, "groove")) return "Groovebox";
    if (equals_ignore_case(kind, "drums")) return "Drums";
    if (equals_ignore_case(kind, "tracker")) return "Tracker";
    if (equals_ignore_case(kind, "chords")) return "Chords";
    if (equals_ignore_case(kind, "other")) return "Other";
    if (equals_ignore_case(kind, "dev")) return "Tools";
    return kind;
}

const char *browser_row_secondary(const char *kind, bool available, bool on_sd) {
    if (!available) return "Manual install";
    return on_sd ? "On SD" : human_kind(kind);
}

void format_size(uint32_t bytes, char *output, size_t output_size) {
    if (!output || output_size == 0) return;
    if (bytes == 0) {
        output[0] = 0;
    } else if (bytes >= 1024U * 1024U) {
        const uint64_t tenths = (static_cast<uint64_t>(bytes) * 10U + 512U * 1024U) / (1024U * 1024U);
        snprintf(output, output_size, "%llu.%llu MB", static_cast<unsigned long long>(tenths / 10U),
                 static_cast<unsigned long long>(tenths % 10U));
    } else if (bytes >= 1024U) {
        snprintf(output, output_size, "%lu KB", static_cast<unsigned long>((bytes + 512U) / 1024U));
    } else {
        snprintf(output, output_size, "%lu B", static_cast<unsigned long>(bytes));
    }
}

void format_metadata(const char *kind, uint32_t bytes, uint16_t stars, char *output, size_t output_size) {
    if (!output || output_size == 0) return;
    output[0] = 0;
    char size[24];
    format_size(bytes, size, sizeof size);
    const char *label = human_kind(kind);
    if (label) snprintf(output + strlen(output), output_size - strlen(output), "%s", label);
    if (size[0]) snprintf(output + strlen(output), output_size - strlen(output), "%s%s", output[0] ? "   " : "", size);
    if (stars > 0) snprintf(output + strlen(output), output_size - strlen(output), "%s* %u", output[0] ? "   " : "",
                            static_cast<unsigned>(stars));
}

void format_detail_description(const hub_catalog::HubEntry &entry, const char *repository,
                               char *output, size_t output_size) {
    if (!output || !output_size) return;
    const bool has_repo = repository && repository[0];
    snprintf(output, output_size, "%s%s%s%s%s",
             entry.what[0] ? entry.what : "No description provided.",
             entry.author[0] ? "\nDeveloper: " : "", entry.author,
             has_repo ? "\nhttps://github.com/" : "", has_repo ? repository : "");
}

bool next_wrapped_line(const ui_type::Font &font, const char *text, int maximum_width, TextLine *line) {
    if (!line) return false;
    *line = TextLine{};
    if (!text || !*text || maximum_width <= 0) return false;
    const char *cursor = text;
    while (*cursor == ' ') cursor++;
    if (!*cursor) return false;
    if (*cursor == '\n') {
        line->start = cursor;
        line->next = cursor + 1;
        return true;
    }

    const char *end = cursor;
    const char *last_space = nullptr;
    while (*end && *end != '\n') {
        if (*end == ' ') last_space = end;
        const size_t length = static_cast<size_t>(end - cursor + 1);
        char trial[WRAP_LINE_CHARS];
        if (length >= sizeof trial) break;
        memcpy(trial, cursor, length);
        trial[length] = 0;
        if (ui_type::text_width(font, trial) > maximum_width) break;
        end++;
    }

    if (end == cursor) {
        end++;
    } else if (*end && *end != '\n' && last_space && last_space > cursor) {
        end = last_space;
    }
    while (end > cursor && end[-1] == ' ') end--;
    line->start = cursor;
    line->length = static_cast<size_t>(end - cursor);
    const char *next = end;
    while (*next == ' ') next++;
    if (*next == '\n') next++;
    line->next = next;
    return true;
}

uint16_t wrapped_line_count(const ui_type::Font &font, const char *text, int maximum_width) {
    uint16_t count = 0;
    TextLine line;
    const char *cursor = text;
    while (next_wrapped_line(font, cursor, maximum_width, &line)) {
        if (count < UINT16_MAX) count++;
        if (!line.next || line.next <= cursor) break;
        cursor = line.next;
    }
    return count;
}

bool wrapped_line_at(const ui_type::Font &font, const char *text, int maximum_width, uint16_t index,
                     char *output, size_t output_size) {
    if (!output || output_size == 0) return false;
    output[0] = 0;
    TextLine line;
    const char *cursor = text;
    for (uint16_t current = 0; next_wrapped_line(font, cursor, maximum_width, &line); current++) {
        if (current == index) {
            const size_t length = line.length < output_size - 1 ? line.length : output_size - 1;
            memcpy(output, line.start, length);
            output[length] = 0;
            return true;
        }
        if (!line.next || line.next <= cursor) break;
        cursor = line.next;
    }
    return false;
}

uint16_t maximum_scroll(uint16_t line_count, uint8_t visible_lines) {
    return line_count > visible_lines ? line_count - visible_lines : 0;
}

uint8_t download_percent(uint32_t downloaded, uint32_t total) {
    if (!total) return 0;
    if (downloaded >= total) return 100;
    return static_cast<uint8_t>((static_cast<uint64_t>(downloaded) * 100U) / total);
}

TransferPresentation transfer_presentation(TransferKind kind, TransferStage stage,
                                           uint32_t downloaded, uint32_t total) {
    TransferPresentation view;
    view.title = kind == TRANSFER_CATALOGUE ? "Update Catalogue" : "Download Firmware";
    switch (stage) {
        case TRANSFER_CONNECTING_WIFI:
            view.activity = "Connecting to Wi-Fi...";
            break;
        case TRANSFER_CONNECTING_HUB:
            view.activity = kind == TRANSFER_CATALOGUE
                                ? "Connecting to Firmware Hub..."
                                : "Connecting to firmware source...";
            break;
        case TRANSFER_DOWNLOADING:
            view.activity = kind == TRANSFER_CATALOGUE
                                ? "Downloading catalogue..."
                                : "Downloading firmware...";
            view.measured = total > 0;
            view.show_percent = total > 0;
            view.percent = download_percent(downloaded, total);
            break;
        case TRANSFER_FINALISING:
            view.activity = kind == TRANSFER_CATALOGUE
                                ? "Updating catalogue..."
                                : "Checking file integrity...";
            break;
        case TRANSFER_COMPLETE:
            view.activity = kind == TRANSFER_CATALOGUE
                                ? "Catalogue updated!"
                                : "Download complete!";
            view.measured = true;
            view.show_percent = true;
            view.percent = 100;
            break;
        case TRANSFER_CANCELLED:
            view.activity = kind == TRANSFER_CATALOGUE
                                ? "Catalogue update cancelled."
                                : "Download cancelled.";
            break;
        case TRANSFER_FAILED:
            view.activity = kind == TRANSFER_CATALOGUE
                                ? "Catalogue update failed."
                                : "Download failed.";
            break;
    }
    return view;
}

bool transfer_requires_acknowledgement(TransferStage stage) {
    return stage == TRANSFER_CANCELLED || stage == TRANSFER_FAILED;
}

int measured_progress_width(uint8_t percent) {
    if (percent > 100) percent = 100;
    return static_cast<int>((static_cast<uint32_t>(PROGRESS_WIDTH) * percent) / 100U);
}

int indeterminate_progress_x(uint8_t phase) {
    const int travel = PROGRESS_WIDTH - PROGRESS_SCANNER_WIDTH;
    if (travel <= 0) return PROGRESS_X;
    const uint8_t bounded = phase % PROGRESS_SCANNER_PHASES;
    return PROGRESS_X + (travel * bounded) / (PROGRESS_SCANNER_PHASES - 1);
}

uint8_t loading_scanner_phase(uint32_t elapsed_ms) {
    // Bounce continuously, using elapsed time so slow SD reads do not make the
    // animation run artificially slowly. The existing transfer bar is reused.
    constexpr uint8_t edge = PROGRESS_SCANNER_PHASES - 1;
    const uint8_t step = static_cast<uint8_t>((elapsed_ms / LOADING_FRAME_MS) % (2 * edge));
    return step <= edge ? step : 2 * edge - step;
}

bool loading_frame_due(uint32_t now_ms, uint32_t last_ms) {
    return now_ms - last_ms >= LOADING_FRAME_MS;
}

const help_ui::HelpTopic &help_topic(Context context) {
    const uint8_t index = context <= CONTEXT_OPTIONS ? static_cast<uint8_t>(context) : 0;
    return HELP_TOPICS[index];
}

const contextual_ui::Actions &actions(Context context) {
    const uint8_t index = context <= CONTEXT_OPTIONS ? static_cast<uint8_t>(context) : 0;
    return ACTIONS[index];
}

}  // namespace hub_ui