#include "hub_ui.h"

#include <stdio.h>
#include <string.h>

#include "ui_keys.h"

namespace hub_ui {

namespace {

static const char *const CATEGORY_NAMES[CATEGORY_COUNT] = {
    "All", "Synth", "Groove", "Drums", "Tracker", "Chords+",
};

static const char *const CATEGORY_SUBTITLES[CATEGORY_COUNT] = {
    "Every compatible firmware",
    "Leads, FM, poly & wavetable",
    "Sequencers & grooveboxes",
    "Drum machines & samplers",
    "Pattern & hex trackers",
    "Chord engines, MIDI & tools",
};

static const help_ui::HelpTopic HELP_TOPICS[] = {
    {
        "Hub Categories",
        "Choose a category with the directional keys. The bottom boxes map 4 to Back, 5 to Help and 6 to Open. C changes "
        "the chip filter, U updates the catalog and W opens Wi-Fi setup. Catalog entries do not prove compatibility or authorise flashing.",
    },
    {
        "Hub Browser",
        "Browse matching firmware with Up and Down. The bottom boxes map 4 to Back, 5 to Search and 6 to View. C changes "
        "the chip filter and U updates the catalog. Search and help do not download or flash firmware.",
    },
    {
        "Firmware Details",
        "Read the description with Up and Down. The bottom boxes map 4 to Back, 5 to Help and 6 to the existing Open/download "
        "action. Catalog descriptions and ratings do not establish compatibility or permission to flash.",
    },
};

static const contextual_ui::Actions ACTIONS[] = {
    {"BACK", "HELP", "OPEN"},
    {"BACK", "SEARCH", "VIEW"},
    {"BACK", "HELP", "OPEN"},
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

}  // namespace

Input map_key(Context context, int key) {
    if (key == '4') return INPUT_BACK;
    if (key == '5') return context == CONTEXT_BROWSER ? INPUT_SEARCH : INPUT_HELP;
    if (key == '6') return INPUT_SELECT;
    if (key == 'i') return INPUT_HELP;
    if (key == 27) return INPUT_BACK;
    if (key == '\n') return INPUT_SELECT;
    if (key == 'c') return INPUT_CHIP;
    if (key == 'u') return INPUT_UPDATE;
    if (context == CONTEXT_CATEGORIES) {
        if (key == ui_key::UP || key == ';' || key == 'k') return INPUT_UP;
        if (key == ui_key::DOWN || key == '.' || key == 'j' || key == 's') return INPUT_DOWN;
        if (key == ui_key::LEFT || key == ',' || key == 'a' || key == 'h') return INPUT_LEFT;
        if (key == ui_key::RIGHT || key == '/' || key == 'd' || key == 'l') return INPUT_RIGHT;
        if (key == 'w') return INPUT_WIFI;
    } else if (context == CONTEXT_BROWSER) {
        if (key == ui_key::UP || key == ';' || key == 'k') return INPUT_UP;
        if (key == ui_key::DOWN || key == '.' || key == 'j') return INPUT_DOWN;
        if (key == ui_key::LEFT || key == ',') return INPUT_LEFT;
        if (key == ui_key::RIGHT || key == '/') return INPUT_RIGHT;
        if (key == 's') return INPUT_SEARCH;
    } else {
        if (key == ui_key::UP || key == ';' || key == 'k') return INPUT_UP;
        if (key == ui_key::DOWN || key == '.' || key == 'j') return INPUT_DOWN;
        if (key == ui_key::LEFT || key == ',') return INPUT_LEFT;
        if (key == ui_key::RIGHT || key == '/') return INPUT_RIGHT;
    }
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

const help_ui::HelpTopic &help_topic(Context context) {
    const uint8_t index = context <= CONTEXT_DETAIL ? static_cast<uint8_t>(context) : 0;
    return HELP_TOPICS[index];
}

const contextual_ui::Actions &actions(Context context) {
    const uint8_t index = context <= CONTEXT_DETAIL ? static_cast<uint8_t>(context) : 0;
    return ACTIONS[index];
}

}  // namespace hub_ui