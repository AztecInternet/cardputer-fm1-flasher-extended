#pragma once

#include <stddef.h>
#include <stdint.h>

namespace ui_type {

struct Glyph {
    uint32_t bitmap_offset;
    uint8_t width;
    uint8_t height;
    uint8_t advance;
    int8_t x_offset;
    int8_t y_offset;
};

struct KernPair {
    uint8_t left;
    uint8_t right;
    int8_t adjustment;
};

struct Font {
    const uint8_t *bitmap;
    const Glyph *glyphs;
    const KernPair *kerning;
    uint16_t kerning_count;
    uint8_t first;
    uint8_t last;
    uint8_t line_height;
    uint8_t ascent;
};

struct Rect {
    int16_t x;
    int16_t y;
    int16_t width;
    int16_t height;
};

using PixelWriter = void (*)(void *context, int16_t x, int16_t y, uint16_t color);

struct Surface {
    int16_t width;
    int16_t height;
    void *context;
    PixelWriter write_pixel;
};

const Glyph *glyph(const Font &font, char character);
int kerning(const Font &font, char left, char right);
int text_width(const Font &font, const char *text, int letter_spacing = 0);
uint16_t blend_rgb565(uint16_t foreground, uint16_t background, uint8_t coverage);

// Draw at a top-left line origin. Glyph bearings and the font ascent determine
// each bitmap's baseline position. Returns the measured advance of the string.
int draw_text(const Surface &surface, const Rect &clip, const Font &font, int16_t x, int16_t y, const char *text,
              uint16_t foreground, uint16_t background, int letter_spacing = 0);

// Copies text into output and replaces its tail with "..." when needed. The
// result is always NUL-terminated when output_size is non-zero.
bool ellipsize(const Font &font, const char *text, int maximum_width, char *output, size_t output_size,
               int letter_spacing = 0);

// Measured, allocation-free, lossless wrapping. Long words and filenames are
// split at glyph boundaries when no whitespace break fits.
uint16_t wrapped_line_count(const Font &font, const char *text, int maximum_width,
                            int letter_spacing = 0);
bool wrapped_line_at(const Font &font, const char *text, int maximum_width, uint16_t line_index,
                     char *output, size_t output_size, int letter_spacing = 0);

}  // namespace ui_type