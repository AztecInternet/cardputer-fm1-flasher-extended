#pragma once

#include <stddef.h>
#include <stdint.h>

#include "battery_policy.h"

namespace battery_ui {

constexpr uint16_t rgb565(uint8_t red, uint8_t green, uint8_t blue) {
    return static_cast<uint16_t>(((red & 0xF8u) << 8) | ((green & 0xFCu) << 3) |
                                 (blue >> 3));
}

static constexpr uint8_t GREEN_MIN_PERCENT = 51;
static constexpr uint8_t YELLOW_MIN_PERCENT = 26;
static constexpr uint16_t COLOR_OUTLINE = rgb565(0xC5, 0xED, 0xE2);
static constexpr uint16_t COLOR_GREEN = rgb565(0x4A, 0xDE, 0x80);
static constexpr uint16_t COLOR_YELLOW = rgb565(0xFA, 0xCC, 0x15);
static constexpr uint16_t COLOR_RED = rgb565(0xFF, 0x45, 0x45);

struct Box {
    int16_t x;
    int16_t y;
    int16_t width;
    int16_t height;
};

static constexpr int16_t REGION_X = 168;
static constexpr int16_t PERCENT_RIGHT = 200;
static constexpr Box BODY = {204, 5, 29, 14};
static constexpr Box INTERIOR = {206, 7, 25, 10};
static constexpr Box TERMINAL = {233, 9, 5, 6};
static constexpr Box CHARGING_MARKER = {214, 4, 9, 16};

struct Visual {
    bool known = false;
    uint8_t percent = 0;
    uint8_t fill_width = 0;
    uint16_t fill_color = COLOR_RED;
    bool charging = false;
};

uint16_t fill_color(uint8_t percent);
uint8_t proportional_fill_width(uint8_t percent);
Visual visual(const battery_policy::Reading &reading);
bool format_percentage(const battery_policy::Reading &reading,
                       char *output, size_t output_size);

}  // namespace battery_ui