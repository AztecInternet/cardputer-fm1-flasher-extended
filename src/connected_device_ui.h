#pragma once

#include <stdint.h>

#include "contextual_ui.h"
#include "help_ui.h"
#include "ui_typography.h"

namespace connected_device_ui {

static constexpr uint8_t ITEM_COUNT = 4;
static constexpr uint8_t VISIBLE_ROWS = 3;
static constexpr int LIST_Y = 27;
static constexpr int ROW_HEIGHT = 25;
static constexpr int ROW_GAP = 2;
static constexpr int ROW_X = 5;
static constexpr int ROW_WIDTH = 230;
static constexpr int LABEL_INSET = 5;
static constexpr int SECONDARY_GAP = 12;
// Guaranteed with the widest Barlow15 classification ("READ ONLY", 67 px).
static constexpr int LABEL_WIDTH = ROW_WIDTH - LABEL_INSET - 67 - SECONDARY_GAP;
static constexpr uint8_t BODY_FIELD_LIMIT = 4;
static constexpr uint8_t BODY_VISIBLE_LINES = 4;
static constexpr int BODY_X = 8;
static constexpr int BODY_Y = 28;
static constexpr int BODY_LINE_HEIGHT = 19;
static constexpr int BODY_WIDTH = 218;
static constexpr size_t BODY_LINE_CHARS = 96;
static constexpr uint8_t MESSAGE_VISIBLE_LINES = 3;
static constexpr int MESSAGE_LINE_HEIGHT = 24;
static constexpr size_t DETAIL_TITLE_CHARS = 32;
static constexpr size_t DETAIL_STATUS_CHARS = 16;
static constexpr size_t DETAIL_FIELD_CHARS = 384;

enum Operation : uint8_t {
    OPERATION_INFORMATION = 0,
    OPERATION_BACKUP,
    OPERATION_RESCUE,
    OPERATION_RESTART,
    OPERATION_NONE = 0xFF,
};

enum Effect : uint8_t {
    EFFECT_NONE = 0,
    EFFECT_REDRAW,
    EFFECT_DETAILS,
    EFFECT_SELECT,
    EFFECT_EXIT,
};

struct State {
    uint8_t selection = 0;
    uint8_t first_visible = 0;
};

enum ConfirmationEffect : uint8_t {
    CONFIRM_NONE = 0,
    CONFIRM_REDRAW,
    CONFIRM_DETAILS,
    CONFIRM_BACK,
    CONFIRM_EXECUTE,
};

struct ConfirmationState {
    bool armed = false;
    bool release_required = false;
};

struct TextBody {
    const char *fields[BODY_FIELD_LIMIT] = {};
    uint8_t count = 0;
};

struct TextViewport {
    uint16_t scroll = 0;
};

struct DetailSnapshot {
    Operation operation = OPERATION_NONE;
    bool valid = false;
    char title[DETAIL_TITLE_CHARS] = {};
    char status[DETAIL_STATUS_CHARS] = {};
    char fields[BODY_FIELD_LIMIT][DETAIL_FIELD_CHARS] = {};
    uint8_t count = 0;
};

State initial_state(int selection = 0);
Effect transition(State *state, contextual_ui::Input input, Operation *operation = nullptr,
                  bool operation_active = false);
bool selection_visible(const State &state);
bool has_above(const State &state);
bool has_below(const State &state);
const char *label(uint8_t item);
const char *classification(uint8_t item);
bool destructive(Operation operation);
bool available(Operation operation, bool fm1_allowed);
const help_ui::HelpTopic &help_topic(uint8_t item);

TextBody text_body(const char *line1, const char *line2 = nullptr,
                   const char *line3 = nullptr, const char *line4 = nullptr);
uint16_t wrapped_line_count(const ui_type::Font &font, const TextBody &body,
                            int maximum_width = BODY_WIDTH);
bool wrapped_line_at(const ui_type::Font &font, const TextBody &body,
                     int maximum_width, uint16_t line_index,
                     char *output, size_t output_size);
uint16_t maximum_scroll(uint16_t line_count,
                        uint8_t visible_lines = BODY_VISIBLE_LINES);
bool scroll(TextViewport *viewport, int delta, uint16_t line_count,
            uint8_t visible_lines = BODY_VISIBLE_LINES);
bool at_end(const TextViewport &viewport, uint16_t line_count,
            uint8_t visible_lines = BODY_VISIBLE_LINES);
bool set_detail(DetailSnapshot *snapshot, Operation operation,
                const char *title, const char *status,
                const char *line1, const char *line2 = nullptr,
                const char *line3 = nullptr, const char *line4 = nullptr);
TextBody detail_body(const DetailSnapshot &snapshot);
const DetailSnapshot *detail_for_operation(Operation operation,
                                           const DetailSnapshot &information,
                                           const DetailSnapshot &backup);

ConfirmationEffect confirmation_transition(ConfirmationState *state,
                                           contextual_ui::Input input, bool ready);
void confirmation_released(ConfirmationState *state);

}  // namespace connected_device_ui