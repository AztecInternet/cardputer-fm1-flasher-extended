#pragma once

#include <stdint.h>

namespace branding_ui {

static constexpr char TITLE[] = "FM-1 NINJA";
// Human-readable form of the public APP_VERSION in platformio.ini.
static constexpr char RELEASE_LABEL[] = "1.0.0 Beta";
static constexpr int16_t EMBLEM_CENTER_X = 14;
static constexpr int16_t EMBLEM_CENTER_Y = 12;
static constexpr int16_t EMBLEM_RADIUS = 10;
static constexpr int16_t EMBLEM_HALF_WIDTH = 9;
static constexpr int16_t EMBLEM_CUTOUT_RADIUS = 2;
static constexpr int16_t TITLE_X = 25;
static constexpr int16_t TITLE_Y = 1;
static constexpr int16_t TITLE_RIGHT = 166;
static constexpr int16_t TITLE_WIDTH = TITLE_RIGHT - TITLE_X;
static constexpr int16_t BUILD_GAP = 2;
static constexpr int16_t BUILD_Y = 3;
static constexpr int16_t BUILD_RIGHT = 167;

}  // namespace branding_ui