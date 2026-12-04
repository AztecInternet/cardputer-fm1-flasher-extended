#include "inspector_ui.h"

#include <stdio.h>
#include <string.h>

#include "hub_ui.h"
#include "ui_keys.h"

namespace inspector_ui {

namespace {

static const DemoFixture DEMO = {
    true,
    "TEST_PACKAGE.fwsc",
    "FWSC",
    "DEMO VALUE",
    "DEMO VALUE",
    "TEST_DEVICE_A",
    "Unknown",
    "Insufficient",
    "Not verified",
    {
        {"Part 1", "TEST_COMPONENT_1", "Generic component", "DEMO VALUE", "Unverified role"},
        {"Part 2", "TEST_COMPONENT_2", "Generic component", "DEMO VALUE", "Unverified role"},
    },
    "NOT EVALUATED",
    "No real preflight performed",
};

static constexpr uint8_t SELECTION_COUNTS[SECTION_COUNT] = {4, 3, 2, 1};

static bool is_firmware_hint(sdreadonly::ExtensionHint extension) {
    return extension == sdreadonly::EXTENSION_FWSC || extension == sdreadonly::EXTENSION_UFW ||
           extension == sdreadonly::EXTENSION_BIN;
}

static uint16_t category_index_to_catalog(BrowserCategory category, const sdreadonly::FirmwareCatalog &catalog,
                                          uint16_t category_index) {
    uint16_t found = 0;
    for (uint16_t i = 0; i < catalog.count(); ++i) {
        const bool firmware = is_firmware_hint(catalog.entry(i).extension);
        if ((category == BROWSER_FIRMWARE && firmware) || (category == BROWSER_OTHER_FILES && !firmware)) {
            if (found == category_index) return i;
            ++found;
        }
    }
    return UINT16_MAX;
}

static void normalize_browser(BrowserState *state, const sdreadonly::FirmwareCatalog &catalog) {
    if (static_cast<uint8_t>(state->category) >= BROWSER_CATEGORY_COUNT) state->category = BROWSER_FIRMWARE;
    for (uint8_t category = 0; category < 2; ++category) {
        BrowserState probe = *state;
        probe.category = static_cast<BrowserCategory>(category);
        const uint16_t count = browser_item_count(probe, catalog);
        if (count == 0) {
            state->selection[category] = 0;
            state->first_visible[category] = 0;
            continue;
        }
        if (state->selection[category] >= count) state->selection[category] = count - 1;
        if (state->selection[category] < state->first_visible[category]) {
            state->first_visible[category] = state->selection[category];
        }
        if (state->selection[category] >= state->first_visible[category] + BROWSER_VISIBLE_ROWS) {
            state->first_visible[category] = state->selection[category] - BROWSER_VISIBLE_ROWS + 1;
        }
        const uint16_t maximum_first = count > BROWSER_VISIBLE_ROWS ? count - BROWSER_VISIBLE_ROWS : 0;
        if (state->first_visible[category] > maximum_first) state->first_visible[category] = maximum_first;
    }
    const uint8_t issue_lines = catalog_issue_line_count(catalog.report());
    const uint8_t maximum_issue_scroll = issue_lines > DETAIL_VISIBLE_LINES ? issue_lines - DETAIL_VISIBLE_LINES : 0;
    if (state->issue_scroll > maximum_issue_scroll) state->issue_scroll = maximum_issue_scroll;
}

static void normalize(State *state) {
    if (state->entry_selection >= ENTRY_ITEM_COUNT) state->entry_selection = ENTRY_ITEM_COUNT - 1;
    if (static_cast<uint8_t>(state->section) >= SECTION_COUNT) state->section = SECTION_FILE;
    for (uint8_t section = 0; section < SECTION_COUNT; section++) {
        const uint8_t count = SELECTION_COUNTS[section];
        if (state->section_selection[section] >= count) state->section_selection[section] = count - 1;
    }
    if (state->detail_part >= MAX_PARTS) state->detail_part = MAX_PARTS - 1;
}

static bool live_is_findings(LiveView view) {
    return view == LIVE_RESULTS;
}

static void normalize_live(LiveState *state, const inspection_presenter::Model *model) {
    if (!state) return;
    const bool has_model = model && model->result;
    if (static_cast<uint8_t>(state->view) >= LIVE_VIEW_COUNT) {
        state->view = has_model ? LIVE_RESULTS : LIVE_METADATA;
    }
    if (state->detail_return_view != LIVE_RESULTS) state->detail_return_view = LIVE_RESULTS;
    if (static_cast<uint8_t>(state->section) >= inspection_presenter::SECTION_COUNT) {
        state->section = inspection_presenter::SECTION_FILE;
    }
    for (uint8_t section = 0; section < inspection_presenter::SECTION_COUNT; ++section) {
        const auto typed = static_cast<inspection_presenter::Section>(section);
        const uint8_t count = model ? inspection_presenter::row_count(*model, typed) : 0;
        if (count == 0) {
            state->selection[section] = 0;
            state->first_visible[section] = 0;
            continue;
        }
        if (state->selection[section] >= count) state->selection[section] = count - 1;
        if (state->selection[section] < state->first_visible[section]) {
            state->first_visible[section] = state->selection[section];
        }
        if (state->selection[section] >= state->first_visible[section] + BROWSER_VISIBLE_ROWS) {
            state->first_visible[section] = state->selection[section] - BROWSER_VISIBLE_ROWS + 1;
        }
        const uint8_t maximum_first = count > BROWSER_VISIBLE_ROWS ? count - BROWSER_VISIBLE_ROWS : 0;
        if (state->first_visible[section] > maximum_first) state->first_visible[section] = maximum_first;
    }

    const uint8_t component_count = model ? inspection_presenter::component_list_count(*model) : 0;
    if (component_count == 0) {
        state->component_selection = 0;
        state->component_first_visible = 0;
        state->component_detail_selection = 0;
        state->component_detail_scroll = 0;
        if (state->view == LIVE_COMPONENT_LIST || state->view == LIVE_COMPONENT_DETAIL ||
            state->view == LIVE_COMPONENT_FIELD_DETAIL) {
            state->detail_scroll = 0;
            state->view = has_model ? LIVE_RESULTS : LIVE_METADATA;
            if (has_model) state->section = inspection_presenter::SECTION_PARTS;
        }
        return;
    }
    const bool invalid_expanded_component = state->view == LIVE_COMPONENT_FIELD_DETAIL &&
                                            state->component_selection >= component_count;
    if (state->component_selection >= component_count) state->component_selection = component_count - 1;
    if (state->component_selection < state->component_first_visible) {
        state->component_first_visible = state->component_selection;
    }
    if (state->component_selection >= state->component_first_visible + BROWSER_VISIBLE_ROWS) {
        state->component_first_visible = state->component_selection - BROWSER_VISIBLE_ROWS + 1;
    }
    const uint8_t maximum_component_first = component_count > BROWSER_VISIBLE_ROWS
                                                ? component_count - BROWSER_VISIBLE_ROWS : 0;
    if (state->component_first_visible > maximum_component_first) {
        state->component_first_visible = maximum_component_first;
    }
    const uint8_t detail_count = inspection_presenter::component_detail_row_count(
        *model, state->component_selection);
    if (detail_count == 0) {
        state->component_detail_selection = 0;
        state->component_detail_scroll = 0;
        state->detail_scroll = 0;
        if (state->view == LIVE_COMPONENT_DETAIL || state->view == LIVE_COMPONENT_FIELD_DETAIL) {
            state->view = LIVE_COMPONENT_LIST;
        }
        return;
    }
    const bool invalid_expanded_field = state->view == LIVE_COMPONENT_FIELD_DETAIL &&
                                        state->component_detail_selection >= detail_count;
    if (state->component_detail_selection >= detail_count) {
        state->component_detail_selection = detail_count - 1;
    }
    if (invalid_expanded_component || invalid_expanded_field) {
        state->view = LIVE_COMPONENT_DETAIL;
        state->detail_scroll = 0;
    }
    if (state->component_detail_selection < state->component_detail_scroll) {
        state->component_detail_scroll = state->component_detail_selection;
    }
    if (state->component_detail_selection >= state->component_detail_scroll + DETAIL_VISIBLE_LINES) {
        state->component_detail_scroll = state->component_detail_selection - DETAIL_VISIBLE_LINES + 1;
    }
    const uint8_t maximum_detail_scroll = detail_count > DETAIL_VISIBLE_LINES
                                              ? detail_count - DETAIL_VISIBLE_LINES : 0;
    if (state->component_detail_scroll > maximum_detail_scroll) {
        state->component_detail_scroll = maximum_detail_scroll;
    }
}

static uint8_t detail_lines(DetailKind detail) {
    switch (detail) {
        case DETAIL_FILE:
            return 6;
        case DETAIL_IDENTITY:
            return 6;
        case DETAIL_PART:
            return 6;
        case DETAIL_SAFETY:
            return 6;
        default:
            return 0;
    }
}

}  // namespace

const DemoFixture &demo_fixture() { return DEMO; }

State initial_state() { return State{}; }

uint8_t selection_count(Section section) {
    const uint8_t index = static_cast<uint8_t>(section);
    return index < SECTION_COUNT ? SELECTION_COUNTS[index] : 0;
}

uint8_t detail_line_count(const State &state) {
    if (state.view == VIEW_ABOUT) return 6;
    return detail_lines(state.detail);
}

const char *section_name(Section section) {
    static const char *const NAMES[SECTION_COUNT] = {"FILE", "IDENTITY", "PARTS", "SAFETY"};
    const uint8_t index = static_cast<uint8_t>(section);
    return index < SECTION_COUNT ? NAMES[index] : "FILE";
}

Input map_key(int key) {
    // Direct punctuation navigation is intentionally scoped to Inspector. The
    // global reader continues to return ordinary punctuation everywhere else.
    if (key == ui_key::LEFT || key == ',' || key == 'a' || key == 'h') return INPUT_LEFT;
    if (key == ui_key::RIGHT || key == '/' || key == 'd' || key == 'l') return INPUT_RIGHT;
    if (key == ui_key::UP || key == ';' || key == 'w' || key == 'k') return INPUT_UP;
    if (key == ui_key::DOWN || key == '.' || key == 's' || key == 'j') return INPUT_DOWN;
    if (key == '\n') return INPUT_ENTER;
    if (key == 27) return INPUT_ESCAPE;
    if (key == 'r') return INPUT_RESCAN;
    return INPUT_NONE;
}

uint16_t browser_item_count(const BrowserState &state, const sdreadonly::FirmwareCatalog &catalog) {
    if (state.category == BROWSER_SCAN_ISSUES) return 0;
    uint16_t count = 0;
    for (uint16_t i = 0; i < catalog.count(); ++i) {
        const bool firmware = is_firmware_hint(catalog.entry(i).extension);
        if ((state.category == BROWSER_FIRMWARE && firmware) ||
            (state.category == BROWSER_OTHER_FILES && !firmware)) ++count;
    }
    return count;
}

bool browser_selected_catalog_index(const BrowserState &state, const sdreadonly::FirmwareCatalog &catalog,
                                    uint16_t *catalog_index) {
    if (!catalog_index || state.category == BROWSER_SCAN_ISSUES) return false;
    const uint8_t category = static_cast<uint8_t>(state.category);
    const uint16_t count = browser_item_count(state, catalog);
    if (category >= 2 || count == 0 || state.selection[category] >= count) return false;
    const uint16_t index = category_index_to_catalog(state.category, catalog, state.selection[category]);
    if (index == UINT16_MAX) return false;
    *catalog_index = index;
    return true;
}

BrowserEffect browser_transition(BrowserState *state, const sdreadonly::FirmwareCatalog &catalog, Input input,
                                 uint16_t *selected_catalog_index) {
    if (!state) return BROWSER_EFFECT_NONE;
    normalize_browser(state, catalog);
    if (input == INPUT_ESCAPE) return BROWSER_EFFECT_EXIT;
    if (input == INPUT_RESCAN) return BROWSER_EFFECT_RESCAN;
    if (input == INPUT_LEFT && state->category > BROWSER_FIRMWARE) {
        state->category = static_cast<BrowserCategory>(static_cast<uint8_t>(state->category) - 1);
        return BROWSER_EFFECT_REDRAW;
    }
    if (input == INPUT_RIGHT && state->category + 1 < BROWSER_CATEGORY_COUNT) {
        state->category = static_cast<BrowserCategory>(static_cast<uint8_t>(state->category) + 1);
        return BROWSER_EFFECT_REDRAW;
    }
    if (state->category == BROWSER_SCAN_ISSUES) {
        const uint8_t lines = catalog_issue_line_count(catalog.report());
        const uint8_t maximum_scroll = lines > DETAIL_VISIBLE_LINES ? lines - DETAIL_VISIBLE_LINES : 0;
        if (input == INPUT_UP && state->issue_scroll > 0) {
            --state->issue_scroll;
            return BROWSER_EFFECT_REDRAW;
        }
        if (input == INPUT_DOWN && state->issue_scroll < maximum_scroll) {
            ++state->issue_scroll;
            return BROWSER_EFFECT_REDRAW;
        }
        return BROWSER_EFFECT_NONE;
    }
    const uint8_t category = static_cast<uint8_t>(state->category);
    const uint16_t count = browser_item_count(*state, catalog);
    if (input == INPUT_UP && state->selection[category] > 0) {
        --state->selection[category];
        normalize_browser(state, catalog);
        return BROWSER_EFFECT_REDRAW;
    }
    if (input == INPUT_DOWN && state->selection[category] + 1 < count) {
        ++state->selection[category];
        normalize_browser(state, catalog);
        return BROWSER_EFFECT_REDRAW;
    }
    if (input == INPUT_ENTER && browser_selected_catalog_index(*state, catalog, selected_catalog_index)) {
        return BROWSER_EFFECT_SELECT;
    }
    return BROWSER_EFFECT_NONE;
}

void browser_restore_selection(BrowserState *state, const sdreadonly::FirmwareCatalog &catalog, const char *path) {
    if (!state) return;
    if (path && path[0]) {
        for (uint16_t i = 0; i < catalog.count(); ++i) {
            if (strcmp(catalog.entry(i).path, path) != 0) continue;
            const BrowserCategory category = is_firmware_hint(catalog.entry(i).extension) ? BROWSER_FIRMWARE
                                                                                          : BROWSER_OTHER_FILES;
            uint16_t ordinal = 0;
            for (uint16_t j = 0; j < i; ++j) {
                if (is_firmware_hint(catalog.entry(j).extension) == (category == BROWSER_FIRMWARE)) ++ordinal;
            }
            state->selection[static_cast<uint8_t>(category)] = ordinal;
            state->category = category;
            break;
        }
    }
    normalize_browser(state, catalog);
}

uint8_t catalog_issue_line_count(const sdreadonly::CatalogReport &report) {
    uint8_t count = 0;
    if (report.capacity_exhausted) ++count;
    if (report.over_size_limit) ++count;
    if (report.over_uint32) ++count;
    if (report.overlong_paths) ++count;
    if (report.inaccessible_roots) ++count;
    if (report.inaccessible_entries) ++count;
    if (report.missing_roots) ++count;
    if (report.duplicate_paths) ++count;
    return count ? count : 1;
}

const char *browser_category_name(BrowserCategory category) {
    static const char *const NAMES[BROWSER_CATEGORY_COUNT] = {"Firmware files", "Other Files", "Scan Issues"};
    return static_cast<uint8_t>(category) < BROWSER_CATEGORY_COUNT ? NAMES[static_cast<uint8_t>(category)]
                                                                   : "Firmware files";
}

const char *extension_hint_name(sdreadonly::ExtensionHint extension) {
    switch (extension) {
        case sdreadonly::EXTENSION_FWSC: return "FWSC hint";
        case sdreadonly::EXTENSION_UFW: return "UFW hint";
        case sdreadonly::EXTENSION_BIN: return "BIN hint";
        default: return "Other file";
    }
}

const char *source_directory_name(uint8_t root_index) {
    static const char *const ROOTS[] = {"/fm1/firmware", "/fm1", "/"};
    return root_index < sizeof(ROOTS) / sizeof(ROOTS[0]) ? ROOTS[root_index] : "Unknown";
}

void format_file_size(uint32_t bytes, char *output, size_t output_size) {
    if (!output || output_size == 0) return;
    if (bytes < 1024) {
        snprintf(output, output_size, "%lu B", static_cast<unsigned long>(bytes));
    } else if (bytes < 1024u * 1024u) {
        const uint32_t tenths = (bytes * 10u + 512u) / 1024u;
        snprintf(output, output_size, "%lu.%lu KiB", static_cast<unsigned long>(tenths / 10u),
                 static_cast<unsigned long>(tenths % 10u));
    } else {
        const uint32_t tenths = (bytes / 1024u * 10u + 512u) / 1024u;
        snprintf(output, output_size, "%lu.%lu MiB", static_cast<unsigned long>(tenths / 10u),
                 static_cast<unsigned long>(tenths % 10u));
    }
}

bool make_file_metadata(const sdreadonly::CatalogEntry &entry, bool file_available, uint32_t current_size,
                        uint32_t maximum_size, FileMetadata *out) {
    if (!out) return false;
    *out = FileMetadata{};
    memcpy(out->name, entry.name, sizeof(out->name));
    memcpy(out->path, entry.path, sizeof(out->path));
    out->catalog_size = entry.size;
    out->current_size = current_size;
    out->extension = entry.extension;
    out->root_index = entry.root_index;
    out->within_inspection_limit = entry.size <= maximum_size;
    if (!file_available) out->status = FILE_METADATA_UNAVAILABLE;
    else if (current_size != entry.size) out->status = FILE_METADATA_CHANGED;
    else out->status = FILE_METADATA_READY;
    return true;
}

const char *file_metadata_status_name(FileMetadataStatus status) {
    switch (status) {
        case FILE_METADATA_READY: return "READY FOR READ-ONLY INSPECTION";
        case FILE_METADATA_CHANGED: return "FILE CHANGED - RESCAN";
        default: return "FILE UNAVAILABLE - RESCAN";
    }
}

LiveState initial_live_state() { return LiveState{}; }

void live_inspection_finished(LiveState *state, const inspection::Result &result) {
    if (!state) return;
    state->detail_return_view = LIVE_RESULTS;
    state->section = inspection_presenter::SECTION_FILE;
    memset(state->selection, 0, sizeof(state->selection));
    memset(state->first_visible, 0, sizeof(state->first_visible));
    state->detail_scroll = 0;
    state->component_selection = 0;
    state->component_first_visible = 0;
    state->component_detail_selection = 0;
    state->component_detail_scroll = 0;
    if (result.status == inspection::STATUS_CANCELLED || result.error == inspection::ERROR_CANCELLED) {
        state->view = LIVE_CANCELLED;
    } else if (result.status == inspection::STATUS_FAILED) {
        state->view = LIVE_FAILURE;
    } else {
        state->view = LIVE_RESULTS;
    }
}

LiveEffect live_transition(LiveState *state, const inspection_presenter::Model *model, Input input,
                           uint16_t detail_line_count) {
    if (!state || input == INPUT_NONE) return LIVE_EFFECT_NONE;
    const LiveView view_before_normalize = state->view;
    normalize_live(state, model);
    if (state->view != view_before_normalize) return LIVE_EFFECT_REDRAW;
    if (state->view == LIVE_METADATA) {
        if (input == INPUT_ENTER) {
            state->view = LIVE_RUNNING;
            return LIVE_EFFECT_START_INSPECTION;
        }
        return input == INPUT_ESCAPE ? LIVE_EFFECT_BACK_TO_BROWSER : LIVE_EFFECT_NONE;
    }
    if (state->view == LIVE_RUNNING) {
        return input == INPUT_ESCAPE ? LIVE_EFFECT_REQUEST_CANCEL : LIVE_EFFECT_NONE;
    }
    if (state->view == LIVE_FAILURE || state->view == LIVE_CANCELLED) {
        if (input == INPUT_ESCAPE) {
            state->view = LIVE_METADATA;
            return LIVE_EFFECT_REDRAW;
        }
        if (input == INPUT_ENTER) {
            state->view = LIVE_RESULTS;
            normalize_live(state, model);
            return LIVE_EFFECT_REDRAW;
        }
        return LIVE_EFFECT_NONE;
    }
    if (state->view == LIVE_ROW_DETAIL) {
        if (input == INPUT_ESCAPE || input == INPUT_ENTER) {
            state->view = state->detail_return_view;
            state->detail_scroll = 0;
            return LIVE_EFFECT_REDRAW;
        }
        const uint16_t maximum_scroll = detail_line_count > DETAIL_VISIBLE_LINES
                                            ? detail_line_count - DETAIL_VISIBLE_LINES : 0;
        if (input == INPUT_UP && state->detail_scroll > 0) {
            --state->detail_scroll;
            return LIVE_EFFECT_REDRAW;
        }
        if (input == INPUT_DOWN && state->detail_scroll < maximum_scroll) {
            ++state->detail_scroll;
            return LIVE_EFFECT_REDRAW;
        }
        return LIVE_EFFECT_NONE;
    }
    if (state->view == LIVE_COMPONENT_LIST) {
        const uint8_t count = model ? inspection_presenter::component_list_count(*model) : 0;
        if (count == 0) {
            state->view = LIVE_RESULTS;
            state->section = inspection_presenter::SECTION_PARTS;
            return LIVE_EFFECT_REDRAW;
        }
        if (input == INPUT_ESCAPE) {
            state->view = LIVE_RESULTS;
            state->section = inspection_presenter::SECTION_PARTS;
            return LIVE_EFFECT_REDRAW;
        }
        if (input == INPUT_UP && state->component_selection > 0) {
            --state->component_selection;
            normalize_live(state, model);
            return LIVE_EFFECT_REDRAW;
        }
        if (input == INPUT_DOWN && state->component_selection + 1 < count) {
            ++state->component_selection;
            normalize_live(state, model);
            return LIVE_EFFECT_REDRAW;
        }
        if (input == INPUT_ENTER) {
            const uint8_t detail_count = inspection_presenter::component_detail_row_count(
                *model, state->component_selection);
            if (detail_count == 0) {
                normalize_live(state, model);
                return LIVE_EFFECT_REDRAW;
            }
            state->component_detail_selection = 0;
            state->component_detail_scroll = 0;
            state->view = LIVE_COMPONENT_DETAIL;
            return LIVE_EFFECT_REDRAW;
        }
        return LIVE_EFFECT_NONE;
    }
    if (state->view == LIVE_COMPONENT_DETAIL) {
        const uint8_t count = model ? inspection_presenter::component_detail_row_count(
                                          *model, state->component_selection) : 0;
        if (count == 0) {
            normalize_live(state, model);
            return LIVE_EFFECT_REDRAW;
        }
        if (input == INPUT_ESCAPE) {
            state->view = LIVE_COMPONENT_LIST;
            return LIVE_EFFECT_REDRAW;
        }
        if (input == INPUT_UP && state->component_detail_selection > 0) {
            --state->component_detail_selection;
            normalize_live(state, model);
            return LIVE_EFFECT_REDRAW;
        }
        if (input == INPUT_DOWN && state->component_detail_selection + 1 < count) {
            ++state->component_detail_selection;
            normalize_live(state, model);
            return LIVE_EFFECT_REDRAW;
        }
        if (input == INPUT_ENTER) {
            inspection_presenter::Row row;
            if (live_selected_component_detail_row(*state, model, &row) !=
                inspection_presenter::COMPONENT_ACCESS_OK) {
                normalize_live(state, model);
                return LIVE_EFFECT_REDRAW;
            }
            state->detail_scroll = 0;
            state->view = LIVE_COMPONENT_FIELD_DETAIL;
            return LIVE_EFFECT_REDRAW;
        }
        return LIVE_EFFECT_NONE;
    }
    if (state->view == LIVE_COMPONENT_FIELD_DETAIL) {
        inspection_presenter::Row row;
        if (live_selected_component_detail_row(*state, model, &row) !=
            inspection_presenter::COMPONENT_ACCESS_OK) {
            normalize_live(state, model);
            return LIVE_EFFECT_REDRAW;
        }
        const uint16_t maximum_scroll = detail_line_count > DETAIL_VISIBLE_LINES
                                            ? detail_line_count - DETAIL_VISIBLE_LINES : 0;
        if (state->detail_scroll > maximum_scroll) {
            state->detail_scroll = maximum_scroll;
            return LIVE_EFFECT_REDRAW;
        }
        if (input == INPUT_ESCAPE) {
            state->view = LIVE_COMPONENT_DETAIL;
            state->detail_scroll = 0;
            return LIVE_EFFECT_REDRAW;
        }
        if (input == INPUT_UP && state->detail_scroll > 0) {
            --state->detail_scroll;
            return LIVE_EFFECT_REDRAW;
        }
        if (input == INPUT_DOWN && state->detail_scroll < maximum_scroll) {
            ++state->detail_scroll;
            return LIVE_EFFECT_REDRAW;
        }
        return LIVE_EFFECT_NONE;
    }
    if (!live_is_findings(state->view) || !model) return LIVE_EFFECT_NONE;
    if (input == INPUT_ESCAPE) {
        state->view = LIVE_METADATA;
        return LIVE_EFFECT_REDRAW;
    }
    if (input == INPUT_LEFT || input == INPUT_RIGHT) {
        const uint8_t current = static_cast<uint8_t>(state->section);
        state->section = static_cast<inspection_presenter::Section>(
            input == INPUT_LEFT ? (current + inspection_presenter::SECTION_COUNT - 1) % inspection_presenter::SECTION_COUNT
                                : (current + 1) % inspection_presenter::SECTION_COUNT);
        normalize_live(state, model);
        return LIVE_EFFECT_REDRAW;
    }
    const uint8_t section = static_cast<uint8_t>(state->section);
    const uint8_t count = inspection_presenter::row_count(*model, state->section);
    if (input == INPUT_UP && state->selection[section] > 0) {
        --state->selection[section];
        normalize_live(state, model);
        return LIVE_EFFECT_REDRAW;
    }
    if (input == INPUT_DOWN && state->selection[section] + 1 < count) {
        ++state->selection[section];
        normalize_live(state, model);
        return LIVE_EFFECT_REDRAW;
    }
    if (input == INPUT_ENTER && count > 0) {
        if (state->section == inspection_presenter::SECTION_PARTS &&
            state->selection[section] == 1 && inspection_presenter::component_list_count(*model) > 0) {
            state->view = LIVE_COMPONENT_LIST;
            normalize_live(state, model);
            return LIVE_EFFECT_REDRAW;
        }
        state->detail_return_view = state->view;
        state->detail_scroll = 0;
        state->view = LIVE_ROW_DETAIL;
        return LIVE_EFFECT_REDRAW;
    }
    return LIVE_EFFECT_NONE;
}

uint8_t live_selected_row(const LiveState &state) {
    const uint8_t section = static_cast<uint8_t>(state.section);
    return section < inspection_presenter::SECTION_COUNT ? state.selection[section] : 0;
}

uint8_t live_first_visible_row(const LiveState &state) {
    const uint8_t section = static_cast<uint8_t>(state.section);
    return section < inspection_presenter::SECTION_COUNT ? state.first_visible[section] : 0;
}

inspection_presenter::ComponentAccessStatus live_selected_component_detail_row(
    const LiveState &state, const inspection_presenter::Model *model,
    inspection_presenter::Row *out) {
    if (!out) return inspection_presenter::COMPONENT_ACCESS_INVALID_ARGUMENT;
    *out = inspection_presenter::Row{};
    if (!model || !model->result) {
        return inspection_presenter::COMPONENT_ACCESS_RECORDS_UNAVAILABLE;
    }
    return inspection_presenter::component_detail_row_at(
        *model, state.component_selection, state.component_detail_selection, out);
}

uint16_t wrapped_text_line_count(const ui_type::Font &font, const char *text,
                                 int maximum_width) {
    return hub_ui::wrapped_line_count(font, text, maximum_width);
}

bool wrapped_text_line_at(const ui_type::Font &font, const char *text, int maximum_width,
                          uint16_t index, char *output, size_t output_size) {
    return hub_ui::wrapped_line_at(font, text, maximum_width, index, output, output_size);
}

Effect transition(State *state, Input input) {
    if (!state) return EFFECT_NONE;
    normalize(state);
    if (input == INPUT_NONE) return EFFECT_NONE;

    if (state->view == VIEW_ENTRY) {
        if (input == INPUT_UP && state->entry_selection > 0) {
            state->entry_selection--;
            return EFFECT_REDRAW;
        }
        if (input == INPUT_DOWN && state->entry_selection + 1 < ENTRY_ITEM_COUNT) {
            state->entry_selection++;
            return EFFECT_REDRAW;
        }
        if (input == INPUT_ENTER) {
            if (state->entry_selection == 0) return EFFECT_BROWSE_SD;
            if (state->entry_selection == 1) state->view = VIEW_DEMO;
            else state->view = VIEW_ABOUT;
            state->detail_scroll = 0;
            return EFFECT_REDRAW;
        }
        if (input == INPUT_ESCAPE) return EFFECT_EXIT;
        return EFFECT_NONE;
    }

    if (state->view == VIEW_DEMO) {
        if (input == INPUT_ESCAPE) {
            state->view = VIEW_ENTRY;
            return EFFECT_REDRAW;
        }
        if (input == INPUT_LEFT || input == INPUT_RIGHT) {
            const uint8_t current = static_cast<uint8_t>(state->section);
            state->section = static_cast<Section>(input == INPUT_LEFT ? (current + SECTION_COUNT - 1) % SECTION_COUNT
                                                                      : (current + 1) % SECTION_COUNT);
            return EFFECT_REDRAW;
        }
        const uint8_t section = static_cast<uint8_t>(state->section);
        uint8_t &selection = state->section_selection[section];
        const uint8_t count = selection_count(state->section);
        if (input == INPUT_UP && selection > 0) {
            selection--;
            return EFFECT_REDRAW;
        }
        if (input == INPUT_DOWN && selection + 1 < count) {
            selection++;
            return EFFECT_REDRAW;
        }
        if (input == INPUT_ENTER) {
            state->detail_scroll = 0;
            state->detail_part = 0;
            if (state->section == SECTION_FILE) state->detail = DETAIL_FILE;
            else if (state->section == SECTION_IDENTITY) state->detail = DETAIL_IDENTITY;
            else if (state->section == SECTION_PARTS) {
                state->detail = DETAIL_PART;
                state->detail_part = selection;
            } else state->detail = DETAIL_SAFETY;
            state->view = VIEW_DETAIL;
            return EFFECT_REDRAW;
        }
        return EFFECT_NONE;
    }

    if (state->view == VIEW_DETAIL) {
        if (input == INPUT_ESCAPE) {
            state->view = VIEW_DEMO;
            state->detail_scroll = 0;
            return EFFECT_REDRAW;
        }
    } else if (state->view == VIEW_ABOUT) {
        if (input == INPUT_ESCAPE) {
            state->view = VIEW_ENTRY;
            state->detail_scroll = 0;
            return EFFECT_REDRAW;
        }
    }

    const uint8_t lines = detail_line_count(*state);
    const uint8_t maximum_scroll = lines > DETAIL_VISIBLE_LINES ? lines - DETAIL_VISIBLE_LINES : 0;
    if (input == INPUT_UP && state->detail_scroll > 0) {
        state->detail_scroll--;
        return EFFECT_REDRAW;
    }
    if (input == INPUT_DOWN && state->detail_scroll < maximum_scroll) {
        state->detail_scroll++;
        return EFFECT_REDRAW;
    }
    return EFFECT_NONE;
}

bool truncate_label(const char *input, char *output, size_t output_size, size_t max_chars) {
    if (!output || output_size == 0) return false;
    output[0] = 0;
    if (!input) return false;

    const size_t input_length = strlen(input);
    size_t limit = max_chars;
    if (limit >= output_size) limit = output_size - 1;
    if (input_length <= limit) {
        memcpy(output, input, input_length + 1);
        return false;
    }
    if (limit <= 3) {
        for (size_t i = 0; i < limit; i++) output[i] = '.';
        output[limit] = 0;
        return true;
    }
    memcpy(output, input, limit - 3);
    memcpy(output + limit - 3, "...", 4);
    return true;
}

}  // namespace inspector_ui

#ifdef ARDUINO

#include "ui.h"
#include "inspector_fonts.h"
#include "sd_readonly.h"
#include "sdcard.h"
#include "ui_typography.h"

namespace inspector_ui {

namespace {

// Native Cardputer ADV layout: 240 x 135 landscape pixels.
static constexpr int SCREEN_W = 240;
static constexpr int SCREEN_H = 135;
static constexpr int HEADER_H = 24;
static constexpr int FOOTER_Y = 116, FOOTER_H = 19;
static constexpr int ROW_X = 5, ROW_W = 230, ROW_H = 20;
static constexpr int ROW_FIRST_Y = 27;
static constexpr int TEXT_X = 10, VALUE_X = 72;
static constexpr uint16_t COLOR_BG = 0x0000;
static constexpr uint16_t COLOR_PANEL = 0x0841;
static constexpr uint16_t COLOR_SELECTED = 0x10A2;
static constexpr uint16_t COLOR_SEPARATOR = 0x2945;
static constexpr uint16_t COLOR_ACCENT = ui::CYAN;
static constexpr uint16_t COLOR_PRIMARY = 0xEF7D;
static constexpr uint16_t COLOR_MUTED = 0x8C51;
static constexpr uint16_t COLOR_WARNING = ui::YELLOW;
static constexpr uint16_t COLOR_ERROR = ui::RED;
static constexpr uint16_t COLOR_SUCCESS = ui::GREEN;
static constexpr ui_type::Rect SCREEN_CLIP = {0, 0, SCREEN_W, SCREEN_H};
static sdreadonly::FirmwareCatalog catalog;
static BrowserState browser_state;
static char selected_path[sdreadonly::MAX_CATALOG_PATH];
static inspection::Workspace inspection_workspace;
static inspection::Result inspection_result;
static FileMetadata selected_metadata;
static inspection_presenter::Model presenter_model;
static inspection::Stage inspection_stage = inspection::STAGE_PREPARING;
static bool inspection_cancelled;
static uint32_t inspection_activity_drawn;

enum BrowseLoadStatus : uint8_t {
    BROWSE_LOAD_READY = 0,
    BROWSE_LOAD_NO_CARD,
    BROWSE_LOAD_MOUNT_FAILED,
};

static void lcd_pixel(void *, int16_t x, int16_t y, uint16_t color) { lcd.writePixel(x, y, color); }

static const ui_type::Surface SURFACE = {SCREEN_W, SCREEN_H, nullptr, lcd_pixel};

static int text(const ui_type::Font &font, int x, int y, const char *value, uint16_t color,
                uint16_t background = COLOR_BG, int spacing = 0, const ui_type::Rect &clip = SCREEN_CLIP) {
    return ui_type::draw_text(SURFACE, clip, font, x, y, value, color, background, spacing);
}

static void text_right(const ui_type::Font &font, int right, int y, const char *value, uint16_t color, int spacing = 0) {
    text(font, right - ui_type::text_width(font, value, spacing), y, value, color, COLOR_BG, spacing);
}

static void text_center(const ui_type::Font &font, int center, int y, const char *value, uint16_t color,
                        uint16_t background = COLOR_BG, int spacing = 0) {
    text(font, center - ui_type::text_width(font, value, spacing) / 2, y, value, color, background, spacing);
}

static void fitted_text(const ui_type::Font &font, int x, int y, int maximum_width, const char *value, uint16_t color,
                        uint16_t background = COLOR_BG, int spacing = 0) {
    char shortened[48];
    ui_type::ellipsize(font, value, maximum_width, shortened, sizeof shortened, spacing);
    const ui_type::Rect clip = {static_cast<int16_t>(x), static_cast<int16_t>(y), static_cast<int16_t>(maximum_width),
                                static_cast<int16_t>(font.line_height)};
    text(font, x, y, shortened, color, background, spacing, clip);
}

static void begin_screen(const char *title, const char *indicator, bool demo) {
    lcd.startWrite();
    lcd.fillScreen(COLOR_BG);
    text(inspector_fonts::Barlow18, 6, 0, title, COLOR_PRIMARY);
    if (demo) {
        const int badge_w = ui_type::text_width(inspector_fonts::Barlow15, "DEMO", 1) + 10;
        const int badge_x = indicator ? 164 : SCREEN_W - badge_w - 6;
        lcd.drawRoundRect(badge_x, 4, badge_w, 16, 3, COLOR_WARNING);
        text_center(inspector_fonts::Barlow15, badge_x + badge_w / 2, 2, "DEMO", COLOR_WARNING, COLOR_BG, 1);
    }
    if (indicator) {
        text_right(inspector_fonts::Barlow15, 234, 2, indicator, COLOR_MUTED);
    }
    lcd.drawFastHLine(0, HEADER_H - 1, SCREEN_W, COLOR_SEPARATOR);
}

static void end_screen(const char *footer) {
    lcd.drawFastHLine(0, FOOTER_Y, SCREEN_W, COLOR_SEPARATOR);
    text_center(inspector_fonts::Barlow15, SCREEN_W / 2, FOOTER_Y + 1, footer, COLOR_MUTED);
    lcd.endWrite();
}

static void draw_row(int row, bool selected, const char *label, const char *value, uint16_t value_color = COLOR_PRIMARY) {
    const int y = ROW_FIRST_Y + row * ROW_H;
    const uint16_t bg = selected ? COLOR_SELECTED : COLOR_BG;
    if (selected) {
        lcd.fillRect(ROW_X, y - 1, ROW_W, ROW_H - 1, bg);
        lcd.fillRect(ROW_X, y - 1, 2, ROW_H - 1, COLOR_ACCENT);
    }
    fitted_text(inspector_fonts::Barlow15, TEXT_X, y, VALUE_X - TEXT_X - 5, label,
                selected ? COLOR_PRIMARY : COLOR_MUTED, bg);
    fitted_text(inspector_fonts::Barlow15, VALUE_X, y, SCREEN_W - VALUE_X - 8, value,
                selected ? COLOR_PRIMARY : value_color, bg);
    if (!selected) lcd.drawFastHLine(TEXT_X, y + ROW_H - 2, SCREEN_W - TEXT_X - 8, COLOR_PANEL);
}

static void draw_entry(const State &state) {
    static const char *const ITEMS[ENTRY_ITEM_COUNT] = {"Browse SD", "Demo Inspection", "About Inspector"};
    begin_screen("Firmware Inspector", nullptr, false);
    for (uint8_t i = 0; i < ENTRY_ITEM_COUNT; i++) draw_row(i, state.entry_selection == i, "", ITEMS[i]);
    text(inspector_fonts::Barlow15, 10, 91, "SD METADATA", COLOR_PRIMARY, COLOR_BG, 1);
    text_right(inspector_fonts::Barlow15, 232, 91, "READ ONLY", COLOR_MUTED, 1);
    end_screen(";UP .DOWN ENTER ESC");
}

static void draw_demo(const State &state) {
    char page[4];
    snprintf(page, sizeof page, "%u/4", static_cast<unsigned>(state.section) + 1);
    begin_screen(section_name(state.section), page, true);
    const uint8_t selected = state.section_selection[static_cast<uint8_t>(state.section)];

    if (state.section == SECTION_FILE) {
        draw_row(0, selected == 0, "File", DEMO.file_name);
        draw_row(1, selected == 1, "Format", DEMO.format);
        draw_row(2, selected == 2, "Size", DEMO.size, COLOR_WARNING);
        draw_row(3, selected == 3, "Integrity", DEMO.integrity, COLOR_WARNING);
    } else if (state.section == SECTION_IDENTITY) {
        draw_row(0, selected == 0, "Identity", DEMO.identity, COLOR_WARNING);
        draw_row(1, selected == 1, "Evidence", DEMO.evidence, COLOR_WARNING);
        draw_row(2, selected == 2, "Status", DEMO.identity_status, COLOR_ERROR);
    } else if (state.section == SECTION_PARTS) {
        draw_row(0, selected == 0, DEMO.parts[0].label, DEMO.parts[0].identifier);
        draw_row(1, selected == 1, DEMO.parts[1].label, DEMO.parts[1].identifier);
        text(inspector_fonts::Barlow15, 10, 72, "UNVERIFIED COMPONENTS", COLOR_WARNING, COLOR_BG, 1);
    } else {
        lcd.fillRect(6, 29, 228, 30, COLOR_PANEL);
        lcd.fillRect(6, 29, 2, 30, COLOR_ERROR);
        text(inspector_fonts::Barlow18, 13, 31, DEMO.safety_status, COLOR_ERROR, COLOR_PANEL, 1);
        fitted_text(inspector_fonts::Barlow15, 10, 65, 222, DEMO.safety_summary, COLOR_PRIMARY);
        draw_row(3, selected == 0, "", "Safety details", COLOR_WARNING);
    }
    end_screen(";UP .DOWN ,LEFT /RIGHT ENTER ESC");
}

static const char *detail_line(const State &state, uint8_t line) {
    static char part_line[48];
    if (state.view == VIEW_ABOUT) {
        static const char *const LINES[] = {"Read-only SD inspection", "Demo remains separate", "Content-first detection",
                                             "No device connection", "Authority always NONE", "Inspection: Phase 4.4"};
        return LINES[line];
    }
    if (state.detail == DETAIL_FILE) {
        static const char *const LINES[] = {"Full filename:", "TEST_PACKAGE.fwsc", "Format: FWSC", "Size: DEMO VALUE",
                                             "Integrity: DEMO VALUE", "Source: fixed DEMO fixture"};
        return LINES[line];
    }
    if (state.detail == DETAIL_IDENTITY) {
        static const char *const LINES[] = {"Identity: Unknown", "Evidence: Insufficient", "Structure is not identity",
                                             "Filenames do not prove it", "Recognition does not", "authorise flashing"};
        return LINES[line];
    }
    if (state.detail == DETAIL_PART) {
        const DemoPart &part = DEMO.parts[state.detail_part < MAX_PARTS ? state.detail_part : 0];
        switch (line) {
            case 0:
                snprintf(part_line, sizeof part_line, "Component: %u", static_cast<unsigned>(state.detail_part) + 1);
                return part_line;
            case 1:
                return part.identifier;
            case 2:
                return part.type;
            case 3:
                return "Size: DEMO VALUE";
            case 4:
                return part.role;
            default:
                return "No address claimed";
        }
    }
    static const char *const SAFETY_LINES[] = {"NOT EVALUATED", "Recipe trust not verified", "Backup not verified",
                                                "Recovery not verified", "Flashing: BLOCKED", "This demo cannot flash"};
    return SAFETY_LINES[line];
}

static void draw_detail(const State &state) {
    const bool about = state.view == VIEW_ABOUT;
    const char *title = about ? "About Inspector" : "Details";
    const bool demo = state.view == VIEW_DETAIL;
    begin_screen(title, nullptr, demo);
    const uint8_t count = detail_line_count(state);
    for (uint8_t row = 0; row < DETAIL_VISIBLE_LINES; row++) {
        const uint8_t line = state.detail_scroll + row;
        if (line >= count) break;
        uint16_t color = COLOR_PRIMARY;
        if (state.detail == DETAIL_SAFETY && line == 0) color = COLOR_ERROR;
        else if (strstr(detail_line(state, line), "Unknown") || strstr(detail_line(state, line), "Insufficient") ||
                 strstr(detail_line(state, line), "Unverified") || strstr(detail_line(state, line), "not verified")) {
            color = COLOR_WARNING;
        } else if (strstr(detail_line(state, line), "verified success")) {
            color = COLOR_SUCCESS;
        }
        fitted_text(inspector_fonts::Barlow15, 9, ROW_FIRST_Y + row * ROW_H, 222, detail_line(state, line), color);
        if (row + 1 < DETAIL_VISIBLE_LINES) {
            lcd.drawFastHLine(9, ROW_FIRST_Y + row * ROW_H + 18, 222, COLOR_PANEL);
        }
    }
    end_screen(count > DETAIL_VISIBLE_LINES ? ";UP .DOWN SCROLL ESC" : "ESC BACK");
}

static void draw(const State &state) {
    if (state.view == VIEW_ENTRY) draw_entry(state);
    else if (state.view == VIEW_DEMO) draw_demo(state);
    else draw_detail(state);
}

static const char *issue_line(const sdreadonly::CatalogReport &report, uint8_t wanted) {
    static char line[48];
    uint8_t current = 0;
#define ISSUE_LINE(condition, format, value)                                                                            \
    do {                                                                                                                \
        if (condition) {                                                                                                \
            if (current == wanted) {                                                                                    \
                snprintf(line, sizeof line, format, value);                                                            \
                return line;                                                                                            \
            }                                                                                                           \
            ++current;                                                                                                  \
        }                                                                                                               \
    } while (0)
    ISSUE_LINE(report.capacity_exhausted, "Catalog full: first %u kept",
               static_cast<unsigned>(sdreadonly::MAX_CATALOG_ENTRIES));
    ISSUE_LINE(report.over_size_limit, "Oversized files skipped: %u", static_cast<unsigned>(report.over_size_limit));
    ISSUE_LINE(report.over_uint32, "Files above 4 GiB skipped: %u", static_cast<unsigned>(report.over_uint32));
    ISSUE_LINE(report.overlong_paths, "Paths too long skipped: %u", static_cast<unsigned>(report.overlong_paths));
    ISSUE_LINE(report.inaccessible_roots, "Inaccessible folders: %u",
               static_cast<unsigned>(report.inaccessible_roots));
    ISSUE_LINE(report.inaccessible_entries, "Inaccessible files: %u",
               static_cast<unsigned>(report.inaccessible_entries));
    ISSUE_LINE(report.missing_roots, "Search folders absent: %u", static_cast<unsigned>(report.missing_roots));
    ISSUE_LINE(report.duplicate_paths, "Duplicate paths ignored: %u", static_cast<unsigned>(report.duplicate_paths));
#undef ISSUE_LINE
    return "No scan issues";
}

static void draw_browser_status(BrowseLoadStatus status) {
    begin_screen("Browse SD", nullptr, false);
    const char *headline = status == BROWSE_LOAD_NO_CARD ? "NO SD CARD" : "SD MOUNT FAILED";
    text_center(inspector_fonts::Barlow18, SCREEN_W / 2, 35, headline, COLOR_ERROR, COLOR_BG, 1);
    fitted_text(inspector_fonts::Barlow15, 10, 66, 220,
                status == BROWSE_LOAD_NO_CARD ? "Insert a readable FAT SD card" : "Filesystem could not be mounted",
                COLOR_PRIMARY);
    fitted_text(inspector_fonts::Barlow15, 10, 86, 220, "No files were selected or opened", COLOR_MUTED);
    end_screen("R RESCAN   ESC BACK");
}

static void draw_browser(const BrowserState &state) {
    char indicator[16];
    if (state.category == BROWSER_SCAN_ISSUES) {
        snprintf(indicator, sizeof indicator, "%u issues",
                 static_cast<unsigned>(catalog_issue_line_count(catalog.report())));
    } else {
        const uint16_t count = browser_item_count(state, catalog);
        const uint8_t category = static_cast<uint8_t>(state.category);
        snprintf(indicator, sizeof indicator, "%u/%u",
                 static_cast<unsigned>(count ? state.selection[category] + 1 : 0), static_cast<unsigned>(count));
    }
    begin_screen(browser_category_name(state.category), indicator, false);
    if (state.category == BROWSER_SCAN_ISSUES) {
        const uint8_t count = catalog_issue_line_count(catalog.report());
        for (uint8_t row = 0; row < DETAIL_VISIBLE_LINES; ++row) {
            const uint8_t line = state.issue_scroll + row;
            if (line >= count) break;
            fitted_text(inspector_fonts::Barlow15, 9, ROW_FIRST_Y + row * ROW_H, 222,
                        issue_line(catalog.report(), line), line == 0 && catalog.report().capacity_exhausted
                                                             ? COLOR_WARNING : COLOR_PRIMARY);
        }
        end_screen(";/. SCROLL  ,/ TAB  R  ESC");
        return;
    }

    const uint8_t category = static_cast<uint8_t>(state.category);
    const uint16_t count = browser_item_count(state, catalog);
    if (count == 0) {
        fitted_text(inspector_fonts::Barlow18, 10, 36, 220,
                    state.category == BROWSER_FIRMWARE ? "No firmware files" : "No other files", COLOR_MUTED);
        fitted_text(inspector_fonts::Barlow15, 10, 66, 220, "Use , or / to change category", COLOR_PRIMARY);
        if (catalog.report().over_size_limit || catalog.report().overlong_paths || catalog.report().capacity_exhausted) {
            fitted_text(inspector_fonts::Barlow15, 10, 86, 220, "See Scan Issues for skipped files", COLOR_WARNING);
        }
        end_screen(",/ TAB   R RESCAN   ESC");
        return;
    }

    for (uint8_t row = 0; row < BROWSER_VISIBLE_ROWS; ++row) {
        const uint16_t ordinal = state.first_visible[category] + row;
        if (ordinal >= count) break;
        const uint16_t index = category_index_to_catalog(state.category, catalog, ordinal);
        if (index == UINT16_MAX) break;
        const sdreadonly::CatalogEntry &entry = catalog.entry(index);
        const bool selected = ordinal == state.selection[category];
        const int y = ROW_FIRST_Y + row * ROW_H;
        const uint16_t background = selected ? COLOR_SELECTED : COLOR_BG;
        if (selected) {
            lcd.fillRect(ROW_X, y - 1, ROW_W, ROW_H - 1, background);
            lcd.fillRect(ROW_X, y - 1, 2, ROW_H - 1, COLOR_ACCENT);
        }
        char size_text[16];
        format_file_size(entry.size, size_text, sizeof size_text);
        const int size_width = ui_type::text_width(inspector_fonts::Barlow15, size_text, 0);
        fitted_text(inspector_fonts::Barlow15, 11, y, 210 - size_width, entry.name,
                    selected ? COLOR_PRIMARY : COLOR_MUTED, background);
        text(inspector_fonts::Barlow15, 232 - size_width, y, size_text,
             selected ? COLOR_PRIMARY : COLOR_MUTED, background);
        if (!selected) lcd.drawFastHLine(11, y + ROW_H - 2, 218, COLOR_PANEL);
    }
    end_screen(";UP .DOWN ENTER ,/ TAB R ESC");
}

static uint16_t presenter_color(inspection_presenter::Emphasis emphasis) {
    switch (emphasis) {
        case inspection_presenter::EMPHASIS_MUTED: return COLOR_MUTED;
        case inspection_presenter::EMPHASIS_VERIFIED: return COLOR_SUCCESS;
        case inspection_presenter::EMPHASIS_WARNING: return COLOR_WARNING;
        case inspection_presenter::EMPHASIS_ERROR: return COLOR_ERROR;
        default: return COLOR_PRIMARY;
    }
}

static bool component_access_ok(inspection_presenter::ComponentAccessStatus status) {
    switch (status) {
        case inspection_presenter::COMPONENT_ACCESS_OK:
            return true;
        case inspection_presenter::COMPONENT_ACCESS_RECORDS_UNAVAILABLE:
        case inspection_presenter::COMPONENT_ACCESS_OUT_OF_RANGE:
        case inspection_presenter::COMPONENT_ACCESS_INVALID_ARGUMENT:
        default:
            return false;
    }
}

static bool presenter_row_named(inspection_presenter::Section section, const char *label,
                                inspection_presenter::Row *out) {
    const uint8_t count = inspection_presenter::row_count(presenter_model, section);
    for (uint8_t i = 0; i < count; ++i) {
        inspection_presenter::Row row;
        if (inspection_presenter::row_at(presenter_model, section, i, &row) && strcmp(row.label, label) == 0) {
            if (out) *out = row;
            return true;
        }
    }
    return false;
}

static void draw_file_metadata(const FileMetadata &metadata) {
    begin_screen("File Metadata", nullptr, false);
    char size[24];
    format_file_size(metadata.catalog_size, size, sizeof size);
    draw_row(0, false, "File", metadata.name);
    draw_row(1, false, "Path", metadata.path, COLOR_MUTED);
    draw_row(2, false, "Size", size);
    draw_row(3, true, "Inspect File", file_metadata_status_name(metadata.status),
             metadata.status == FILE_METADATA_READY ? COLOR_PRIMARY : COLOR_ERROR);
    end_screen("ENTER INSPECT   ESC BROWSER");
}

static void draw_inspection_running() {
    begin_screen("Inspecting File", nullptr, false);
    fitted_text(inspector_fonts::Barlow18, 10, 31, 220, selected_metadata.name, COLOR_PRIMARY);
    fitted_text(inspector_fonts::Barlow15, 10, 61, 220, inspection::stage_name(inspection_stage), COLOR_WARNING);
    static const char *const PULSE[] = {"READING .", "READING ..", "READING ..."};
    const uint8_t pulse = static_cast<uint8_t>((millis() / 250u) % 3u);
    text(inspector_fonts::Barlow15, 10, 84, PULSE[pulse], COLOR_MUTED, COLOR_BG, 1);
    fitted_text(inspector_fonts::Barlow15, 10, 101, 220, "Read-only; no firmware writes", COLOR_MUTED);
    end_screen("ESC CANCEL INSPECTION");
}

static void draw_live_results(const LiveState &state) {
    const uint8_t count = inspection_presenter::row_count(presenter_model, state.section);
    const uint8_t selected = live_selected_row(state);
    const uint8_t first = live_first_visible_row(state);
    char indicator[12];
    snprintf(indicator, sizeof indicator, "%u/%u %u/4", static_cast<unsigned>(count ? selected + 1 : 0),
             static_cast<unsigned>(count), static_cast<unsigned>(state.section) + 1);
    begin_screen(inspection_presenter::section_name(state.section), indicator, false);
    for (uint8_t visible = 0; visible < BROWSER_VISIBLE_ROWS; ++visible) {
        const uint8_t index = first + visible;
        if (index >= count) break;
        inspection_presenter::Row row;
        if (!inspection_presenter::row_at(presenter_model, state.section, index, &row)) break;
        if (state.section == inspection_presenter::SECTION_PARTS && index == 1 &&
            inspection_presenter::component_list_count(presenter_model) > 0) {
            snprintf(row.label, sizeof row.label, "Browse components");
            snprintf(row.value, sizeof row.value, "ENTER verified component list");
            row.emphasis = inspection_presenter::EMPHASIS_VERIFIED;
            row.truncated = false;
        }
        draw_row(visible, index == selected, row.label, row.value, presenter_color(row.emphasis));
    }
    if (first > 0) lcd.fillTriangle(232, 27, 228, 32, 236, 32, COLOR_ACCENT);
    if (first + BROWSER_VISIBLE_ROWS < count) lcd.fillTriangle(232, 112, 228, 107, 236, 107, COLOR_ACCENT);
    end_screen(";/. ROW  ,/ SECTION  ENTER ESC");
}

static bool selected_expanded_row(const LiveState &state, inspection_presenter::Row *out) {
    if (state.view == LIVE_COMPONENT_FIELD_DETAIL) {
        return live_selected_component_detail_row(state, &presenter_model, out) ==
               inspection_presenter::COMPONENT_ACCESS_OK;
    }
    return inspection_presenter::row_at(presenter_model, state.section, live_selected_row(state), out);
}

static uint16_t selected_detail_line_count(const LiveState &state) {
    inspection_presenter::Row row;
    if (!selected_expanded_row(state, &row)) return 0;
    const uint16_t value_lines = wrapped_text_line_count(inspector_fonts::Barlow15, row.value, 222);
    return static_cast<uint16_t>(1u + value_lines + (row.truncated ? 1u : 0u));
}

static bool selected_detail_line(const LiveState &state, uint16_t index, char *output, size_t output_size) {
    if (!output || output_size == 0) return false;
    inspection_presenter::Row row;
    if (!selected_expanded_row(state, &row)) return false;
    if (index == 0) {
        snprintf(output, output_size, "%s", row.label);
        return true;
    }
    const uint16_t value_lines = wrapped_text_line_count(inspector_fonts::Barlow15, row.value, 222);
    if (index <= value_lines) {
        return wrapped_text_line_at(inspector_fonts::Barlow15, row.value, 222, index - 1,
                                    output, output_size);
    }
    if (row.truncated && index == value_lines + 1) {
        snprintf(output, output_size, "SOURCE VALUE TRUNCATED");
        return true;
    }
    return false;
}

static void draw_live_detail(const LiveState &state) {
    inspection_presenter::Row selected;
    if (!selected_expanded_row(state, &selected)) return;
    const uint16_t count = selected_detail_line_count(state);
    char indicator[16];
    snprintf(indicator, sizeof indicator, "%u/%u%s", static_cast<unsigned>(state.detail_scroll + 1),
             static_cast<unsigned>(count > DETAIL_VISIBLE_LINES ? count - DETAIL_VISIBLE_LINES + 1 : 1),
             selected.truncated ? " TRUNC" : "");
    begin_screen(state.view == LIVE_COMPONENT_FIELD_DETAIL ? "Component Field" : "Row Detail",
                 indicator, false);
    for (uint8_t row = 0; row < DETAIL_VISIBLE_LINES; ++row) {
        const uint16_t line_index = state.detail_scroll + row;
        if (line_index >= count) break;
        char line[hub_ui::WRAP_LINE_CHARS];
        if (!selected_detail_line(state, line_index, line, sizeof line)) break;
        uint16_t color = line_index == 0 ? COLOR_MUTED : presenter_color(selected.emphasis);
        if (selected.truncated && line_index + 1 == count) color = COLOR_WARNING;
        fitted_text(inspector_fonts::Barlow15, 9, ROW_FIRST_Y + row * ROW_H, 222, line, color);
        if (row + 1 < DETAIL_VISIBLE_LINES) lcd.drawFastHLine(9, ROW_FIRST_Y + row * ROW_H + 18, 222, COLOR_PANEL);
    }
    if (state.view == LIVE_COMPONENT_FIELD_DETAIL) {
        end_screen(count > DETAIL_VISIBLE_LINES ? ";UP .DOWN SCROLL   ESC BACK" : "ESC BACK");
    } else {
        end_screen(count > DETAIL_VISIBLE_LINES ? ";UP .DOWN SCROLL ENTER/ESC" : "ENTER OR ESC BACK");
    }
}

static void draw_component_unavailable() {
    begin_screen("FWSC Components", nullptr, false);
    fitted_text(inspector_fonts::Barlow18, 10, 34, 220, "COMPONENTS UNAVAILABLE", COLOR_WARNING);
    fitted_text(inspector_fonts::Barlow15, 10, 65, 220, "Verified component records are not available", COLOR_PRIMARY);
    fitted_text(inspector_fonts::Barlow15, 10, 87, 220, "Return to PARTS", COLOR_MUTED);
    end_screen("ESC BACK");
}

static void draw_component_list(const LiveState &state) {
    const uint8_t count = inspection_presenter::component_list_count(presenter_model);
    if (count == 0) {
        draw_component_unavailable();
        return;
    }
    char indicator[12];
    snprintf(indicator, sizeof indicator, "%u/%u",
             static_cast<unsigned>(state.component_selection) + 1u, static_cast<unsigned>(count));
    begin_screen("FWSC Components", indicator, false);
    for (uint8_t visible = 0; visible < BROWSER_VISIBLE_ROWS; ++visible) {
        const uint8_t index = state.component_first_visible + visible;
        if (index >= count) break;
        inspection_presenter::Row row;
        const inspection_presenter::ComponentAccessStatus status =
            inspection_presenter::component_list_row_at(presenter_model, index, &row);
        if (!component_access_ok(status)) {
            draw_row(visible, false, "Components", "UNAVAILABLE", COLOR_WARNING);
            end_screen("ESC BACK TO PARTS");
            return;
        }
        draw_row(visible, index == state.component_selection, row.label, row.value,
                 presenter_color(row.emphasis));
    }
    if (state.component_first_visible > 0) {
        lcd.fillTriangle(232, 27, 228, 32, 236, 32, COLOR_ACCENT);
    }
    if (state.component_first_visible + BROWSER_VISIBLE_ROWS < count) {
        lcd.fillTriangle(232, 112, 228, 107, 236, 107, COLOR_ACCENT);
    }
    end_screen(";UP .DOWN ENTER   ESC PARTS");
}

static void draw_component_detail(const LiveState &state) {
    const uint8_t count = inspection_presenter::component_detail_row_count(
        presenter_model, state.component_selection);
    if (count == 0) {
        draw_component_unavailable();
        return;
    }
    const uint8_t component_count = inspection_presenter::component_list_count(presenter_model);
    char indicator[16];
    snprintf(indicator, sizeof indicator, "%u/%u %u/%u",
             static_cast<unsigned>(state.component_selection) + 1u,
             static_cast<unsigned>(component_count),
             static_cast<unsigned>(state.component_detail_selection) + 1u,
             static_cast<unsigned>(count));
    begin_screen("Component Detail", indicator, false);
    for (uint8_t visible = 0; visible < DETAIL_VISIBLE_LINES; ++visible) {
        const uint8_t index = state.component_detail_scroll + visible;
        if (index >= count) break;
        inspection_presenter::Row row;
        const inspection_presenter::ComponentAccessStatus status =
            inspection_presenter::component_detail_row_at(
                presenter_model, state.component_selection, index, &row);
        if (!component_access_ok(status)) {
            draw_row(visible, false, "Component", "UNAVAILABLE", COLOR_WARNING);
            end_screen("ESC BACK TO PARTS");
            return;
        }
        draw_row(visible, index == state.component_detail_selection, row.label, row.value,
                 presenter_color(row.emphasis));
    }
    if (state.component_detail_scroll > 0) {
        lcd.fillTriangle(232, 27, 228, 32, 236, 32, COLOR_ACCENT);
    }
    if (state.component_detail_scroll + DETAIL_VISIBLE_LINES < count) {
        lcd.fillTriangle(232, 112, 228, 107, 236, 107, COLOR_ACCENT);
    }
    end_screen(";UP .DOWN ENTER   ESC LIST");
}

static void draw_live_terminal(const LiveState &state) {
    const bool cancelled = state.view == LIVE_CANCELLED;
    begin_screen(cancelled ? "Inspection Cancelled" : "Inspection Failed", nullptr, false);
    inspection_presenter::Row error;
    inspection_presenter::Row explanation;
    presenter_row_named(inspection_presenter::SECTION_FILE, "Error", &error);
    presenter_row_named(inspection_presenter::SECTION_FILE, "Explanation", &explanation);
    fitted_text(inspector_fonts::Barlow18, 10, 30, 220, cancelled ? "CANCELLED" : inspection::outcome_name(inspection_result.outcome),
                cancelled ? COLOR_WARNING : COLOR_ERROR);
    draw_row(1, false, error.label, error.value, presenter_color(error.emphasis));
    draw_row(2, false, "Meaning", explanation.value, presenter_color(explanation.emphasis));
    fitted_text(inspector_fonts::Barlow15, 10, 91, 220, "No firmware writes were performed", COLOR_MUTED);
    end_screen("ENTER FINDINGS   ESC METADATA");
}

static void draw_live(const LiveState &state) {
    if (state.view == LIVE_METADATA) draw_file_metadata(selected_metadata);
    else if (state.view == LIVE_RUNNING) draw_inspection_running();
    else if (state.view == LIVE_RESULTS) draw_live_results(state);
    else if (state.view == LIVE_ROW_DETAIL) draw_live_detail(state);
    else if (state.view == LIVE_COMPONENT_LIST) draw_component_list(state);
    else if (state.view == LIVE_COMPONENT_DETAIL) draw_component_detail(state);
    else if (state.view == LIVE_COMPONENT_FIELD_DETAIL) draw_live_detail(state);
    else draw_live_terminal(state);
}

static bool poll_inspection_cancel(void *) {
    const int key = ui::read_key();
    if (key == 27) inspection_cancelled = true;
    const uint32_t now = millis();
    if (now - inspection_activity_drawn >= 120u) {
        inspection_activity_drawn = now;
        draw_inspection_running();
    }
    return inspection_cancelled;
}

static void publish_inspection_stage(void *, inspection::Stage stage) {
    inspection_stage = stage;
    draw_inspection_running();
}

static void inspect_selected_file(LiveState *state) {
    inspection_result = inspection::Result{};
    presenter_model = inspection_presenter::Model{};
    inspection_cancelled = false;
    inspection_stage = inspection::STAGE_PREPARING;
    inspection_activity_drawn = millis();
    draw_inspection_running();
    inspection::Options options;
    options.cancel = poll_inspection_cancel;
    options.stage = publish_inspection_stage;
    sdreadonly::inspect_file(selected_metadata.path, selected_metadata.catalog_size,
                             &inspection_result, &inspection_workspace, options);
    inspection_presenter::make_model(
        inspection_result, {selected_metadata.name, selected_metadata.path}, &presenter_model);
    if (inspection_result.error == inspection::ERROR_FILE_SIZE_CHANGED) {
        selected_metadata.status = FILE_METADATA_CHANGED;
        selected_metadata.current_size = inspection_result.file_size;
    } else if (inspection_result.error == inspection::ERROR_OPEN_FAILED) {
        selected_metadata.status = FILE_METADATA_UNAVAILABLE;
        selected_metadata.current_size = 0;
    }
    live_inspection_finished(state, inspection_result);
    draw_live(*state);
    ui::wait_released();
}

static BrowseLoadStatus rescan_browser() {
    const SdReadOnlyMountStatus mount = sd_mount_read_only_status();
    if (mount != SD_READ_ONLY_MOUNTED) {
        catalog.clear();
        browser_restore_selection(&browser_state, catalog, nullptr);
        selected_path[0] = 0;
        return mount == SD_READ_ONLY_NO_CARD ? BROWSE_LOAD_NO_CARD : BROWSE_LOAD_MOUNT_FAILED;
    }
    sdreadonly::CatalogOptions options;
    options.filters = sdreadonly::FILTER_INSPECTOR;
    options.maximum_size = sdreadonly::DEFAULT_MAX_INSPECTION_SIZE;
    sdreadonly::scan_firmware_catalog(&catalog, options);
    browser_restore_selection(&browser_state, catalog, selected_path);
    uint16_t selected = 0;
    if (browser_selected_catalog_index(browser_state, catalog, &selected)) {
        snprintf(selected_path, sizeof selected_path, "%s", catalog.entry(selected).path);
    } else {
        selected_path[0] = 0;
    }
    return BROWSE_LOAD_READY;
}

static void run_metadata(const sdreadonly::CatalogEntry &entry) {
    sdreadonly::SdFileStream probe;
    const bool available = probe.open(entry.path);
    const uint32_t current_size = available ? probe.size : 0;
    probe.close();
    make_file_metadata(entry, available, current_size, sdreadonly::DEFAULT_MAX_INSPECTION_SIZE, &selected_metadata);
    inspection_result = inspection::Result{};
    presenter_model = inspection_presenter::Model{};
    LiveState state = initial_live_state();
    draw_live(state);
    ui::wait_released();
    for (;;) {
        Input input = map_key(ui::read_key());
        if (input == INPUT_NONE) {
            delay(15);
            continue;
        }
        if (state.view == LIVE_METADATA && input == INPUT_ENTER &&
            selected_metadata.status != FILE_METADATA_READY) {
            input = INPUT_NONE;
        }
        const uint16_t detail_lines =
            (state.view == LIVE_ROW_DETAIL || state.view == LIVE_COMPONENT_FIELD_DETAIL)
                ? selected_detail_line_count(state) : 0;
        const LiveEffect effect = live_transition(&state, presenter_model.result ? &presenter_model : nullptr,
                                                  input, detail_lines);
        if (effect == LIVE_EFFECT_BACK_TO_BROWSER) {
            inspection_result = inspection::Result{};
            presenter_model = inspection_presenter::Model{};
            ui::wait_released();
            return;
        }
        if (effect == LIVE_EFFECT_START_INSPECTION) inspect_selected_file(&state);
        else if (effect == LIVE_EFFECT_REDRAW) draw_live(state);
    }
}

static void run_browser() {
    BrowseLoadStatus load_status = rescan_browser();
    if (load_status == BROWSE_LOAD_READY) draw_browser(browser_state);
    else draw_browser_status(load_status);
    ui::wait_released();
    for (;;) {
        const Input input = map_key(ui::read_key());
        if (input == INPUT_NONE) {
            delay(15);
            continue;
        }
        if (load_status != BROWSE_LOAD_READY) {
            if (input == INPUT_ESCAPE) {
                ui::wait_released();
                return;
            }
            if (input == INPUT_RESCAN) {
                load_status = rescan_browser();
                if (load_status == BROWSE_LOAD_READY) draw_browser(browser_state);
                else draw_browser_status(load_status);
            }
            continue;
        }

        uint16_t selected = 0;
        const BrowserEffect effect = browser_transition(&browser_state, catalog, input, &selected);
        if (effect == BROWSER_EFFECT_EXIT) {
            ui::wait_released();
            return;
        }
        if (effect == BROWSER_EFFECT_RESCAN) {
            load_status = rescan_browser();
            if (load_status == BROWSE_LOAD_READY) draw_browser(browser_state);
            else draw_browser_status(load_status);
            continue;
        }
        if (effect == BROWSER_EFFECT_SELECT) {
            const sdreadonly::CatalogEntry selected_entry = catalog.entry(selected);
            snprintf(selected_path, sizeof selected_path, "%s", selected_entry.path);
            ui::wait_released();
            run_metadata(selected_entry);
            draw_browser(browser_state);
            ui::wait_released();
            continue;
        }
        if (effect == BROWSER_EFFECT_REDRAW) draw_browser(browser_state);
    }
}

}  // namespace

void run() {
    State state = initial_state();
    draw(state);
    ui::wait_released();
    for (;;) {
        const int key = ui::read_key();
        if (!key) {
            delay(15);
            continue;
        }
        const Effect effect = transition(&state, map_key(key));
        if (effect == EFFECT_EXIT) {
            ui::wait_released();
            return;
        }
        if (effect == EFFECT_BROWSE_SD) {
            ui::wait_released();
            run_browser();
            draw(state);
            ui::wait_released();
            continue;
        }
        if (effect == EFFECT_REDRAW) draw(state);
    }
}

}  // namespace inspector_ui

#endif