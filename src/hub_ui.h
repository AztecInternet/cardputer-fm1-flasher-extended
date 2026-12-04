#pragma once

#include <stddef.h>
#include <stdint.h>

#include "help_ui.h"
#include "ui_typography.h"

namespace hub_ui {

static constexpr uint8_t CATEGORY_COUNT = 6;
static constexpr uint8_t BROWSER_VISIBLE_ROWS = 4;
static constexpr uint8_t DETAIL_VISIBLE_LINES = 3;
static constexpr size_t WRAP_LINE_CHARS = 128;

enum Context : uint8_t {
    CONTEXT_CATEGORIES = 0,
    CONTEXT_BROWSER,
    CONTEXT_DETAIL,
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
    INPUT_CHIP,
    INPUT_UPDATE,
    INPUT_WIFI,
};

struct ListState {
    uint16_t selection = 0;
    uint16_t first_visible = 0;
};

struct TextLine {
    const char *start = nullptr;
    size_t length = 0;
    const char *next = nullptr;
};

Input map_key(Context context, int key);
bool move_list(ListState *state, int count, int delta, uint8_t visible_rows = BROWSER_VISIBLE_ROWS);
bool selection_visible(const ListState &state, uint8_t visible_rows = BROWSER_VISIBLE_ROWS);
bool has_above(const ListState &state);
bool has_below(const ListState &state, int count, uint8_t visible_rows = BROWSER_VISIBLE_ROWS);

const char *category_name(uint8_t category);
const char *category_subtitle(uint8_t category);
const char *human_kind(const char *kind);
void format_size(uint32_t bytes, char *output, size_t output_size);
void format_metadata(const char *kind, uint32_t bytes, uint16_t stars, char *output, size_t output_size);

bool next_wrapped_line(const ui_type::Font &font, const char *text, int maximum_width, TextLine *line);
uint16_t wrapped_line_count(const ui_type::Font &font, const char *text, int maximum_width);
bool wrapped_line_at(const ui_type::Font &font, const char *text, int maximum_width, uint16_t index,
                     char *output, size_t output_size);
uint16_t maximum_scroll(uint16_t line_count, uint8_t visible_lines = DETAIL_VISIBLE_LINES);

const help_ui::HelpTopic &help_topic(Context context);
const char *category_footer_text();
const char *browser_footer_text();
const char *detail_footer_text();

}  // namespace hub_ui