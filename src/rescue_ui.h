#pragma once

namespace rescue_ui {

static constexpr int BODY_X = 8;
static constexpr int BODY_Y = 28;
static constexpr int BODY_WIDTH = 224;
static constexpr int MEDIUM_VISIBLE_LINES = 3;
static constexpr int COMPACT_VISIBLE_LINES = 4;

struct Actions {
    int left = 0;
    int center = 0;
    int right = 0;
};

int map_soft_key(int key, const Actions &actions);
const char *label_for_key(int key);

}  // namespace rescue_ui