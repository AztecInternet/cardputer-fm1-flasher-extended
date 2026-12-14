#pragma once

#include <algorithm>
#include <new>
#include <stdint.h>
#include <string.h>

#include "hub_catalog.h"

namespace hub_sort {

enum Mode : uint8_t {
    RECENTLY_UPDATED = 0,
    MOST_INSTALLED,
    TRENDING,
    NEW_TO_HUB,
    ALPHABETICAL,
    MODE_COUNT,
};

inline Mode preference(uint8_t value) {
    return value < MODE_COUNT ? static_cast<Mode>(value) : RECENTLY_UPDATED;
}

// The upper bit distinguishes a known zero from an absent value. Keep
// the complete uint32_t count/timestamp, including its maximum value.
inline uint64_t numeric_key(Mode mode, const hub_catalog::HubMetadata &metadata) {
    uint32_t value = 0;
    uint16_t flag = 0;
    switch (mode) {
        case RECENTLY_UPDATED: value = metadata.published_utc; flag = hub_catalog::META_PUBLISHED_PRESENT; break;
        case MOST_INSTALLED: value = metadata.installs; flag = hub_catalog::META_INSTALLS_PRESENT; break;
        case TRENDING: value = metadata.installs7; flag = hub_catalog::META_INSTALLS7_PRESENT; break;
        case NEW_TO_HUB: value = metadata.added_days; flag = hub_catalog::META_ADDED_PRESENT; break;
        default: return 0;
    }
    return (metadata.flags & flag) ? (uint64_t{1} << 32) | value : 0;
}

struct NameKey {
    char text[sizeof(hub_catalog::HubEntry::name)];
};

inline void name_key(const hub_catalog::HubEntry &entry, NameKey *key) {
    size_t start = 0;
    // Display normalization can replace an initial non-ASCII character with
    // spaces. Ignore leading spaces without changing the stored display name.
    while (start < sizeof entry.name && entry.name[start] == ' ') ++start;
    size_t out = 0;
    while (start < sizeof entry.name && entry.name[start] && out + 1 < sizeof key->text) {
        char c = entry.name[start++];
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        key->text[out++] = c;
    }
    key->text[out] = 0;
}

enum BuildResult : uint8_t { BUILT, NO_MEMORY, READ_FAILED };

// One order for the whole catalogue, shared by every filtered/category view.
// Scratch keys live only for the duration of a sort and never during TLS.
class Order {
  public:
    void invalidate() { valid_ = false; }
    bool valid(Mode mode, uint16_t count) const {
        return valid_ && mode_ == mode && count_ == count;
    }
    uint16_t at(uint16_t position) const { return indices_[position]; }

    // Reader supplies each record in raw-index order. Do not modify an
    // existing order unless all keys were successfully collected.
    template <typename Reader>
    BuildResult build(Mode mode, uint16_t count, Reader read) {
        if (mode >= MODE_COUNT || count > hub_catalog::MAX_ENTRIES) return READ_FAILED;
        if (count != 0) {
            if (mode == ALPHABETICAL) {
                const BuildResult result = build_keys<NameKey>(count, read,
                    [](const hub_catalog::HubRecord &record, NameKey *key) { name_key(record.entry, key); },
                    [](const NameKey &a, const NameKey &b) { return strcmp(a.text, b.text); });
                if (result != BUILT) return result;
            } else {
                const BuildResult result = build_keys<uint64_t>(count, read,
                    [mode](const hub_catalog::HubRecord &record, uint64_t *key) { *key = numeric_key(mode, record.metadata); },
                    [](uint64_t a, uint64_t b) { return a > b ? -1 : a < b ? 1 : 0; });
                if (result != BUILT) return result;
            }
        }
        mode_ = mode;
        count_ = count;
        valid_ = true;
        return BUILT;
    }

  private:
    template <typename Key, typename Reader, typename MakeKey, typename Compare>
    BuildResult build_keys(uint16_t count, Reader read, MakeKey make_key, Compare compare) {
        Key *keys = new (std::nothrow) Key[count];
        if (!keys) return NO_MEMORY;
        for (uint16_t i = 0; i < count; ++i) {
            hub_catalog::HubRecord record{};
            if (!read(i, &record)) {
                delete[] keys;
                return READ_FAILED;
            }
            make_key(record, &keys[i]);
        }
        for (uint16_t i = 0; i < count; ++i) indices_[i] = i;
        std::sort(indices_, indices_ + count, [&](uint16_t a, uint16_t b) {
            const int result = compare(keys[a], keys[b]);
            return result < 0 || (result == 0 && a < b);
        });
        delete[] keys;
        return BUILT;
    }

    uint16_t indices_[hub_catalog::MAX_ENTRIES];
    uint16_t count_ = 0;
    Mode mode_ = RECENTLY_UPDATED;
    bool valid_ = false;
};

static_assert(sizeof(NameKey) == 32, "Sort name key must stay bounded");
static_assert(sizeof(Order) <= 2056, "Sort order must stay bounded");

}  // namespace hub_sort
