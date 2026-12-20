#pragma once

#include <stdint.h>
#include <string.h>

#include "sd_readonly_core.h"

namespace firmware_favourites {

static constexpr uint8_t MAX_FAVOURITES = 32;
static constexpr uint32_t RECORD_MAGIC = 0x31564146;  // FAV1
// Retain the r25 NVS record layout exactly; old favourites already contain hashes.
struct Record {
    uint32_t magic = 0;
    uint32_t size = 0;
    char path[sdreadonly::MAX_CATALOG_PATH] = {};
    uint8_t sha256[32] = {};
};

enum ReadResult : uint8_t { MISSING, PRESENT, READ_ERROR };
enum Result : uint8_t { SAVED, REMOVED, FULL, FAILED };

inline int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

inline bool parse_digest(const char *hex, uint8_t (&digest)[32]) {
    if (!hex || strlen(hex) != 64) return false;
    for (uint8_t i = 0; i < 32; ++i) {
        const int hi = hex_digit(hex[i * 2]), lo = hex_digit(hex[i * 2 + 1]);
        if (hi < 0 || lo < 0) return false;
        digest[i] = static_cast<uint8_t>((hi << 4) | lo);
    }
    return true;
}

// Cheap Hub candidate bucket. Equal SHA-256 strings (including hex case)
// must share a bucket; collisions always require the full digest comparison.
inline uint8_t candidate_bucket(const char *hex) {
    if (!hex || !hex[0] || !hex[1]) return 0;
    const int hi = hex_digit(hex[0]), lo = hex_digit(hex[1]);
    return hi < 0 || lo < 0 ? 0 : static_cast<uint8_t>((hi << 4) | lo);
}

class Store {
public:
    template <typename Backend>
    bool load(Backend &backend) {
        ready_ = false;
        for (uint8_t i = 0; i < MAX_FAVOURITES; ++i) {
            keys_[i] = Key{};
            Record record;
            const ReadResult result = backend.read(i, &record);
            if (result == MISSING) continue;
            if (result != PRESENT || !valid(record)) return false;
            keys_[i].size = record.size;
            memcpy(keys_[i].digest, record.sha256, sizeof record.sha256);
        }
        ready_ = true;
        return true;
    }

    bool ready() const { return ready_; }

    bool may_match_size(uint32_t size) const {
        if (!ready_ || !size) return false;
        for (const auto &key : keys_) if (key.size == size) return true;
        return false;
    }

    bool has(uint32_t size, const uint8_t *digest) const {
        if (!may_match_size(size) || !digest) return false;
        for (const auto &key : keys_)
            if (key.size == size && memcmp(key.digest, digest, 32) == 0) return true;
        return false;
    }

    bool has_hex(uint32_t size, const char *hex) const {
        uint8_t digest[32];
        return may_match_size(size) && parse_digest(hex, digest) && has(size, digest);
    }

    template <typename Backend>
    Result add(Backend &backend, uint32_t size, const uint8_t *digest, const char *path = nullptr) {
        if (!ready_ || !size || !digest) return FAILED;
        if (has(size, digest)) return SAVED;
        Record record;
        record.magic = RECORD_MAGIC;
        record.size = size;
        if (path) {
            if (strlen(path) >= sizeof record.path) return FAILED;
            memcpy(record.path, path, strlen(path) + 1);
        }
        memcpy(record.sha256, digest, sizeof record.sha256);
        if (!valid(record)) return FAILED;
        for (uint8_t i = 0; i < MAX_FAVOURITES; ++i) {
            if (keys_[i].size) continue;
            if (!backend.write(i, record)) return FAILED;
            keys_[i].size = size;
            memcpy(keys_[i].digest, digest, 32);
            return SAVED;
        }
        return FULL;
    }

    template <typename Backend>
    Result remove(Backend &backend, uint32_t size, const uint8_t *digest) {
        if (!has(size, digest)) return FAILED;
        // r25 could save the same bytes under several filenames. Remove every
        // matching legacy record; successful writes update the in-memory keys.
        for (uint8_t i = 0; i < MAX_FAVOURITES; ++i) {
            if (keys_[i].size != size || memcmp(keys_[i].digest, digest, 32) != 0) continue;
            if (!backend.erase(i)) return FAILED;
            keys_[i] = Key{};
        }
        return REMOVED;
    }

private:
    struct Key { uint32_t size = 0; uint8_t digest[32] = {}; };
    static bool valid(const Record &record) {
        return record.magic == RECORD_MAGIC && record.size &&
               (!record.path[0] || record.path[0] == '/') &&
               memchr(record.path, 0, sizeof record.path);
    }

    bool ready_ = false;
    Key keys_[MAX_FAVOURITES] = {};
};

static_assert(sizeof(Store) <= 1200, "Bounded shared favourite index");

}  // namespace firmware_favourites
