#include "inspector_ui.h"

#include <stdio.h>
#include <string.h>

#include "hub_ui.h"
#include "ui_keys.h"

namespace inspector_ui {

namespace {

static sd_firmware_browser_ui::CatalogView browser_view(
    BrowserCategory category, const sdreadonly::FirmwareCatalog &catalog) {
    return {&catalog, browser_category_filter(category)};
}

static void normalize_browser(BrowserState *state, const sdreadonly::FirmwareCatalog &catalog) {
    if (!state) return;
    if (static_cast<uint8_t>(state->category) >= BROWSER_CATEGORY_COUNT) state->category = BROWSER_FIRMWARE;
    if (state->category != BROWSER_SCAN_ISSUES) {
        const uint8_t category = static_cast<uint8_t>(state->category);
        const auto view = browser_view(state->category, catalog);
        sd_firmware_browser_ui::transition(&state->files[category], view, contextual_ui::INPUT_NONE);
    }
    const uint8_t issue_lines = catalog_issue_line_count(state->issue_report);
    const uint8_t maximum_issue_scroll = issue_lines > DETAIL_VISIBLE_LINES ? issue_lines - DETAIL_VISIBLE_LINES : 0;
    if (state->issue_scroll > maximum_issue_scroll) state->issue_scroll = maximum_issue_scroll;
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
    if (static_cast<uint8_t>(state->section) >= SECTION_COUNT) {
        state->section = SECTION_OVERVIEW;
    }
    for (uint8_t section = 0; section < SECTION_COUNT; ++section) {
        const auto typed = static_cast<Section>(section);
        const uint8_t count = model ? section_row_count(*model, typed) : 0;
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
            if (has_model) state->section = SECTION_CONTENTS;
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

}  // namespace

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
    if (key == '4') return INPUT_ESCAPE;
    if (key == '5') return INPUT_DETAILS;
    if (key == '6') return INPUT_ENTER;
    return INPUT_NONE;
}

bool inspection_cancel_key(int key) { return key == 27 || key == '4'; }

uint16_t browser_item_count(const BrowserState &state, const sdreadonly::FirmwareCatalog &catalog) {
    if (state.category == BROWSER_SCAN_ISSUES) return 0;
    return sd_firmware_browser_ui::item_count(browser_view(state.category, catalog));
}

bool browser_selected_catalog_index(const BrowserState &state, const sdreadonly::FirmwareCatalog &catalog,
                                    uint16_t *catalog_index) {
    if (!catalog_index || state.category == BROWSER_SCAN_ISSUES) return false;
    const uint8_t category = static_cast<uint8_t>(state.category);
    return category < 3 && sd_firmware_browser_ui::catalog_index(
                               browser_view(state.category, catalog),
                               state.files[category].selection, catalog_index);
}

BrowserEffect browser_transition(BrowserState *state, const sdreadonly::FirmwareCatalog &catalog, Input input,
                                 uint16_t *selected_catalog_index) {
    if (!state) return BROWSER_EFFECT_NONE;
    normalize_browser(state, catalog);
    if (input == INPUT_ESCAPE) return BROWSER_EFFECT_EXIT;
    if (input == INPUT_RESCAN) return BROWSER_EFFECT_RESCAN;
    if (input == INPUT_LEFT && state->category > BROWSER_FIRMWARE) {
        state->category = static_cast<BrowserCategory>(static_cast<uint8_t>(state->category) - 1);
        return BROWSER_EFFECT_CHANGE_CATEGORY;
    }
    if (input == INPUT_RIGHT && state->category + 1 < BROWSER_CATEGORY_COUNT) {
        state->category = static_cast<BrowserCategory>(static_cast<uint8_t>(state->category) + 1);
        return BROWSER_EFFECT_CHANGE_CATEGORY;
    }
    if (state->category == BROWSER_SCAN_ISSUES) {
        if (input == INPUT_DETAILS) return BROWSER_EFFECT_RESCAN;
        const uint8_t lines = catalog_issue_line_count(state->issue_report);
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
    if (input == INPUT_UP && state->files[category].selection == 0 && state->has_previous_page[category])
        return BROWSER_EFFECT_PREVIOUS_PAGE;
    if (input == INPUT_DOWN && count && state->files[category].selection + 1 == count &&
        state->has_next_page[category]) return BROWSER_EFFECT_NEXT_PAGE;
    contextual_ui::Input shared_input = contextual_ui::INPUT_NONE;
    if (input == INPUT_UP) shared_input = contextual_ui::INPUT_UP;
    else if (input == INPUT_DOWN) shared_input = contextual_ui::INPUT_DOWN;
    else if (input == INPUT_ENTER) shared_input = contextual_ui::INPUT_SELECT;
    else if (input == INPUT_DETAILS) shared_input = contextual_ui::INPUT_ACTION_CENTER;
    const auto effect = sd_firmware_browser_ui::transition(
        &state->files[category], browser_view(state->category, catalog), shared_input,
        selected_catalog_index);
    if (effect == sd_firmware_browser_ui::EFFECT_REDRAW) return BROWSER_EFFECT_REDRAW;
    if (effect == sd_firmware_browser_ui::EFFECT_DETAILS) return BROWSER_EFFECT_DETAILS;
    if (effect == sd_firmware_browser_ui::EFFECT_SELECT) return BROWSER_EFFECT_SELECT;
    return BROWSER_EFFECT_NONE;
}

void browser_restore_selection(BrowserState *state, const sdreadonly::FirmwareCatalog &catalog, const char *path) {
    if (!state) return;
    if (state->category == BROWSER_SCAN_ISSUES) return;
    const uint8_t category = static_cast<uint8_t>(state->category);
    if (!sd_firmware_browser_ui::restore_path(&state->files[category],
                                              browser_view(state->category, catalog), path))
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
    static const char *const NAMES[BROWSER_CATEGORY_COUNT] = {
        "Firmware", "Raw Images", "Other Files", "Scan Issues",
    };
    return static_cast<uint8_t>(category) < BROWSER_CATEGORY_COUNT ? NAMES[static_cast<uint8_t>(category)]
                                                                   : "Firmware files";
}

sdreadonly::FilterMask browser_category_filter(BrowserCategory category) {
    switch (category) {
        case BROWSER_FIRMWARE: return sdreadonly::FILTER_FWSC;
        case BROWSER_RAW_IMAGES: return sdreadonly::FILTER_BIN;
        case BROWSER_OTHER_FILES: return sdreadonly::FILTER_UFW | sdreadonly::FILTER_OTHER;
        default: return 0;
    }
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
    return sd_firmware_browser_ui::source_directory_name(root_index);
}

void format_file_size(uint32_t bytes, char *output, size_t output_size) {
    sd_firmware_browser_ui::format_file_size(bytes, output, output_size);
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

ResultClassification result_classification(const inspection::Result &result) {
    if (result.status == inspection::STATUS_CANCELLED || result.error == inspection::ERROR_CANCELLED)
        return RESULT_CANCELLED;
    if (result.outcome == inspection::OUTCOME_MALFORMED || result.outcome == inspection::OUTCOME_CORRUPTED ||
        result.structure == inspection::STRUCTURE_INVALID || result.integrity == inspection::INTEGRITY_FAILED)
        return RESULT_DAMAGED;
    if (result.error == inspection::ERROR_OPEN_FAILED || result.error == inspection::ERROR_READ_FAILED ||
        result.error == inspection::ERROR_SEEK_FAILED || result.error == inspection::ERROR_SHORT_READ ||
        result.error == inspection::ERROR_FILE_SIZE_CHANGED || result.error == inspection::ERROR_INTERNAL ||
        result.error == inspection::ERROR_INVALID_ARGUMENT)
        return RESULT_INCOMPLETE;
    if (result.outcome == inspection::OUTCOME_EXACT_REGISTERED_RELEASE) return RESULT_RECOGNISED;
    if (result.outcome == inspection::OUTCOME_UNSUPPORTED) return RESULT_UNSUPPORTED;
    if (result.detection == inspection::DETECTION_FWSC && result.structure == inspection::STRUCTURE_VALID &&
        result.integrity == inspection::INTEGRITY_VERIFIED)
        return RESULT_UNRECOGNISED;
    return RESULT_UNSUPPORTED;
}

const char *result_classification_name(ResultClassification classification) {
    static const char *const NAMES[] = {
        "RECOGNISED FIRMWARE", "UNRECOGNISED FIRMWARE", "DAMAGED FIRMWARE",
        "UNSUPPORTED FILE FORMAT", "INSPECTION INCOMPLETE", "INSPECTION CANCELLED",
    };
    return static_cast<uint8_t>(classification) < sizeof(NAMES) / sizeof(NAMES[0])
               ? NAMES[static_cast<uint8_t>(classification)] : "INSPECTION INCOMPLETE";
}

const char *section_name(Section section) {
    static const char *const NAMES[SECTION_COUNT] = {
        "Overview", "Integrity", "Contents", "Compatibility", "Technical",
    };
    return static_cast<uint8_t>(section) < SECTION_COUNT ? NAMES[static_cast<uint8_t>(section)] : "Overview";
}

namespace {

static void set_ui_row(inspection_presenter::Row *out, const char *label, const char *value,
                       inspection_presenter::Emphasis emphasis = inspection_presenter::EMPHASIS_NORMAL) {
    if (!out) return;
    *out = inspection_presenter::Row{};
    snprintf(out->label, sizeof(out->label), "%s", label ? label : "");
    const int written = snprintf(out->value, sizeof(out->value), "%s", value ? value : "");
    out->truncated = written < 0 || static_cast<size_t>(written) >= sizeof(out->value);
    out->emphasis = emphasis;
}

static bool legacy_row_named(const inspection_presenter::Model &model,
                             inspection_presenter::Section section, const char *label,
                             inspection_presenter::Row *out) {
    const uint8_t count = inspection_presenter::row_count(model, section);
    for (uint8_t i = 0; i < count; ++i) {
        inspection_presenter::Row row;
        if (inspection_presenter::row_at(model, section, i, &row) && strcmp(row.label, label) == 0) {
            if (out) *out = row;
            return true;
        }
    }
    return false;
}

static const char *overview_meaning(const inspection::Result &result) {
    switch (result_classification(result)) {
        case RESULT_RECOGNISED:
            return "This matches a registered firmware release. FM-1 compatibility is still unknown.";
        case RESULT_UNRECOGNISED:
            return "The firmware package is intact, but its release is not recognised.";
        case RESULT_DAMAGED:
            return "The file is damaged or structurally invalid. Do not use it.";
        case RESULT_UNSUPPORTED:
            return "This file format cannot be fully inspected.";
        case RESULT_CANCELLED:
            return "Inspection stopped before a result was established.";
        default:
            return "Inspection could not finish. This does not prove that the file is damaged.";
    }
}

static bool overview_row(const inspection_presenter::Model &model, uint8_t index,
                         inspection_presenter::Row *out) {
    const inspection::Result &result = *model.result;
    inspection_presenter::Row source;
    if (index == 0) {
        const ResultClassification classification = result_classification(result);
        const auto emphasis = classification == RESULT_RECOGNISED
                                  ? inspection_presenter::EMPHASIS_VERIFIED
                                  : classification == RESULT_DAMAGED
                                        ? inspection_presenter::EMPHASIS_ERROR
                                        : inspection_presenter::EMPHASIS_WARNING;
        set_ui_row(out, "Result", result_classification_name(classification), emphasis);
        return true;
    }
    if (index == 1 && legacy_row_named(model, inspection_presenter::SECTION_FILE, "Format", &source)) {
        *out = source;
        return true;
    }
    if (index == 2) {
        if (result.outcome == inspection::OUTCOME_EXACT_REGISTERED_RELEASE && result.release_id[0]) {
            set_ui_row(out, "Firmware", result.release_id, inspection_presenter::EMPHASIS_VERIFIED);
        } else {
            set_ui_row(out, "Firmware", "NOT RECOGNISED", inspection_presenter::EMPHASIS_WARNING);
        }
        return true;
    }
    if (index == 3 && legacy_row_named(model, inspection_presenter::SECTION_FILE, "Size", &source)) {
        *out = source;
        return true;
    }
    if (index == 4) {
        set_ui_row(out, "What this means", overview_meaning(result),
                   result_classification(result) == RESULT_DAMAGED
                       ? inspection_presenter::EMPHASIS_ERROR : inspection_presenter::EMPHASIS_NORMAL);
        return true;
    }
    return false;
}

static bool mapped_legacy_row(const inspection_presenter::Model &model,
                              inspection_presenter::Section section,
                              const char *const *labels, uint8_t label_count, uint8_t index,
                              inspection_presenter::Row *out) {
    uint8_t found = 0;
    for (uint8_t i = 0; i < label_count; ++i) {
        inspection_presenter::Row row;
        if (!legacy_row_named(model, section, labels[i], &row)) continue;
        if (found++ == index) {
            *out = row;
            return true;
        }
    }
    return false;
}

static uint8_t mapped_legacy_count(const inspection_presenter::Model &model,
                                   inspection_presenter::Section section,
                                   const char *const *labels, uint8_t label_count) {
    uint8_t count = 0;
    for (uint8_t i = 0; i < label_count; ++i)
        if (legacy_row_named(model, section, labels[i], nullptr)) ++count;
    return count;
}

static constexpr const char *INTEGRITY_LABELS[] = {
    "Structure", "Integrity", "Inspection", "Error", "Error offset", "Service detail", "Explanation",
};

static uint8_t technical_row_count(const inspection_presenter::Model &model) {
    uint8_t count = 0;
    for (uint8_t section = 0; section < inspection_presenter::SECTION_COUNT; ++section)
        count = static_cast<uint8_t>(count + inspection_presenter::row_count(
            model, static_cast<inspection_presenter::Section>(section)));
    return count;
}

static bool technical_row(const inspection_presenter::Model &model, uint8_t index,
                          inspection_presenter::Row *out) {
    for (uint8_t section = 0; section < inspection_presenter::SECTION_COUNT; ++section) {
        const auto typed = static_cast<inspection_presenter::Section>(section);
        const uint8_t count = inspection_presenter::row_count(model, typed);
        if (index < count) return inspection_presenter::row_at(model, typed, index, out);
        index = static_cast<uint8_t>(index - count);
    }
    return false;
}

static uint16_t metadata_field_lines(const ui_type::Font &font, const char *label, const char *value,
                                     int maximum_width) {
    char combined[sdreadonly::MAX_CATALOG_PATH + 32];
    snprintf(combined, sizeof(combined), "%s: %s", label, value ? value : "");
    return wrapped_text_line_count(font, combined, maximum_width);
}

}  // namespace

uint8_t section_row_count(const inspection_presenter::Model &model, Section section) {
    if (!model.result) return 0;
    switch (section) {
        case SECTION_OVERVIEW: return 5;
        case SECTION_INTEGRITY:
            return mapped_legacy_count(model, inspection_presenter::SECTION_FILE, INTEGRITY_LABELS,
                                       sizeof(INTEGRITY_LABELS) / sizeof(INTEGRITY_LABELS[0]));
        case SECTION_CONTENTS: {
            uint8_t count = 2;
            inspection_presenter::Row row;
            if (legacy_row_named(model, inspection_presenter::SECTION_IDENTITY, "Container identity", &row)) ++count;
            if (legacy_row_named(model, inspection_presenter::SECTION_IDENTITY, "Opaque components", &row)) ++count;
            return count;
        }
        case SECTION_COMPATIBILITY:
            return static_cast<uint8_t>(1 + inspection_presenter::row_count(model, inspection_presenter::SECTION_SAFETY));
        case SECTION_TECHNICAL: return technical_row_count(model);
        default: return 0;
    }
}

bool section_row_at(const inspection_presenter::Model &model, Section section, uint8_t index,
                    inspection_presenter::Row *out) {
    if (!out || !model.result || index >= section_row_count(model, section)) return false;
    *out = inspection_presenter::Row{};
    switch (section) {
        case SECTION_OVERVIEW: return overview_row(model, index, out);
        case SECTION_INTEGRITY:
            return mapped_legacy_row(model, inspection_presenter::SECTION_FILE, INTEGRITY_LABELS,
                                     sizeof(INTEGRITY_LABELS) / sizeof(INTEGRITY_LABELS[0]), index, out);
        case SECTION_CONTENTS: {
            if (index == 0) return inspection_presenter::row_at(model, inspection_presenter::SECTION_PARTS, 0, out);
            if (index == 1) {
                if (inspection_presenter::component_list_count(model))
                    set_ui_row(out, "Components", "OPEN VERIFIED COMPONENT LIST",
                               inspection_presenter::EMPHASIS_VERIFIED);
                else
                    return inspection_presenter::row_at(model, inspection_presenter::SECTION_PARTS, 1, out);
                return true;
            }
            inspection_presenter::Row row;
            uint8_t current = 2;
            if (legacy_row_named(model, inspection_presenter::SECTION_IDENTITY, "Container identity", &row)) {
                if (index == current) { *out = row; return true; }
                ++current;
            }
            if (legacy_row_named(model, inspection_presenter::SECTION_IDENTITY, "Opaque components", &row) &&
                index == current) { *out = row; return true; }
            return false;
        }
        case SECTION_COMPATIBILITY:
            if (index == 0) {
                set_ui_row(out, "FM-1 compatibility", "UNKNOWN - NOT EVALUATED",
                           inspection_presenter::EMPHASIS_WARNING);
                return true;
            }
            return inspection_presenter::row_at(model, inspection_presenter::SECTION_SAFETY,
                                                static_cast<uint8_t>(index - 1), out);
        case SECTION_TECHNICAL: return technical_row(model, index, out);
        default: return false;
    }
}

bool section_row_opens_components(const inspection_presenter::Model &model, Section section,
                                  uint8_t index) {
    return section == SECTION_CONTENTS && index == 1 && inspection_presenter::component_list_count(model) > 0;
}

uint16_t file_metadata_line_count(const ui_type::Font &font, const FileMetadata &metadata,
                                  int maximum_width) {
    char size[24];
    format_file_size(metadata.catalog_size, size, sizeof(size));
    return static_cast<uint16_t>(
        metadata_field_lines(font, "File", metadata.name, maximum_width) +
        metadata_field_lines(font, "Path", metadata.path, maximum_width) +
        metadata_field_lines(font, "Size", size, maximum_width) +
        metadata_field_lines(font, "Type", extension_hint_name(metadata.extension), maximum_width) +
        metadata_field_lines(font, "Status", file_metadata_status_name(metadata.status), maximum_width));
}

bool file_metadata_line_at(const ui_type::Font &font, const FileMetadata &metadata,
                           int maximum_width, uint16_t index, char *output, size_t output_size) {
    if (!output || !output_size) return false;
    char size[24];
    format_file_size(metadata.catalog_size, size, sizeof(size));
    const char *labels[] = {"File", "Path", "Size", "Type", "Status"};
    const char *values[] = {metadata.name, metadata.path, size, extension_hint_name(metadata.extension),
                            file_metadata_status_name(metadata.status)};
    for (uint8_t field = 0; field < 5; ++field) {
        char combined[sdreadonly::MAX_CATALOG_PATH + 32];
        snprintf(combined, sizeof(combined), "%s: %s", labels[field], values[field]);
        const uint16_t count = wrapped_text_line_count(font, combined, maximum_width);
        if (index < count)
            return wrapped_text_line_at(font, combined, maximum_width, index, output, output_size);
        index = static_cast<uint16_t>(index - count);
    }
    return false;
}

LiveState initial_live_state() { return LiveState{}; }

void live_inspection_finished(LiveState *state, const inspection::Result &result) {
    if (!state) return;
    state->detail_return_view = LIVE_RESULTS;
    state->section = SECTION_OVERVIEW;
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
                           uint16_t detail_line_count, uint16_t metadata_line_count) {
    if (!state || input == INPUT_NONE) return LIVE_EFFECT_NONE;
    const LiveView view_before_normalize = state->view;
    normalize_live(state, model);
    if (state->view != view_before_normalize) return LIVE_EFFECT_REDRAW;
    if (state->view == LIVE_METADATA) {
        if (input == INPUT_ENTER) {
            state->view = LIVE_RUNNING;
            return LIVE_EFFECT_START_INSPECTION;
        }
        const uint16_t maximum_scroll = metadata_line_count > DETAIL_VISIBLE_LINES
                                            ? metadata_line_count - DETAIL_VISIBLE_LINES : 0;
        if (state->metadata_scroll > maximum_scroll) {
            state->metadata_scroll = maximum_scroll;
            return LIVE_EFFECT_REDRAW;
        }
        if (input == INPUT_UP && state->metadata_scroll > 0) {
            --state->metadata_scroll;
            return LIVE_EFFECT_REDRAW;
        }
        if (input == INPUT_DOWN && state->metadata_scroll < maximum_scroll) {
            ++state->metadata_scroll;
            return LIVE_EFFECT_REDRAW;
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
        if (input == INPUT_ENTER || input == INPUT_DETAILS) {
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
            state->section = SECTION_CONTENTS;
            return LIVE_EFFECT_REDRAW;
        }
        if (input == INPUT_ESCAPE) {
            state->view = LIVE_RESULTS;
            state->section = SECTION_CONTENTS;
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
        if (input == INPUT_ENTER || input == INPUT_DETAILS) {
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
        state->section = static_cast<Section>(
            input == INPUT_LEFT ? (current + SECTION_COUNT - 1) % SECTION_COUNT
                                : (current + 1) % SECTION_COUNT);
        normalize_live(state, model);
        return LIVE_EFFECT_REDRAW;
    }
    const uint8_t section = static_cast<uint8_t>(state->section);
    const uint8_t count = section_row_count(*model, state->section);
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
    if ((input == INPUT_ENTER || input == INPUT_DETAILS) && count > 0) {
        if (section_row_opens_components(*model, state->section, state->selection[section])) {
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
    return section < SECTION_COUNT ? state.selection[section] : 0;
}

uint8_t live_first_visible_row(const LiveState &state) {
    const uint8_t section = static_cast<uint8_t>(state.section);
    return section < SECTION_COUNT ? state.first_visible[section] : 0;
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

}  // namespace inspector_ui

#ifdef ARDUINO

#include "firmware_catalog_owner.h"
#include "ui.h"
#include "inspector_fonts.h"
#include "sd_readonly.h"
#include "sdcard.h"
#include "ui_presentation.h"
#include "ui_typography.h"

namespace inspector_ui {

namespace {

// Native Cardputer ADV layout: 240 x 135 landscape pixels.
static constexpr int SCREEN_W = 240;
static constexpr int SCREEN_H = 135;
static constexpr int ROW_X = 5, ROW_W = 230, ROW_H = 20;
static constexpr int ROW_FIRST_Y = 27;
static constexpr int TEXT_X = 10, VALUE_X = 72;
static constexpr uint16_t COLOR_BG = ui_present::COLOR_DARK_TEAL;
static constexpr uint16_t COLOR_PANEL = ui_present::COLOR_TEAL_DIVIDER;
static constexpr uint16_t COLOR_SELECTED = ui_present::COLOR_INSTRUMENT_SELECTED;
static constexpr uint16_t COLOR_ACCENT = ui_present::COLOR_PALE_ORANGE;
static constexpr uint16_t COLOR_PRIMARY = ui_present::COLOR_PALE_ORANGE;
static constexpr uint16_t COLOR_MUTED = ui_present::COLOR_PALE_TEAL;
static constexpr uint16_t COLOR_WARNING = ui_present::COLOR_WARNING;
static constexpr uint16_t COLOR_ERROR = ui_present::COLOR_ERROR;
static constexpr uint16_t COLOR_SUCCESS = ui_present::COLOR_SUCCESS;
static constexpr ui_type::Rect SCREEN_CLIP = {0, 0, SCREEN_W, SCREEN_H};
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

static void begin_screen(const char *title, const char *indicator) {
    lcd.startWrite();
    lcd.fillScreen(COLOR_BG);
    ui_present::instrument_header(title, indicator);
}

static void end_screen(const contextual_ui::Actions &actions) {
    ui_present::instrument_action_bar(actions);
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
                selected ? ui_present::COLOR_DARK_TEAL : COLOR_MUTED, bg);
    fitted_text(inspector_fonts::Barlow15, VALUE_X, y, SCREEN_W - VALUE_X - 8, value,
                selected ? ui_present::COLOR_DARK_TEAL : value_color, bg);
    if (!selected) lcd.drawFastHLine(TEXT_X, y + ROW_H - 2, SCREEN_W - TEXT_X - 8, COLOR_PANEL);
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
    begin_screen("Browse SD", nullptr);
    const char *headline = status == BROWSE_LOAD_NO_CARD ? "NO SD CARD" : "SD MOUNT FAILED";
    text_center(inspector_fonts::Barlow18, SCREEN_W / 2, 35, headline, COLOR_ERROR, COLOR_BG, 1);
    fitted_text(inspector_fonts::Barlow15, 10, 63, 220,
                status == BROWSE_LOAD_NO_CARD ? "Insert an SD card and rescan"
                                              : "Check the card and try again",
                COLOR_PRIMARY);
    fitted_text(inspector_fonts::Barlow15, 10, 86, 220, "No files were selected or opened", COLOR_MUTED);
    end_screen({"BACK", "RESCAN", nullptr});
}

static void draw_browser(const BrowserState &state, const sdreadonly::FirmwareCatalog &catalog) {
    if (state.category != BROWSER_SCAN_ISSUES) {
        const uint8_t category = static_cast<uint8_t>(state.category);
        char title[40];
        snprintf(title, sizeof(title), "%u/4 %s", static_cast<unsigned>(category + 1),
                 browser_category_name(state.category));
        sd_firmware_browser_ui::draw_browser(
            title, browser_view(state.category, catalog), state.files[category],
            {"BACK", "DETAILS", "INSPECT"},
            state.category == BROWSER_FIRMWARE ? "No FWSC packages"
            : state.category == BROWSER_RAW_IMAGES ? "No BIN images" : "No other files");
        return;
    }
    char indicator[16];
    const uint8_t count = catalog_issue_line_count(state.issue_report);
    snprintf(indicator, sizeof indicator, "%u issues", static_cast<unsigned>(count));
    begin_screen("4/4 Scan Issues", indicator);
    for (uint8_t row = 0; row < DETAIL_VISIBLE_LINES; ++row) {
        const uint8_t line = state.issue_scroll + row;
        if (line >= count) break;
        fitted_text(inspector_fonts::Barlow15, 9, ROW_FIRST_Y + row * ROW_H, 222,
                    issue_line(state.issue_report, line),
                    line == 0 && state.issue_report.capacity_exhausted ? COLOR_WARNING : COLOR_PRIMARY);
    }
    end_screen({"BACK", "RESCAN", nullptr});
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

static void draw_file_metadata(const LiveState &state, const FileMetadata &metadata) {
    const uint16_t count = file_metadata_line_count(inspector_fonts::Barlow15, metadata, 220);
    char indicator[16];
    snprintf(indicator, sizeof(indicator), "%u/%u", static_cast<unsigned>(state.metadata_scroll + 1),
             static_cast<unsigned>(count > DETAIL_VISIBLE_LINES ? count - DETAIL_VISIBLE_LINES + 1 : 1));
    begin_screen("File Information", indicator);
    for (uint8_t row = 0; row < DETAIL_VISIBLE_LINES; ++row) {
        const uint16_t line_index = state.metadata_scroll + row;
        if (line_index >= count) break;
        char line[hub_ui::WRAP_LINE_CHARS];
        if (!file_metadata_line_at(inspector_fonts::Barlow15, metadata, 220, line_index,
                                   line, sizeof(line))) break;
        fitted_text(inspector_fonts::Barlow15, 10, ROW_FIRST_Y + row * ROW_H, 220, line,
                    strstr(line, "Status:") == line && metadata.status != FILE_METADATA_READY
                        ? COLOR_ERROR : COLOR_PRIMARY);
    }
    if (state.metadata_scroll > 0) lcd.fillTriangle(238, 27, 236, 32, 239, 32, COLOR_ACCENT);
    if (state.metadata_scroll + DETAIL_VISIBLE_LINES < count)
        lcd.fillTriangle(238, 105, 236, 100, 239, 100, COLOR_ACCENT);
    end_screen({"BACK", nullptr, metadata.status == FILE_METADATA_READY ? "INSPECT" : nullptr});
}

static void draw_inspection_running() {
    begin_screen("Inspecting File", nullptr);
    fitted_text(inspector_fonts::BarlowMedium18, 10, 31, 220, selected_metadata.name, COLOR_PRIMARY);
    fitted_text(inspector_fonts::Barlow15, 10, 56, 220, inspection::stage_name(inspection_stage), COLOR_WARNING);
    static const char *const PULSE[] = {"READING .", "READING ..", "READING ..."};
    const uint8_t pulse = static_cast<uint8_t>((millis() / 250u) % 3u);
    text(inspector_fonts::Barlow15, 10, 75, PULSE[pulse], COLOR_MUTED, COLOR_BG, 1);
    fitted_text(inspector_fonts::Barlow15, 10, 91, 220, "Read-only; no firmware writes", COLOR_MUTED);
    end_screen({"CANCEL", nullptr, nullptr});
}

static void draw_live_results(const LiveState &state) {
    const uint8_t count = section_row_count(presenter_model, state.section);
    const uint8_t selected = live_selected_row(state);
    const uint8_t first = live_first_visible_row(state);
    char indicator[12];
    snprintf(indicator, sizeof indicator, "%u/%u %u/5", static_cast<unsigned>(count ? selected + 1 : 0),
             static_cast<unsigned>(count), static_cast<unsigned>(state.section) + 1);
    begin_screen(section_name(state.section), indicator);
    for (uint8_t visible = 0; visible < BROWSER_VISIBLE_ROWS; ++visible) {
        const uint8_t index = first + visible;
        if (index >= count) break;
        inspection_presenter::Row row;
        if (!section_row_at(presenter_model, state.section, index, &row)) break;
        draw_row(visible, index == selected, row.label, row.value, presenter_color(row.emphasis));
    }
    if (first > 0) lcd.fillTriangle(232, 27, 228, 32, 236, 32, COLOR_ACCENT);
    if (first + BROWSER_VISIBLE_ROWS < count) lcd.fillTriangle(238, 105, 236, 100, 239, 100, COLOR_ACCENT);
    end_screen({"BACK", "DETAILS", section_row_opens_components(presenter_model, state.section, selected)
                                          ? "OPEN" : nullptr});
}

static bool selected_expanded_row(const LiveState &state, inspection_presenter::Row *out) {
    if (state.view == LIVE_COMPONENT_FIELD_DETAIL) {
        return live_selected_component_detail_row(state, &presenter_model, out) ==
               inspection_presenter::COMPONENT_ACCESS_OK;
    }
    return section_row_at(presenter_model, state.section, live_selected_row(state), out);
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
    begin_screen(state.view == LIVE_COMPONENT_FIELD_DETAIL ? "Component Field" : "Row Detail", indicator);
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
        end_screen({"BACK", nullptr, nullptr});
    } else {
        end_screen({"BACK", nullptr, nullptr});
    }
}

static void draw_component_unavailable() {
    begin_screen("FWSC Components", nullptr);
    fitted_text(inspector_fonts::Barlow18, 10, 34, 220, "COMPONENTS UNAVAILABLE", COLOR_WARNING);
    fitted_text(inspector_fonts::Barlow15, 10, 65, 220, "Verified component records are not available", COLOR_PRIMARY);
    fitted_text(inspector_fonts::Barlow15, 10, 87, 220, "Return to Contents", COLOR_MUTED);
    end_screen({"BACK", nullptr, nullptr});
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
    begin_screen("FWSC Components", indicator);
    for (uint8_t visible = 0; visible < BROWSER_VISIBLE_ROWS; ++visible) {
        const uint8_t index = state.component_first_visible + visible;
        if (index >= count) break;
        inspection_presenter::Row row;
        const inspection_presenter::ComponentAccessStatus status =
            inspection_presenter::component_list_row_at(presenter_model, index, &row);
        if (!component_access_ok(status)) {
            draw_row(visible, false, "Components", "UNAVAILABLE", COLOR_WARNING);
            end_screen({"BACK", nullptr, nullptr});
            return;
        }
        draw_row(visible, index == state.component_selection, row.label, row.value,
                 presenter_color(row.emphasis));
    }
    if (state.component_first_visible > 0) {
        lcd.fillTriangle(232, 27, 228, 32, 236, 32, COLOR_ACCENT);
    }
    if (state.component_first_visible + BROWSER_VISIBLE_ROWS < count) {
        lcd.fillTriangle(238, 105, 236, 100, 239, 100, COLOR_ACCENT);
    }
    end_screen({"BACK", nullptr, "OPEN"});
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
    begin_screen("Component Detail", indicator);
    for (uint8_t visible = 0; visible < DETAIL_VISIBLE_LINES; ++visible) {
        const uint8_t index = state.component_detail_scroll + visible;
        if (index >= count) break;
        inspection_presenter::Row row;
        const inspection_presenter::ComponentAccessStatus status =
            inspection_presenter::component_detail_row_at(
                presenter_model, state.component_selection, index, &row);
        if (!component_access_ok(status)) {
            draw_row(visible, false, "Component", "UNAVAILABLE", COLOR_WARNING);
            end_screen({"BACK", nullptr, nullptr});
            return;
        }
        draw_row(visible, index == state.component_detail_selection, row.label, row.value,
                 presenter_color(row.emphasis));
    }
    if (state.component_detail_scroll > 0) {
        lcd.fillTriangle(232, 27, 228, 32, 236, 32, COLOR_ACCENT);
    }
    if (state.component_detail_scroll + DETAIL_VISIBLE_LINES < count) {
        lcd.fillTriangle(238, 105, 236, 100, 239, 100, COLOR_ACCENT);
    }
    end_screen({"BACK", "DETAILS", nullptr});
}

static void draw_live_terminal(const LiveState &state) {
    const bool cancelled = state.view == LIVE_CANCELLED;
    begin_screen(cancelled ? "Inspection Cancelled" : "Inspection Failed", nullptr);
    inspection_presenter::Row error;
    inspection_presenter::Row explanation;
    presenter_row_named(inspection_presenter::SECTION_FILE, "Error", &error);
    presenter_row_named(inspection_presenter::SECTION_FILE, "Explanation", &explanation);
    fitted_text(inspector_fonts::Barlow18, 10, 30, 220,
                result_classification_name(result_classification(inspection_result)),
                cancelled ? COLOR_WARNING : COLOR_ERROR);
    draw_row(1, false, error.label, error.value, presenter_color(error.emphasis));
    draw_row(2, false, "Meaning", explanation.value, presenter_color(explanation.emphasis));
    fitted_text(inspector_fonts::Barlow15, 10, 91, 220, "No firmware writes were performed", COLOR_MUTED);
    end_screen({"BACK", "DETAILS", nullptr});
}

static void draw_live(const LiveState &state) {
    if (state.view == LIVE_METADATA) draw_file_metadata(state, selected_metadata);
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
    if (inspection_cancel_key(key)) inspection_cancelled = true;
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

static uint16_t saturated_add(uint16_t left, uint16_t right) {
    return right > UINT16_MAX - left ? UINT16_MAX : static_cast<uint16_t>(left + right);
}

static void add_report(sdreadonly::CatalogReport *total, const sdreadonly::CatalogReport &part) {
    if (!total) return;
#define ADD_REPORT_FIELD(field) total->field = saturated_add(total->field, part.field)
    ADD_REPORT_FIELD(accepted);
    ADD_REPORT_FIELD(duplicate_paths);
    ADD_REPORT_FIELD(hidden_files);
    ADD_REPORT_FIELD(directories);
    ADD_REPORT_FIELD(inaccessible_entries);
    ADD_REPORT_FIELD(missing_roots);
    ADD_REPORT_FIELD(inaccessible_roots);
    ADD_REPORT_FIELD(over_size_limit);
    ADD_REPORT_FIELD(over_uint32);
    ADD_REPORT_FIELD(overlong_paths);
#undef ADD_REPORT_FIELD
    total->capacity_exhausted = total->capacity_exhausted || part.capacity_exhausted;
}

static BrowseLoadStatus rescan_browser(sdreadonly::FirmwareCatalog &catalog, bool reset_page = false) {
    const SdReadOnlyMountStatus mount = sd_mount_read_only_status();
    if (mount != SD_READ_ONLY_MOUNTED) {
        catalog.clear();
        browser_restore_selection(&browser_state, catalog, nullptr);
        selected_path[0] = 0;
        return mount == SD_READ_ONLY_NO_CARD ? BROWSE_LOAD_NO_CARD : BROWSE_LOAD_MOUNT_FAILED;
    }
    if (browser_state.category == BROWSER_SCAN_ISSUES) {
        browser_state.issue_report = sdreadonly::CatalogReport{};
        for (uint8_t category = 0; category < 3; ++category) {
            sdreadonly::CatalogOptions issue_options;
            issue_options.filters = browser_category_filter(static_cast<BrowserCategory>(category));
            issue_options.maximum_size = sdreadonly::DEFAULT_MAX_INSPECTION_SIZE;
            sdreadonly::scan_firmware_catalog(&catalog, issue_options);
            browser_state.reports[category] = catalog.report();
            add_report(&browser_state.issue_report, catalog.report());
        }
        catalog.clear();
        return BROWSE_LOAD_READY;
    }
    const uint8_t category = static_cast<uint8_t>(browser_state.category);
    if (reset_page) {
        browser_state.page_cursor[category][0] = 0;
        browser_state.page_before[category] = false;
    }
    sdreadonly::CatalogOptions options;
    options.filters = browser_category_filter(browser_state.category);
    options.maximum_size = sdreadonly::DEFAULT_MAX_INSPECTION_SIZE;
    if (browser_state.page_cursor[category][0]) {
        if (browser_state.page_before[category]) {
            options.before_path = browser_state.page_cursor[category];
            options.retain_largest = true;
        } else {
            options.after_path = browser_state.page_cursor[category];
        }
    }
    sdreadonly::scan_firmware_catalog(&catalog, options);
    browser_state.reports[category] = catalog.report();
    if (browser_state.page_before[category]) {
        browser_state.has_previous_page[category] = catalog.report().capacity_exhausted;
        browser_state.has_next_page[category] = browser_state.page_cursor[category][0] != 0;
    } else {
        browser_state.has_previous_page[category] = browser_state.page_cursor[category][0] != 0;
        browser_state.has_next_page[category] = catalog.report().capacity_exhausted;
    }
    browser_restore_selection(&browser_state, catalog, browser_state.selected_path[category]);
    uint16_t selected = 0;
    if (browser_selected_catalog_index(browser_state, catalog, &selected)) {
        snprintf(browser_state.selected_path[category], sizeof(browser_state.selected_path[category]), "%s",
                 catalog.entry(selected).path);
        snprintf(selected_path, sizeof(selected_path), "%s", catalog.entry(selected).path);
    } else {
        browser_state.selected_path[category][0] = 0;
        selected_path[0] = 0;
    }
    return BROWSE_LOAD_READY;
}

static BrowseLoadStatus change_page(sdreadonly::FirmwareCatalog &catalog, bool previous) {
    if (browser_state.category == BROWSER_SCAN_ISSUES || catalog.count() == 0) return BROWSE_LOAD_READY;
    const uint8_t category = static_cast<uint8_t>(browser_state.category);
    snprintf(browser_state.page_cursor[category], sizeof(browser_state.page_cursor[category]), "%s",
             catalog.entry(previous ? 0 : catalog.count() - 1).path);
    browser_state.page_before[category] = previous;
    browser_state.selected_path[category][0] = 0;
    const BrowseLoadStatus status = rescan_browser(catalog);
    if (status == BROWSE_LOAD_READY && catalog.count()) {
        browser_state.files[category] = sd_firmware_browser_ui::initial_state(
            browser_view(browser_state.category, catalog), previous ? catalog.count() - 1 : 0);
    }
    return status;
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
        Input input = map_key(ui::read_navigation_key());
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
        const uint16_t metadata_lines = state.view == LIVE_METADATA
                                            ? file_metadata_line_count(inspector_fonts::Barlow15,
                                                                       selected_metadata, 220)
                                            : 0;
        const LiveEffect effect = live_transition(&state, presenter_model.result ? &presenter_model : nullptr,
                                                  input, detail_lines, metadata_lines);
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
    sdreadonly::FirmwareCatalogOwner catalog_owner;
    if (!catalog_owner) {
        begin_screen("Firmware Inspector", nullptr);
        text_center(inspector_fonts::Barlow18, SCREEN_W / 2, 35, "NOT ENOUGH MEMORY", COLOR_ERROR,
                    COLOR_BG, 1);
        fitted_text(inspector_fonts::Barlow15, 10, 63, 220,
                    "Could not open the SD file browser", COLOR_PRIMARY);
        fitted_text(inspector_fonts::Barlow15, 10, 86, 220,
                    "No file was opened or changed", COLOR_MUTED);
        end_screen({"BACK", nullptr, nullptr});
        ui::wait_released();
        while (!ui::read_key()) delay(20);
        return;
    }
    sdreadonly::FirmwareCatalog &catalog = catalog_owner.get();
    BrowseLoadStatus load_status = rescan_browser(catalog);
    if (load_status == BROWSE_LOAD_READY) draw_browser(browser_state, catalog);
    else draw_browser_status(load_status);
    ui::wait_released();
    for (;;) {
        const Input input = map_key(ui::read_navigation_key());
        if (input == INPUT_NONE) {
            delay(15);
            continue;
        }
        if (load_status != BROWSE_LOAD_READY) {
            if (input == INPUT_ESCAPE) {
                ui::wait_released();
                return;
            }
            if (input == INPUT_RESCAN || input == INPUT_DETAILS) {
                load_status = rescan_browser(catalog);
                if (load_status == BROWSE_LOAD_READY) draw_browser(browser_state, catalog);
                else draw_browser_status(load_status);
            }
            continue;
        }

        uint16_t selected = 0;
        const BrowserCategory category_before = browser_state.category;
        const BrowserEffect effect = browser_transition(&browser_state, catalog, input, &selected);
        if (effect == BROWSER_EFFECT_CHANGE_CATEGORY && category_before != BROWSER_SCAN_ISSUES) {
            uint16_t previous_selected = 0;
            BrowserState previous_state = browser_state;
            previous_state.category = category_before;
            if (browser_selected_catalog_index(previous_state, catalog, &previous_selected)) {
                const uint8_t category = static_cast<uint8_t>(category_before);
                snprintf(browser_state.selected_path[category], sizeof(browser_state.selected_path[category]), "%s",
                         catalog.entry(previous_selected).path);
            }
        }
        if (effect == BROWSER_EFFECT_EXIT) {
            ui::wait_released();
            return;
        }
        if (effect == BROWSER_EFFECT_RESCAN) {
            load_status = rescan_browser(catalog);
            if (load_status == BROWSE_LOAD_READY) draw_browser(browser_state, catalog);
            else draw_browser_status(load_status);
            continue;
        }
        if (effect == BROWSER_EFFECT_CHANGE_CATEGORY) {
            load_status = rescan_browser(catalog);
            if (load_status == BROWSE_LOAD_READY) draw_browser(browser_state, catalog);
            else draw_browser_status(load_status);
            continue;
        }
        if (effect == BROWSER_EFFECT_PREVIOUS_PAGE || effect == BROWSER_EFFECT_NEXT_PAGE) {
            load_status = change_page(catalog, effect == BROWSER_EFFECT_PREVIOUS_PAGE);
            if (load_status == BROWSE_LOAD_READY) draw_browser(browser_state, catalog);
            else draw_browser_status(load_status);
            continue;
        }
        if (effect == BROWSER_EFFECT_DETAILS) {
            const sdreadonly::CatalogEntry selected_entry = catalog.entry(selected);
            snprintf(selected_path, sizeof selected_path, "%s", selected_entry.path);
            snprintf(browser_state.selected_path[static_cast<uint8_t>(browser_state.category)],
                     sizeof(browser_state.selected_path[0]), "%s", selected_entry.path);
            ui::wait_released();
            sd_firmware_browser_ui::show_file_details(selected_entry);
            draw_browser(browser_state, catalog);
            ui::wait_released();
            continue;
        }
        if (effect == BROWSER_EFFECT_SELECT) {
            const sdreadonly::CatalogEntry selected_entry = catalog.entry(selected);
            snprintf(selected_path, sizeof selected_path, "%s", selected_entry.path);
            snprintf(browser_state.selected_path[static_cast<uint8_t>(browser_state.category)],
                     sizeof(browser_state.selected_path[0]), "%s", selected_entry.path);
            ui::wait_released();
            run_metadata(selected_entry);
            draw_browser(browser_state, catalog);
            ui::wait_released();
            continue;
        }
        if (effect == BROWSER_EFFECT_REDRAW) draw_browser(browser_state, catalog);
    }
}

}  // namespace

void run() {
    run_browser();
}

}  // namespace inspector_ui

#endif