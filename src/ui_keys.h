#pragma once

namespace ui_key {

// Project-local normalized navigation values. They are deliberately outside
// the byte/ASCII range returned for ordinary Cardputer keys.
static constexpr int LEFT = 0x100;
static constexpr int RIGHT = 0x101;
static constexpr int UP = 0x102;
static constexpr int DOWN = 0x103;

// M5Stack's Cardputer Fn layer maps ; , . / to Up, Left, Down, Right.
// Older M5Cardputer releases expose this as fn=true plus the base character.
constexpr int normalize_cardputer_arrow(bool fn, char character) {
    if (!fn) return 0;
    if (character == ';' || character == ':') return UP;
    if (character == ',' || character == '<') return LEFT;
    if (character == '.' || character == '>') return DOWN;
    if (character == '/' || character == '?') return RIGHT;
    return 0;
}

}  // namespace ui_key