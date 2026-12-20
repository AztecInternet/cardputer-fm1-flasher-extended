#pragma once

#include <stdint.h>
#include <string.h>

#include "sd_readonly_core.h"

namespace firmware_favourites {

// Browsing hints only, scoped to a single SD browser and mount generation.
// The installer never uses this cache. Explicit favourite changes rehash the
// selected file. Deletion/remount/browser exit discard cached matches.
class DigestCache {
public:
    static constexpr uint16_t CAPACITY = sdreadonly::MAX_CATALOG_ENTRIES;

    void clear(uint32_t generation) {
        generation_ = generation;
        count_ = 0;
    }

    bool get(uint32_t generation, const sdreadonly::CatalogEntry &entry, uint8_t *digest) const {
        if (generation != generation_ || !digest) return false;
        for (uint16_t i = 0; i < count_; ++i) {
            if (entries_[i].size == entry.size && strcmp(entries_[i].path, entry.path) == 0) {
                memcpy(digest, entries_[i].digest, 32);
                return true;
            }
        }
        return false;
    }

    void forget(const sdreadonly::CatalogEntry &entry) {
        for (uint16_t i = 0; i < count_; ++i) {
            if (strcmp(entries_[i].path, entry.path) == 0) {
                entries_[i] = entries_[--count_];
                return;
            }
        }
    }

    void put(uint32_t generation, const sdreadonly::CatalogEntry &entry, const uint8_t *digest) {
        if (!digest || !entry.size) return;
        if (generation != generation_) clear(generation);
        forget(entry);
        // Keep existing entries when scanning a directory larger than the
        // browsing limit: overflow still gets hashed, never incorrectly matched.
        if (count_ >= CAPACITY) return;
        auto &slot = entries_[count_++];
        slot.size = entry.size;
        memcpy(slot.path, entry.path, sizeof slot.path);
        memcpy(slot.digest, digest, sizeof slot.digest);
    }

private:
    struct Entry {
        uint32_t size = 0;
        char path[sdreadonly::MAX_CATALOG_PATH] = {};
        uint8_t digest[32] = {};
    };
    uint32_t generation_ = 0;
    uint16_t count_ = 0;
    Entry entries_[CAPACITY] = {};
};
static_assert(sizeof(DigestCache) <= 8000, "Bounded optional SD browser digest cache");

}  // namespace firmware_favourites
