#include "ui_typography.h"

#include <string.h>

namespace ui_type {

const Glyph *glyph(const Font &font, char character) {
    const uint8_t code = static_cast<uint8_t>(character);
    if (code < font.first || code > font.last) return nullptr;
    return &font.glyphs[code - font.first];
}

int kerning(const Font &font, char left, char right) {
    const uint8_t l = static_cast<uint8_t>(left);
    const uint8_t r = static_cast<uint8_t>(right);
    uint16_t low = 0;
    uint16_t high = font.kerning_count;
    const uint16_t wanted = static_cast<uint16_t>(l) << 8 | r;
    while (low < high) {
        const uint16_t middle = low + (high - low) / 2;
        const KernPair &pair = font.kerning[middle];
        const uint16_t current = static_cast<uint16_t>(pair.left) << 8 | pair.right;
        if (current < wanted) low = middle + 1;
        else high = middle;
    }
    if (low >= font.kerning_count) return 0;
    const KernPair &pair = font.kerning[low];
    return pair.left == l && pair.right == r ? pair.adjustment : 0;
}

int text_width(const Font &font, const char *text, int letter_spacing) {
    if (!text || !*text) return 0;
    int width = 0;
    char previous = 0;
    bool have_previous = false;
    for (const char *p = text; *p; ++p) {
        const Glyph *current = glyph(font, *p);
        if (!current) continue;
        if (have_previous) width += kerning(font, previous, *p) + letter_spacing;
        width += current->advance;
        previous = *p;
        have_previous = true;
    }
    return width;
}

uint16_t blend_rgb565(uint16_t foreground, uint16_t background, uint8_t coverage) {
    if (coverage == 0) return background;
    if (coverage >= 15) return foreground;
    const uint8_t inverse = 15 - coverage;
    const uint16_t fr = (foreground >> 11) & 0x1F;
    const uint16_t fg = (foreground >> 5) & 0x3F;
    const uint16_t fb = foreground & 0x1F;
    const uint16_t br = (background >> 11) & 0x1F;
    const uint16_t bg = (background >> 5) & 0x3F;
    const uint16_t bb = background & 0x1F;
    const uint16_t r = (fr * coverage + br * inverse + 7) / 15;
    const uint16_t g = (fg * coverage + bg * inverse + 7) / 15;
    const uint16_t b = (fb * coverage + bb * inverse + 7) / 15;
    return static_cast<uint16_t>((r << 11) | (g << 5) | b);
}

static bool contains(const Rect &rect, int16_t x, int16_t y) {
    return x >= rect.x && y >= rect.y && x < rect.x + rect.width && y < rect.y + rect.height;
}

int draw_text(const Surface &surface, const Rect &clip, const Font &font, int16_t x, int16_t y, const char *text,
              uint16_t foreground, uint16_t background, int letter_spacing) {
    if (!text || !surface.write_pixel) return 0;
    const int16_t origin = x;
    char previous = 0;
    bool have_previous = false;
    for (const char *p = text; *p; ++p) {
        const Glyph *current = glyph(font, *p);
        if (!current) continue;
        if (have_previous) x += kerning(font, previous, *p) + letter_spacing;
        const int16_t glyph_x = x + current->x_offset;
        const int16_t glyph_y = y + font.ascent + current->y_offset;
        uint32_t pixel = 0;
        for (uint8_t row = 0; row < current->height; ++row) {
            for (uint8_t column = 0; column < current->width; ++column, ++pixel) {
                const uint8_t packed = font.bitmap[current->bitmap_offset + pixel / 2];
                const uint8_t coverage = pixel & 1 ? packed & 0x0F : packed >> 4;
                if (!coverage) continue;
                const int16_t px = glyph_x + column;
                const int16_t py = glyph_y + row;
                if (px < 0 || py < 0 || px >= surface.width || py >= surface.height || !contains(clip, px, py)) continue;
                surface.write_pixel(surface.context, px, py, blend_rgb565(foreground, background, coverage));
            }
        }
        x += current->advance;
        previous = *p;
        have_previous = true;
    }
    return x - origin;
}

bool ellipsize(const Font &font, const char *text, int maximum_width, char *output, size_t output_size,
               int letter_spacing) {
    if (!output || output_size == 0) return false;
    output[0] = 0;
    if (!text) return false;
    const size_t input_length = strlen(text);
    const size_t copy_length = input_length < output_size - 1 ? input_length : output_size - 1;
    memcpy(output, text, copy_length);
    output[copy_length] = 0;
    const bool buffer_truncated = copy_length < input_length;
    if (!buffer_truncated && text_width(font, output, letter_spacing) <= maximum_width) return false;

    static constexpr char ELLIPSIS[] = "...";
    if (text_width(font, ELLIPSIS, letter_spacing) > maximum_width || output_size < sizeof ELLIPSIS) {
        output[0] = 0;
        return true;
    }
    size_t prefix = copy_length < output_size - sizeof ELLIPSIS ? copy_length : output_size - sizeof ELLIPSIS;
    ++prefix;
    while (prefix > 0) {
        --prefix;
        memcpy(output, text, prefix);
        memcpy(output + prefix, ELLIPSIS, sizeof ELLIPSIS);
        if (text_width(font, output, letter_spacing) <= maximum_width) return true;
    }
    memcpy(output, ELLIPSIS, sizeof ELLIPSIS);
    return true;
}

namespace {

bool next_wrapped_line(const Font &font, const char **cursor, int maximum_width,
                       const char **line_start, size_t *line_length, int letter_spacing) {
    if (!cursor || !*cursor || !**cursor || !line_start || !line_length || maximum_width <= 0) return false;
    const char *start = *cursor;
    const char *p = start;
    const char *last_break = nullptr;
    size_t fitting = 0;
    while (*p) {
        const size_t length = static_cast<size_t>(p - start + 1);
        char measured[128];
        const size_t copy = length < sizeof measured ? length : sizeof measured - 1;
        memcpy(measured, start, copy);
        measured[copy] = 0;
        if (copy < length || text_width(font, measured, letter_spacing) > maximum_width) break;
        fitting = length;
        if (*p == ' ') last_break = p;
        ++p;
    }
    if (!fitting) fitting = 1;
    size_t length = fitting;
    // Keep a fitted break space in the preceding line. It is visually inert at
    // the line edge, but retaining it makes wrapping lossless for filenames and
    // identifiers prefixed by labels such as "Saved file: ".
    if (*p && last_break && last_break >= start) {
        length = static_cast<size_t>(last_break - start + 1);
    }
    *line_start = start;
    *line_length = length;
    *cursor = start + length;
    return true;
}

}  // namespace

uint16_t wrapped_line_count(const Font &font, const char *text, int maximum_width, int letter_spacing) {
    if (!text) return 0;
    uint16_t count = 0;
    const char *cursor = text;
    const char *start = nullptr;
    size_t length = 0;
    while (next_wrapped_line(font, &cursor, maximum_width, &start, &length, letter_spacing)) {
        if (count != UINT16_MAX) ++count;
    }
    return count;
}

bool wrapped_line_at(const Font &font, const char *text, int maximum_width, uint16_t line_index,
                     char *output, size_t output_size, int letter_spacing) {
    if (!output || !output_size || !text) return false;
    output[0] = 0;
    const char *cursor = text;
    const char *start = nullptr;
    size_t length = 0;
    uint16_t current = 0;
    while (next_wrapped_line(font, &cursor, maximum_width, &start, &length, letter_spacing)) {
        if (current++ != line_index) continue;
        const size_t copy = length < output_size - 1 ? length : output_size - 1;
        memcpy(output, start, copy);
        output[copy] = 0;
        return copy == length;
    }
    return false;
}

}  // namespace ui_type