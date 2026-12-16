#pragma once

#include <stddef.h>
#include <stdint.h>

#include "ui_typography.h"

namespace help_ui {

static constexpr uint8_t TOPIC_COUNT = 4;
static constexpr uint8_t VISIBLE_LINES = 3;
static constexpr uint8_t MAX_LINES = 24;
static constexpr size_t MAX_LINE_CHARS = 64;
static constexpr int BODY_WIDTH = 216;
static constexpr int NAVIGATION_TEXT_OFFSET = 26;

struct HelpTopic {
    const char *title;
    const char *body;
    bool navigation_triangles = false;
};

struct WrappedText {
    uint8_t count = 0;
    char lines[MAX_LINES][MAX_LINE_CHARS] = {};
};

static constexpr uint8_t DOCUMENT_MAX_LINES = 192;
struct WrappedDocument {
    uint8_t count = 0;
    char lines[DOCUMENT_MAX_LINES][MAX_LINE_CHARS] = {};
};

enum Input : uint8_t {
    INPUT_NONE = 0,
    INPUT_UP,
    INPUT_DOWN,
    INPUT_CLOSE,
};

enum Effect : uint8_t {
    EFFECT_NONE = 0,
    EFFECT_REDRAW,
    EFFECT_CLOSE,
};

struct State {
    uint8_t scroll = 0;
};

const HelpTopic &topic_for_home(uint8_t home_item);
Input map_key(int key);
Effect transition(State *state, Input input, uint8_t line_count);
bool wrap_text(const ui_type::Font &font, const char *text, int maximum_width, WrappedText *output);
bool wrap_document(const ui_type::Font &font, const char *text, int maximum_width, WrappedDocument *output);
constexpr int topic_body_width(const HelpTopic &topic) {
    return BODY_WIDTH - (topic.navigation_triangles ? NAVIGATION_TEXT_OFFSET : 0);
}
bool has_above(const State &state);
bool has_below(const State &state, uint8_t line_count);

// Contextual help is descriptive only and cannot expose firmware actions.
constexpr uint8_t executable_action_count() { return 0; }

#ifdef ARDUINO
void run(const HelpTopic &topic);
void run_document(const HelpTopic &topic);
void run(uint8_t home_item);
#endif

}  // namespace help_ui