#pragma once

#include <stddef.h>
#include <stdint.h>

namespace wifi_ui {

static constexpr uint8_t VISIBLE_ROWS = 3;
static constexpr int LIST_Y = 31;
static constexpr int ROW_HEIGHT = 23;
static constexpr int ROW_GAP = 2;

enum Input : uint8_t {
    INPUT_NONE = 0,
    INPUT_UP,
    INPUT_DOWN,
    INPUT_SELECT,
    INPUT_BACK,
    INPUT_RESCAN,
    INPUT_MANUAL,
};

struct ListState {
    uint8_t selection = 0;
    uint8_t first_visible = 0;
};

Input map_key(int key);
bool move(ListState *state, int count, int delta);
bool selection_visible(const ListState &state);
bool has_above(const ListState &state);
bool has_below(const ListState &state, int count);
void format_network_meta(int32_t rssi, bool open, char *output, size_t output_size);
void mask_password(size_t length, char *output, size_t output_size);

}  // namespace wifi_ui