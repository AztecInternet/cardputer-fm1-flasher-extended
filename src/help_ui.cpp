#include "help_ui.h"

#include <string.h>

#include "ui_keys.h"

namespace help_ui {

namespace {

static const HelpTopic TOPICS[TOPIC_COUNT] = {
    {
        "Install Firmware",
        "Choose SD Card for saved firmware, or Firmware Hub to find and download more. Ninja checks the file and your FM-1. "
        "Confirm twice to install. Keep both devices connected until Ninja finishes checking the installation.",
    },
    {
        "Rescue",
        "Use Rescue if a normal firmware installation cannot recover your FM-1. Rescue may erase firmware, settings and presets. "
        "Review backups and all warnings before continuing. Rescue is not guaranteed to work.",
    },
    {
        "Advanced",
        "Tools for checking your FM-1, making backups and troubleshooting. Some tools can change your FM-1. "
        "Firmware Inspector lets you examine files on the SD card without connecting to an FM-1 or changing files.",
    },
    {
        "Settings",
        "For Wi-Fi, sorting and Installable Only, open Install Firmware, then Firmware Hub and Options. "
        "Ninja remembers your sorting and filter preferences. There are no separate system settings at present.",
    },
};

template <typename Text>
static bool append_line(Text *output, const char *text, size_t length) {
    if (output->count >= sizeof output->lines / sizeof output->lines[0]) return false;
    if (length >= MAX_LINE_CHARS) length = MAX_LINE_CHARS - 1;
    memcpy(output->lines[output->count], text, length);
    output->lines[output->count][length] = 0;
    output->count++;
    return true;
}

template <typename Text>
static bool append_word(const ui_type::Font &font, const char *word, size_t length, int maximum_width,
                        Text *output, char *line, size_t *line_length) {
    size_t offset = 0;
    while (offset < length) {
        char trial[MAX_LINE_CHARS];
        const bool add_space = *line_length > 0;
        size_t trial_length = *line_length;
        memcpy(trial, line, trial_length);
        if (add_space && trial_length + 1 < sizeof trial) trial[trial_length++] = ' ';

        size_t consumed = 0;
        while (offset + consumed < length && trial_length + 1 < sizeof trial) {
            trial[trial_length] = word[offset + consumed];
            trial[trial_length + 1] = 0;
            if (ui_type::text_width(font, trial) > maximum_width) break;
            trial_length++;
            consumed++;
        }

        if (consumed == length - offset) {
            memcpy(line, trial, trial_length + 1);
            *line_length = trial_length;
            return true;
        }

        if (*line_length > 0) {
            if (!append_line(output, line, *line_length)) return false;
            *line_length = 0;
            line[0] = 0;
            continue;
        }

        // A single overlong word is split only after measured fitting. If even
        // one glyph cannot fit, report bounded failure rather than overflow.
        if (consumed == 0) return false;
        if (!append_line(output, word + offset, consumed)) return false;
        offset += consumed;
    }
    return true;
}

}  // namespace

const HelpTopic &topic_for_home(uint8_t home_item) { return TOPICS[home_item < TOPIC_COUNT ? home_item : 0]; }

Input map_key(int key) {
    if (key == '4') return INPUT_CLOSE;
    if (key == ui_key::UP || key == ';') return INPUT_UP;
    if (key == ui_key::DOWN || key == '.') return INPUT_DOWN;
    if (key == 'i' || key == 27) return INPUT_CLOSE;
    return INPUT_NONE;
}

Effect transition(State *state, Input input, uint8_t line_count) {
    if (!state) return EFFECT_NONE;
    const uint8_t maximum_scroll = line_count > VISIBLE_LINES ? line_count - VISIBLE_LINES : 0;
    if (state->scroll > maximum_scroll) state->scroll = maximum_scroll;
    if (input == INPUT_CLOSE) return EFFECT_CLOSE;
    if (input == INPUT_UP && state->scroll > 0) {
        state->scroll--;
        return EFFECT_REDRAW;
    }
    if (input == INPUT_DOWN && state->scroll < maximum_scroll) {
        state->scroll++;
        return EFFECT_REDRAW;
    }
    return EFFECT_NONE;
}

template <typename Text>
static bool wrap_impl(const ui_type::Font &font, const char *text, int maximum_width, Text *output) {
    if (!output) return false;
    output->count = 0;
    memset(output->lines, 0, sizeof output->lines);
    if (!text || maximum_width <= 0) return true;

    char line[MAX_LINE_CHARS] = {};
    size_t line_length = 0;
    const char *cursor = text;
    bool complete = true;
    while (*cursor) {
        while (*cursor == ' ') cursor++;
        if (*cursor == '\n') {
            if (line_length > 0) {
                if (!append_line(output, line, line_length)) return false;
                line_length = 0;
                line[0] = 0;
            } else if (!append_line(output, "", 0)) {
                return false;
            }
            cursor++;
            continue;
        }
        if (!*cursor) break;

        const char *word = cursor;
        while (*cursor && *cursor != ' ' && *cursor != '\n') cursor++;
        const size_t word_length = static_cast<size_t>(cursor - word);
        if (!append_word(font, word, word_length, maximum_width, output, line, &line_length)) {
            complete = false;
            break;
        }
    }
    if (line_length > 0 && !append_line(output, line, line_length)) complete = false;
    return complete;
}

bool wrap_text(const ui_type::Font &font, const char *text, int maximum_width, WrappedText *output) {
    return wrap_impl(font, text, maximum_width, output);
}

bool wrap_document(const ui_type::Font &font, const char *text, int maximum_width, WrappedDocument *output) {
    return wrap_impl(font, text, maximum_width, output);
}

bool has_above(const State &state) { return state.scroll > 0; }

bool has_below(const State &state, uint8_t line_count) {
    return static_cast<uint16_t>(state.scroll) + VISIBLE_LINES < line_count;
}

}  // namespace help_ui

#ifdef ARDUINO

#include <memory>
#include <new>
#include "inspector_fonts.h"
#include "ui.h"
#include "ui_presentation.h"

namespace help_ui {

namespace {

static constexpr int BODY_X = 8;
static constexpr int BODY_Y = 26;
static constexpr int INDICATOR_X = 232;
static constexpr ui_type::Rect BODY_CLIP = {BODY_X, BODY_Y, BODY_WIDTH, 66};

static void draw_horizontal_navigation_triangles(int y) {
    lcd.fillTriangle(8, y + 5, 18, y, 18, y + 10, ui_present::COLOR_ERROR);
    lcd.fillTriangle(31, y + 5, 21, y, 21, y + 10, ui_present::COLOR_ERROR);
}

static void draw_vertical_navigation_triangles(int y) {
    lcd.fillTriangle(13, y, 8, y + 10, 18, y + 10, ui_present::COLOR_ERROR);
    lcd.fillTriangle(26, y + 10, 21, y, 31, y, ui_present::COLOR_ERROR);
}

template <typename Text>
static void draw(const HelpTopic &topic, const Text &wrapped, const State &state, const char *status) {
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    const int title_width = ui_present::browser_title_width(
        ui_type::text_width(inspector_fonts::Barlow15, status));
    ui_present::instrument_browser_header(topic.title, status,
        ui_type::text_width(inspector_fonts::Barlow18, topic.title) > title_width);
    for (uint8_t row = 0; row < VISIBLE_LINES; row++) {
        const uint8_t line = state.scroll + row;
        if (line >= wrapped.count) break;
        const bool horizontal_navigation = topic.navigation_triangles &&
                                           strncmp(wrapped.lines[line], "Switch categories", 17) == 0;
        const bool vertical_navigation = topic.navigation_triangles &&
                                         strncmp(wrapped.lines[line], "Scroll through", 14) == 0;
        const bool navigation_line = horizontal_navigation || vertical_navigation;
        const int navigation_y = BODY_Y + row * inspector_fonts::BarlowMedium18.line_height + 3;
        if (horizontal_navigation) draw_horizontal_navigation_triangles(navigation_y);
        if (vertical_navigation) draw_vertical_navigation_triangles(navigation_y);
        ui_present::text(inspector_fonts::BarlowMedium18, navigation_line ? BODY_X + NAVIGATION_TEXT_OFFSET : BODY_X,
                         BODY_Y + row * inspector_fonts::BarlowMedium18.line_height,
                         wrapped.lines[line], ui_present::COLOR_PALE_ORANGE,
                         ui_present::COLOR_DARK_TEAL, 0, &BODY_CLIP);
    }
    if (has_above(state)) {
        lcd.fillTriangle(INDICATOR_X, BODY_Y + 2, INDICATOR_X - 4, BODY_Y + 7, INDICATOR_X + 4, BODY_Y + 7,
                         ui_present::COLOR_PALE_ORANGE);
    }
    if (has_below(state, wrapped.count)) {
        lcd.fillTriangle(INDICATOR_X, 104, INDICATOR_X - 4, 99, INDICATOR_X + 4, 99,
                         ui_present::COLOR_PALE_ORANGE);
    }
    ui_present::instrument_action_bar({"BACK", nullptr, nullptr});
    lcd.endWrite();
}

template <typename Text>
static void show(const HelpTopic &topic, const Text &wrapped, const char *status) {
    State state;
    draw(topic, wrapped, state, status);
    ui::wait_released();
    for (;;) {
        const int key = ui::read_navigation_key();
        if (!key) {
            delay(15);
            continue;
        }
        const Effect effect = transition(&state, map_key(key), wrapped.count);
        if (effect == EFFECT_CLOSE) {
            ui::wait_released();
            return;
        }
        if (effect == EFFECT_REDRAW) draw(topic, wrapped, state, status);
    }
}

}  // namespace

void run(const HelpTopic &topic) {
    WrappedText wrapped;
    wrap_text(inspector_fonts::BarlowMedium18, topic.body, topic_body_width(topic), &wrapped);
    show(topic, wrapped, "HELP");
}

void run_document(const HelpTopic &topic) {
    std::unique_ptr<WrappedDocument> wrapped(new (std::nothrow) WrappedDocument);
    if (!wrapped || !wrap_document(inspector_fonts::BarlowMedium18, topic.body,
                                   topic_body_width(topic), wrapped.get())) {
        run({topic.title, "Unable to display the full document. See the project source and release notices."});
        return;
    }
    show(topic, *wrapped, "");
}

void run(uint8_t home_item) { run(topic_for_home(home_item)); }

}  // namespace help_ui

#endif