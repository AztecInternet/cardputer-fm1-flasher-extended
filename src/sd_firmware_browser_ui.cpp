#include "sd_firmware_browser_ui.h"
#include "firmware_category_ui.h"
#include "sd_session_index.h"

#include <stdio.h>
#include <string.h>

namespace sd_firmware_browser_ui {

namespace {

void normalize(State *state, uint16_t item_count, uint8_t visible_rows) {
    if (!state) return;
    if (!visible_rows) visible_rows = 1;
    if (!item_count) {
        *state = State{};
        return;
    }
    if (state->selection >= item_count) state->selection = item_count - 1;
    const uint16_t maximum_first = item_count > visible_rows ? item_count - visible_rows : 0;
    if (state->first_visible > maximum_first) state->first_visible = maximum_first;
    if (state->selection < state->first_visible) state->first_visible = state->selection;
    if (state->selection >= state->first_visible + visible_rows)
        state->first_visible = state->selection - visible_rows + 1;
}

}  // namespace

State initial_state(uint16_t item_count, uint16_t selection, uint8_t visible_rows) {
    State state;
    state.selection = selection;
    normalize(&state, item_count, visible_rows);
    return state;
}

Effect transition(State *state, uint16_t item_count, contextual_ui::Input input,
                  uint16_t *selected_index, uint8_t visible_rows) {
    if (!state) return EFFECT_NONE;
    normalize(state, item_count, visible_rows);
    const State previous = *state;
    if ((input == contextual_ui::INPUT_UP || input == contextual_ui::INPUT_LEFT) && state->selection > 0)
        --state->selection;
    else if ((input == contextual_ui::INPUT_DOWN || input == contextual_ui::INPUT_RIGHT) &&
             state->selection + 1 < item_count)
        ++state->selection;
    else if (input == contextual_ui::INPUT_BACK || input == contextual_ui::INPUT_ACTION_LEFT)
        return EFFECT_BACK;
    else if (item_count && input == contextual_ui::INPUT_ACTION_CENTER) {
        if (selected_index) *selected_index = state->selection;
        return EFFECT_DETAILS;
    }
    else if (item_count && (input == contextual_ui::INPUT_SELECT || input == contextual_ui::INPUT_ACTION_RIGHT)) {
        if (selected_index) *selected_index = state->selection;
        return EFFECT_SELECT;
    }
    normalize(state, item_count, visible_rows);
    return state->selection != previous.selection || state->first_visible != previous.first_visible
               ? EFFECT_REDRAW : EFFECT_NONE;
}

bool selection_visible(const State &state, uint16_t item_count, uint8_t visible_rows) {
    return item_count && state.selection < item_count && state.selection >= state.first_visible &&
           state.selection < state.first_visible + (visible_rows ? visible_rows : 1);
}

uint16_t item_count(const CatalogView &view) {
    if (!view.catalog) return 0;
    uint16_t count = 0;
    for (uint16_t i = 0; i < view.catalog->count(); ++i) {
        if (view.filters & static_cast<sdreadonly::FilterMask>(view.catalog->entry(i).extension)) ++count;
    }
    return count;
}

bool catalog_index(const CatalogView &view, uint16_t item_index, uint16_t *catalog_index_out) {
    if (!view.catalog || !catalog_index_out) return false;
    uint16_t found = 0;
    for (uint16_t i = 0; i < view.catalog->count(); ++i) {
        if ((view.filters & static_cast<sdreadonly::FilterMask>(view.catalog->entry(i).extension)) == 0) continue;
        if (found++ == item_index) {
            *catalog_index_out = i;
            return true;
        }
    }
    return false;
}

const sdreadonly::CatalogEntry *entry(const CatalogView &view, uint16_t item_index) {
    uint16_t index = 0;
    return catalog_index(view, item_index, &index) ? &view.catalog->entry(index) : nullptr;
}

void format_position(const CatalogView &view, const State &state, char *output, size_t size) {
    if (!output || !size) return;
    uint16_t ordinal = 0, total = 0;
    if (view.session_index && view.session_index->position(entry(view, state.selection),
                                                           view.favourites_only, &ordinal, &total)) {
        snprintf(output, size, "%u/%u", static_cast<unsigned>(ordinal), static_cast<unsigned>(total));
        return;
    }
    const uint16_t count = item_count(view);
    const bool more = view.page && (view.page->has_previous() || view.page->has_next());
    snprintf(output, size, "%u/%u%s", static_cast<unsigned>(count ? state.selection + 1 : 0),
             static_cast<unsigned>(count), more ? "+" : "");
}

State initial_state(const CatalogView &view, uint16_t selection, uint8_t visible_rows) {
    return initial_state(item_count(view), selection, visible_rows);
}

Effect transition(State *state, const CatalogView &view, contextual_ui::Input input,
                  uint16_t *selected_catalog_index, uint8_t visible_rows) {
    if (!state) return EFFECT_NONE;
    const uint16_t count = item_count(view);
    normalize(state, count, visible_rows);
    if (view.page && count) {
        if (state->selection == 0 && view.page->has_previous() &&
            (input == contextual_ui::INPUT_UP || input == contextual_ui::INPUT_LEFT))
            return EFFECT_PREVIOUS_PAGE;
        if (state->selection + 1 == count && view.page->has_next() &&
            (input == contextual_ui::INPUT_DOWN || input == contextual_ui::INPUT_RIGHT))
            return EFFECT_NEXT_PAGE;
    }
    uint16_t selected_item = 0;
    const Effect effect = transition(state, count, input, &selected_item, visible_rows);
    if ((effect == EFFECT_SELECT || effect == EFFECT_DETAILS) && selected_catalog_index &&
        !catalog_index(view, selected_item, selected_catalog_index)) return EFFECT_NONE;
    return effect;
}

bool selection_visible(const State &state, const CatalogView &view, uint8_t visible_rows) {
    return selection_visible(state, item_count(view), visible_rows);
}

bool restore_path(State *state, const CatalogView &view, const char *path, uint8_t visible_rows) {
    if (!state) return false;
    bool restored = false;
    if (path && path[0] && view.catalog) {
        uint16_t item = 0;
        for (uint16_t i = 0; i < view.catalog->count(); ++i) {
            const sdreadonly::CatalogEntry &candidate = view.catalog->entry(i);
            if ((view.filters & static_cast<sdreadonly::FilterMask>(candidate.extension)) == 0) continue;
            if (strcmp(candidate.path, path) == 0) {
                state->selection = item;
                restored = true;
                break;
            }
            ++item;
        }
    }
    normalize(state, item_count(view), visible_rows);
    return restored;
}

uint8_t option_count(bool has_selected) { return has_selected ? 3 : 1; }

OptionAction option_action(uint8_t index, bool has_selected) {
    if (!has_selected) return index == 0 ? OPTION_FILTER : OPTION_CANCEL;
    if (index == 0) return OPTION_DETAILS;
    if (index == 1) return OPTION_FAVOURITE;
    if (index == 2) return OPTION_FILTER;
    return OPTION_CANCEL;
}

const char *option_label(OptionAction action, bool starred, bool favourites_only) {
    switch (action) {
        case OPTION_DETAILS: return "File Details";
        case OPTION_FAVOURITE: return starred ? "Unfavourite" : "Favourite";
        case OPTION_FILTER: return favourites_only ? "Show All" : "Favourites Only";
        default: return "";
    }
}

bool is_favourite(const CatalogView &view, const sdreadonly::CatalogEntry &entry) {
    if (!view.catalog || !view.favourite_rows) return false;
    for (uint16_t i = 0; i < view.catalog->count(); ++i)
        if (&view.catalog->entry(i) == &entry) return view.favourite_rows[i];
    return false;
}

ui_present::ListIcon row_icon(const CatalogView &view, const sdreadonly::CatalogEntry &entry) {
    if (is_favourite(view, entry)) return ui_present::ICON_FAVOURITE;
    if (view.catalog && view.category_rows) {
        for (uint16_t i = 0; i < view.catalog->count(); ++i)
            if (&view.catalog->entry(i) == &entry) return view.category_rows[i];
    }
    return ui_present::ICON_FIRMWARE;
}

uint16_t maximum_detail_scroll(uint16_t line_count) {
    return line_count > DETAIL_VISIBLE_LINES ? line_count - DETAIL_VISIBLE_LINES : 0;
}

DetailEffect detail_transition(DetailState *state, uint16_t line_count, contextual_ui::Input input,
                               bool allow_delete) {
    if (!state) return DETAIL_EFFECT_NONE;
    const uint16_t maximum = maximum_detail_scroll(line_count);
    if (state->scroll > maximum) state->scroll = maximum;
    if ((input == contextual_ui::INPUT_UP || input == contextual_ui::INPUT_LEFT) && state->scroll > 0) {
        --state->scroll;
        return DETAIL_EFFECT_REDRAW;
    }
    if ((input == contextual_ui::INPUT_DOWN || input == contextual_ui::INPUT_RIGHT) && state->scroll < maximum) {
        ++state->scroll;
        return DETAIL_EFFECT_REDRAW;
    }
    if (input == contextual_ui::INPUT_BACK || input == contextual_ui::INPUT_ACTION_LEFT)
        return DETAIL_EFFECT_BACK;
    if (allow_delete && input == contextual_ui::INPUT_ACTION_RIGHT) return DETAIL_EFFECT_DELETE;
    return DETAIL_EFFECT_NONE;
}

const char *file_type_hint(sdreadonly::ExtensionHint extension) {
    if (extension == sdreadonly::EXTENSION_FWSC) return "FWSC (extension hint)";
    if (extension == sdreadonly::EXTENSION_UFW) return "UFW (extension hint)";
    if (extension == sdreadonly::EXTENSION_BIN) return "BIN (extension hint)";
    return "Unknown extension";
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

}  // namespace sd_firmware_browser_ui

#ifdef ARDUINO

#include <Arduino.h>

#include "inspector_fonts.h"
#include "firmware_delete.h"
#include "sdcard.h"
#include "ui.h"
#include "ui_presentation.h"
#include "ui_typography.h"

namespace sd_firmware_browser_ui {

OptionAction show_options(bool has_selected, bool starred, bool favourites_only) {
    const uint8_t count = option_count(has_selected);
    State state = initial_state(count);
    ui::wait_released();
    for (;;) {
        lcd.startWrite();
        lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
        ui_present::instrument_header("SD Options");
        for (uint8_t row = 0; row < count; ++row)
            ui_present::list_row(LIST_X, LIST_Y + row * (ROW_HEIGHT + ROW_GAP),
                                 ROW_WIDTH, ROW_HEIGHT,
                                 option_label(option_action(row, has_selected), starred, favourites_only),
                                 row == state.selection);
        ui_present::instrument_action_bar({"BACK", nullptr, "SELECT"});
        lcd.endWrite();
        for (;;) {
            const int key = ui::read_navigation_key();
            if (!key) { delay(15); continue; }
            uint16_t selection = 0;
            const Effect effect = transition(&state, count, contextual_ui::map_key(key), &selection);
            if (effect == EFFECT_REDRAW) break;
            if (effect == EFFECT_BACK) return OPTION_CANCEL;
            if (effect == EFFECT_SELECT) return option_action(selection, has_selected);
        }
    }
}

void draw_browser(const char *title, const CatalogView &view, const State &state,
                  const contextual_ui::Actions &actions, const char *empty_message) {
    const uint16_t count = item_count(view);
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    char position[16];
    const bool previous = view.page && view.page->has_previous();
    const bool next = view.page && view.page->has_next();
    format_position(view, state, position, sizeof position);
    ui_present::instrument_header(title, position);
    if (!count) {
        ui_present::text_center(inspector_fonts::BarlowMedium18, 120, 48,
                                empty_message ? empty_message : "No matching files",
                                ui_present::COLOR_PALE_ORANGE, ui_present::COLOR_DARK_TEAL);
        ui_present::instrument_body_line(78, view.favourites_only ? "5: Options / Show All" :
                                         "Extensions are browsing hints only",
                                         ui_present::COLOR_PALE_TEAL);
    } else {
        for (uint8_t row = 0; row < VISIBLE_ROWS; ++row) {
            const uint16_t item = state.first_visible + row;
            const sdreadonly::CatalogEntry *candidate = entry(view, item);
            if (!candidate) break;
            const int y = LIST_Y + row * (ROW_HEIGHT + ROW_GAP);
            ui_present::list_row(LIST_X, y, ROW_WIDTH, ROW_HEIGHT, candidate->name,
                                 item == state.selection, row_icon(view, *candidate));
        }
        if (state.first_visible > 0 || previous)
            lcd.fillTriangle(238, 27, 236, 32, 239, 32, ui_present::COLOR_PALE_ORANGE);
        if (state.first_visible + VISIBLE_ROWS < count || next)
            lcd.fillTriangle(238, 105, 236, 100, 239, 100, ui_present::COLOR_PALE_ORANGE);
    }
    ui_present::instrument_action_bar(actions);
    lcd.endWrite();
}

bool show_file_details(const sdreadonly::CatalogEntry &selected, const char *title, bool allow_delete) {
    const uint32_t delete_generation = sd_mount_generation();
    const bool can_delete = allow_delete && selected.extension == sdreadonly::EXTENSION_FWSC &&
                            firmware_delete::available(selected.path, selected.size);
    static constexpr int TEXT_WIDTH = 224;
    static constexpr int TEXT_Y = 29;
    const uint16_t filename_lines = ui_type::wrapped_line_count(
        inspector_fonts::BarlowMedium18, selected.name, TEXT_WIDTH);
    const uint16_t line_count = filename_lines + 3;
    DetailState state;
    char size[24];
    format_file_size(selected.size, size, sizeof size);

    ui::wait_released();
    for (;;) {
        lcd.startWrite();
        lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
        char position[16];
        snprintf(position, sizeof position, "%u/%u", static_cast<unsigned>(state.scroll) + 1,
                 static_cast<unsigned>(maximum_detail_scroll(line_count)) + 1);
        ui_present::instrument_header(title ? title : "File Details", position);
        for (uint8_t row = 0; row < DETAIL_VISIBLE_LINES; ++row) {
            const uint16_t line = state.scroll + row;
            if (line >= line_count) break;
            char value[sdreadonly::MAX_CATALOG_NAME + 24];
            if (line < filename_lines) {
                ui_type::wrapped_line_at(inspector_fonts::BarlowMedium18, selected.name,
                                         TEXT_WIDTH, line, value, sizeof value);
            } else if (line == filename_lines) {
                snprintf(value, sizeof value, "Size: %s", size);
            } else if (line == filename_lines + 1) {
                snprintf(value, sizeof value, "Type: %s", file_type_hint(selected.extension));
            } else {
                snprintf(value, sizeof value, "Folder: %s", source_directory_name(selected.root_index));
            }
            ui_present::instrument_body_line(
                TEXT_Y + row * inspector_fonts::BarlowMedium18.line_height, value);
        }
        if (state.scroll > 0)
            lcd.fillTriangle(238, 27, 236, 32, 239, 32, ui_present::COLOR_PALE_ORANGE);
        if (state.scroll < maximum_detail_scroll(line_count))
            lcd.fillTriangle(238, 105, 236, 100, 239, 100, ui_present::COLOR_PALE_ORANGE);
        ui_present::instrument_action_bar({"BACK", nullptr, can_delete ? "DELETE" : nullptr});
        lcd.endWrite();
        for (;;) {
            const int key = ui::read_navigation_key();
            if (!key) {
                delay(15);
                continue;
            }
            const DetailEffect effect = detail_transition(&state, line_count, contextual_ui::map_key(key), can_delete);
            if (effect == DETAIL_EFFECT_REDRAW) break;
            if (effect == DETAIL_EFFECT_DELETE) {
                if (firmware_delete::confirm(selected.path, selected.size, delete_generation) != firmware_delete::CANCELLED)
                    return true;
                break;
            }
            if (effect == DETAIL_EFFECT_BACK) {
                ui::wait_released();
                return false;
            }
        }
    }
}

}  // namespace sd_firmware_browser_ui

#endif