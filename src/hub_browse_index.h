#pragma once

#include <stdint.h>

namespace hub_browse_index {

static constexpr uint8_t CATEGORY_MASK = 0x07;
static constexpr uint8_t ACQUISITION_AVAILABLE = 0x08;
static constexpr uint8_t SEARCH_MATCH = 0x10;
static constexpr uint8_t ON_SD = 0x20;  // Filename and size candidate, not a verified hash.
static constexpr uint8_t FAVOURITE = 0x40;

inline void set_favourite(uint8_t *flags, bool value) {
    if (value) *flags |= FAVOURITE;
    else *flags &= static_cast<uint8_t>(~FAVOURITE);
}
inline bool favourite(uint8_t flags) { return (flags & FAVOURITE) != 0; }

inline uint8_t base_flags(uint8_t category, bool direct, bool local = false) {
    return static_cast<uint8_t>((category & CATEGORY_MASK) |
                                ((direct || local) ? ACQUISITION_AVAILABLE : 0) |
                                (local ? ON_SD : 0) | SEARCH_MATCH);
}

inline void set_search_match(uint8_t *flags, bool matches) {
    if (!flags) return;
    if (matches) *flags |= SEARCH_MATCH;
    else *flags &= static_cast<uint8_t>(~SEARCH_MATCH);
}

inline void set_available(uint8_t *flags, bool available) {
    if (!flags) return;
    if (available) *flags |= ACQUISITION_AVAILABLE;
    else *flags &= static_cast<uint8_t>(~(ACQUISITION_AVAILABLE | ON_SD));
}

inline void set_acquisition(uint8_t *flags, bool direct, bool local) {
    if (!flags) return;
    set_available(flags, direct || local);
    if (local) *flags |= ON_SD;
    else *flags &= static_cast<uint8_t>(~ON_SD);
}

inline bool available(uint8_t flags) { return (flags & ACQUISITION_AVAILABLE) != 0; }
inline bool on_sd(uint8_t flags) { return (flags & ON_SD) != 0; }

inline bool included(uint8_t flags, uint8_t category, bool installable_only,
                     bool search_active, bool favourites_only = false) {
    if (favourites_only && !favourite(flags)) return false;
    if (installable_only && !(flags & ACQUISITION_AVAILABLE)) return false;
    if (search_active && !(flags & SEARCH_MATCH)) return false;
    return category == 0 || (flags & CATEGORY_MASK) == category;
}

}  // namespace hub_browse_index