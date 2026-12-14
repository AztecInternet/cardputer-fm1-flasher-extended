#pragma once

#include <stdint.h>

namespace hub_browse_index {

static constexpr uint8_t CATEGORY_MASK = 0x07;
static constexpr uint8_t ACQUISITION_AVAILABLE = 0x08;
static constexpr uint8_t SEARCH_MATCH = 0x10;

inline uint8_t base_flags(uint8_t category, bool available) {
    return static_cast<uint8_t>((category & CATEGORY_MASK) |
                                (available ? ACQUISITION_AVAILABLE : 0) | SEARCH_MATCH);
}

inline void set_search_match(uint8_t *flags, bool matches) {
    if (!flags) return;
    if (matches) *flags |= SEARCH_MATCH;
    else *flags &= static_cast<uint8_t>(~SEARCH_MATCH);
}

inline void set_available(uint8_t *flags, bool available) {
    if (!flags) return;
    if (available) *flags |= ACQUISITION_AVAILABLE;
    else *flags &= static_cast<uint8_t>(~ACQUISITION_AVAILABLE);
}

inline bool available(uint8_t flags) { return (flags & ACQUISITION_AVAILABLE) != 0; }

inline bool included(uint8_t flags, uint8_t category, bool installable_only,
                     bool search_active) {
    if (installable_only && !(flags & ACQUISITION_AVAILABLE)) return false;
    if (search_active && !(flags & SEARCH_MATCH)) return false;
    return category == 0 || (flags & CATEGORY_MASK) == category;
}

}  // namespace hub_browse_index