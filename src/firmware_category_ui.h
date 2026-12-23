#pragma once

#include <stdint.h>
#include <strings.h>

#include "ui_presentation.h"
#include "firmware_category_masks.h"

namespace firmware_category_ui {

static constexpr uint8_t ICON_CELL = 14;

inline ui_present::ListIcon kind_icon(const char *kind) {
    using namespace ui_present;
    if (!kind) return ICON_CATEGORY_CHIP;
    if (strcasecmp(kind, "synth") == 0) return ICON_SYNTH;
    if (strcasecmp(kind, "groove") == 0) return ICON_GROOVEBOX;
    if (strcasecmp(kind, "drums") == 0) return ICON_DRUMS;
    if (strcasecmp(kind, "tracker") == 0) return ICON_TRACKER;
    if (strcasecmp(kind, "chords") == 0) return ICON_CHORDS;
    if (strcasecmp(kind, "dev") == 0) return ICON_TOOLS;
    return ICON_CATEGORY_CHIP;
}

inline ui_present::ListIcon row_icon(ui_present::ListIcon category, bool favourite) {
    return favourite ? ui_present::ICON_FAVOURITE : category;
}

// Category screen order follows hub_ui::category_name().
inline ui_present::ListIcon tile_icon(uint8_t category) {
    using namespace ui_present;
    static constexpr ListIcon ICONS[] = {ICON_ALL_CATEGORIES, ICON_SYNTH,
        ICON_GROOVEBOX, ICON_DRUMS, ICON_TRACKER, ICON_CHORDS};
    return category < sizeof ICONS / sizeof ICONS[0] ? ICONS[category] : ICON_NONE;
}

static constexpr uint8_t ICON_MASK_BYTES = ICON_CELL * ICON_CELL / 2;

inline const uint8_t *icon_mask(ui_present::ListIcon icon) {
    using namespace ui_present;
    using namespace firmware_category_masks;
    switch (icon) {
        case ICON_SYNTH: return SYNTH;
        case ICON_GROOVEBOX: return GROOVEBOX;
        case ICON_DRUMS: return DRUMS;
        case ICON_TRACKER: return TRACKER;
        case ICON_CHORDS: return CHORDS;
        case ICON_TOOLS: return TOOLS;
        case ICON_CATEGORY_CHIP: return CHIP;
        case ICON_ALL_CATEGORIES: return ALL;
        default: return nullptr;
    }
}

inline uint8_t icon_coverage(const uint8_t *mask, uint8_t row, uint8_t col) {
    if (!mask || row >= ICON_CELL || col >= ICON_CELL) return 0;
    const uint8_t packed = mask[(row * ICON_CELL + col) / 2];
    return col % 2 ? packed & 0x0f : packed >> 4;
}

}  // namespace firmware_category_ui
