#include "installation_log_ui.h"

#include <M5Cardputer.h>
#include <SD.h>
#include <stdio.h>

#include "contextual_ui.h"
#include "installation_log.h"
#include "installation_log_sd.h"
#include "installation_log_viewer.h"
#include "inspector_fonts.h"
#include "ui.h"
#include "ui_presentation.h"

namespace installation_log_ui {
namespace {

static constexpr uint8_t VISIBLE_ROWS = 3;
static constexpr int VIEW_BODY_X = 8;
static constexpr int VIEW_BODY_Y = 26;
static constexpr int VIEW_BODY_WIDTH = 224;
static constexpr int VIEW_ROW_HEIGHT = 20;
static constexpr size_t VIEW_LINE_CHARS = installation_log::MAX_LINE + 1;
static constexpr ui_type::Rect VIEW_BODY_CLIP = {
    VIEW_BODY_X, VIEW_BODY_Y, VIEW_BODY_WIDTH,
    installation_log_viewer::VISIBLE_ROWS * VIEW_ROW_HEIGHT,
};

void draw_list(const installation_log_sd::Catalog &catalog, uint8_t selected, uint8_t first) {
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    char position[12];
    if (catalog.count) {
        snprintf(position, sizeof position, "%u/%u", static_cast<unsigned>(selected) + 1,
                 static_cast<unsigned>(catalog.count));
    } else {
        snprintf(position, sizeof position, "0/0");
    }
    ui_present::instrument_header("Operation Logs", position);
    for (uint8_t row = 0; row < VISIBLE_ROWS; ++row) {
        const uint8_t item = first + row;
        if (item >= catalog.count) break;
        const installation_log_sd::Entry &entry = catalog.entries[item];
        char secondary[24];
        snprintf(secondary, sizeof secondary, "%lu bytes", static_cast<unsigned long>(entry.size));
        ui_present::list_row(5, 27 + row * 27, 230, 25, entry.name, item == selected,
                             ui_present::ICON_NONE, secondary);
    }
    ui_present::instrument_action_bar({"BACK", nullptr, catalog.count ? "OPEN" : nullptr});
    lcd.endWrite();
}

uint32_t count_lines(File &file) {
    if (!file.seek(0)) return 0;
    uint32_t count = 0;
    bool line_start = true;
    while (file.available()) {
        if (line_start && count != UINT32_MAX) ++count;
        line_start = file.read() == '\n';
    }
    return count;
}

bool read_line(File &file, uint32_t wanted, char out[VIEW_LINE_CHARS]) {
    out[0] = 0;
    if (!file.seek(0)) return false;
    uint32_t current = 0;
    while (current < wanted && file.available()) {
        if (file.read() == '\n') ++current;
    }
    if (current != wanted || !file.available()) return false;
    size_t used = 0;
    while (file.available()) {
        const int value = file.read();
        if (value < 0 || value == '\n') break;
        if (value != '\r' && used + 1 < VIEW_LINE_CHARS)
            out[used++] = static_cast<char>(value);
    }
    out[used] = 0;
    return true;
}

uint16_t segment_count(File &file, uint32_t line) {
    char text[VIEW_LINE_CHARS];
    if (!read_line(file, line, text)) return 1;
    return installation_log_viewer::wrapped_segment_count(
        inspector_fonts::Barlow15, text, VIEW_BODY_WIDTH);
}

void draw_normal_row(File &file, uint32_t line_index, uint8_t row, bool selected,
                     int horizontal_offset = 0, const char *cached = nullptr) {
    char loaded[VIEW_LINE_CHARS];
    const char *line = cached;
    if (!line) {
        read_line(file, line_index, loaded);
        line = loaded;
    }
    const int y = VIEW_BODY_Y + row * VIEW_ROW_HEIGHT;
    const uint16_t background = selected ? ui_present::COLOR_INSTRUMENT_SELECTED
                                         : ui_present::COLOR_DARK_TEAL;
    const uint16_t foreground = selected ? ui_present::COLOR_SELECTED_TEXT
                                         : ui_present::COLOR_PALE_ORANGE;
    lcd.fillRect(VIEW_BODY_X - 3, y, VIEW_BODY_WIDTH + 6, VIEW_ROW_HEIGHT, background);
    const ui_type::Rect clip = {
        VIEW_BODY_X, static_cast<int16_t>(y), VIEW_BODY_WIDTH,
        inspector_fonts::Barlow15.line_height,
    };
    ui_present::text(inspector_fonts::Barlow15, VIEW_BODY_X - horizontal_offset, y,
                     line, foreground, background, 0, &clip);
}

void draw_normal(File &file, const installation_log_sd::Entry &entry,
                 const installation_log_viewer::State &state, uint32_t line_count,
                 char selected_text[VIEW_LINE_CHARS]) {
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    char position[24];
    snprintf(position, sizeof position, "%lu/%lu",
             static_cast<unsigned long>(line_count ? state.selected_line + 1 : 0),
             static_cast<unsigned long>(line_count));
    ui_present::instrument_header(entry.name, position);
    for (uint8_t row = 0; row < installation_log_viewer::VISIBLE_ROWS; ++row) {
        const uint32_t line = state.first_visible_line + row;
        if (line >= line_count) break;
        const bool selected = line == state.selected_line;
        if (selected) {
            read_line(file, line, selected_text);
            draw_normal_row(file, line, row, true, 0, selected_text);
        } else {
            draw_normal_row(file, line, row, false);
        }
    }
    ui_present::instrument_action_bar(installation_log_viewer::actions(state.mode));
    lcd.endWrite();
}

void draw_wrapped(File &file, const installation_log_sd::Entry &entry,
                  const installation_log_viewer::State &state, uint32_t line_count) {
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    char position[24];
    snprintf(position, sizeof position, "%lu/%lu",
             static_cast<unsigned long>(line_count ? state.wrapped_line + 1 : 0),
             static_cast<unsigned long>(line_count));
    ui_present::instrument_header(entry.name, position);
    uint32_t logical_line = state.wrapped_line;
    uint16_t segment = state.wrapped_segment;
    for (uint8_t row = 0; row < installation_log_viewer::VISIBLE_ROWS && logical_line < line_count; ++row) {
        char text[VIEW_LINE_CHARS];
        char wrapped[VIEW_LINE_CHARS];
        if (!read_line(file, logical_line, text)) break;
        const uint16_t segments = installation_log_viewer::wrapped_segment_count(
            inspector_fonts::Barlow15, text, VIEW_BODY_WIDTH);
        if (segment >= segments) segment = 0;
        installation_log_viewer::wrapped_segment_at(
            inspector_fonts::Barlow15, text, VIEW_BODY_WIDTH, segment,
            wrapped, sizeof wrapped);
        ui_present::text(inspector_fonts::Barlow15, VIEW_BODY_X,
                         VIEW_BODY_Y + row * VIEW_ROW_HEIGHT, wrapped,
                         ui_present::COLOR_PALE_ORANGE, ui_present::COLOR_DARK_TEAL,
                         0, &VIEW_BODY_CLIP);
        if (++segment >= segments) {
            ++logical_line;
            segment = 0;
        }
    }
    ui_present::instrument_action_bar(installation_log_viewer::actions(state.mode));
    lcd.endWrite();
}

void view(const installation_log_sd::Entry &entry) {
    File file = SD.open(entry.path, FILE_READ);
    if (!file || file.isDirectory()) {
        if (file) file.close();
        return;
    }
    const uint32_t count = count_lines(file);
    installation_log_viewer::State state = installation_log_viewer::initial_state(millis());
    char selected_text[VIEW_LINE_CHARS] = {};
    int last_offset = -1;
    draw_normal(file, entry, state, count, selected_text);
    ui::wait_released();
    for (;;) {
        const uint32_t now = millis();
        const contextual_ui::Input input = contextual_ui::map_key(ui::read_navigation_key());
        if (input == contextual_ui::INPUT_BACK || input == contextual_ui::INPUT_ACTION_LEFT) {
            file.close();
            return;
        }
        bool redraw = false;
        if (input == contextual_ui::INPUT_ACTION_RIGHT) {
            installation_log_viewer::toggle_mode(&state, count, now);
            redraw = true;
        } else if (state.mode == installation_log_viewer::MODE_NORMAL) {
            if (input == contextual_ui::INPUT_UP)
                redraw = installation_log_viewer::move_normal(&state, -1, count, now);
            else if (input == contextual_ui::INPUT_DOWN)
                redraw = installation_log_viewer::move_normal(&state, 1, count, now);
        } else if (input == contextual_ui::INPUT_UP || input == contextual_ui::INPUT_DOWN) {
            const uint16_t current = segment_count(file, state.wrapped_line);
            const uint16_t previous = state.wrapped_line ? segment_count(file, state.wrapped_line - 1) : 0;
            redraw = installation_log_viewer::move_wrapped(
                &state, input == contextual_ui::INPUT_UP ? -1 : 1, count, current, previous);
        }
        if (redraw) {
            last_offset = -1;
            if (state.mode == installation_log_viewer::MODE_NORMAL)
                draw_normal(file, entry, state, count, selected_text);
            else
                draw_wrapped(file, entry, state, count);
        } else if (state.mode == installation_log_viewer::MODE_NORMAL && count) {
            const int offset = installation_log_viewer::marquee_offset(
                state, now, ui_type::text_width(inspector_fonts::Barlow15, selected_text),
                VIEW_BODY_WIDTH);
            if (offset != last_offset) {
                const uint8_t row = static_cast<uint8_t>(state.selected_line - state.first_visible_line);
                lcd.startWrite();
                draw_normal_row(file, state.selected_line, row, true, offset, selected_text);
                lcd.endWrite();
                last_offset = offset;
            }
        }
        delay(15);
    }
}

}  // namespace

void run() {
    installation_log_sd::Catalog catalog;
    if (!installation_log_sd::scan(&catalog)) {
        ui::clear_log();
        ui::console("Operation Logs", ui::ORANGE);
        ulog("SD card or operation log directory unavailable.");
        ui::status("Any key: back");
        ui::wait_released();
        while (!ui::read_key()) delay(20);
        return;
    }
    uint8_t selected = 0;
    uint8_t first = 0;
    ui::wait_released();
    for (;;) {
        draw_list(catalog, selected, first);
        for (;;) {
            const contextual_ui::Input input = contextual_ui::map_key(ui::read_navigation_key());
            if (input == contextual_ui::INPUT_BACK || input == contextual_ui::INPUT_ACTION_LEFT) return;
            if (input == contextual_ui::INPUT_UP && selected > 0) {
                --selected;
                if (selected < first) first = selected;
                break;
            }
            if (input == contextual_ui::INPUT_DOWN && selected + 1 < catalog.count) {
                ++selected;
                if (selected >= first + VISIBLE_ROWS) first = selected - VISIBLE_ROWS + 1;
                break;
            }
            if ((input == contextual_ui::INPUT_SELECT || input == contextual_ui::INPUT_ACTION_RIGHT) &&
                selected < catalog.count) {
                view(catalog.entries[selected]);
                ui::wait_released();
                break;
            }
            delay(15);
        }
    }
}

}  // namespace installation_log_ui