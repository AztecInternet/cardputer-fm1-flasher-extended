#pragma once

#include <stdint.h>
#include <string.h>

#include "sd_readonly_core.h"

namespace firmware_favourites {

static constexpr uint8_t MAX_FAVOURITES = 32;
static constexpr uint32_t RECORD_MAGIC = 0x31564146;  // FAV1
static_assert(MAX_FAVOURITES <= sdreadonly::MAX_CATALOG_ENTRIES,
              "All saved favourites must fit the filtered catalogue");

struct Record {
    uint32_t magic = 0;
    uint32_t size = 0;
    char path[sdreadonly::MAX_CATALOG_PATH] = {};
    uint8_t sha256[32] = {};
};

enum ReadResult : uint8_t { MISSING, PRESENT, READ_ERROR };
enum Result : uint8_t { SAVED, REMOVED, FULL, FAILED };

class Store {
public:
    template <typename Backend>
    bool load(Backend &backend) {
        ready_ = false;
        for (uint8_t i = 0; i < MAX_FAVOURITES; ++i) {
            records_[i] = Record{};
            const ReadResult result = backend.read(i, &records_[i]);
            if (result == MISSING) {
                records_[i] = Record{};
                continue;
            }
            if (result != PRESENT || !valid(records_[i])) return false;
            for (uint8_t j = 0; j < i; ++j)
                if (records_[j].magic && strcmp(records_[j].path, records_[i].path) == 0)
                    return false;
        }
        ready_ = true;
        return true;
    }

    bool ready() const { return ready_; }

    bool has(const sdreadonly::CatalogEntry &entry) const {
        const int index = find_path(entry.path);
        return index >= 0 && records_[index].size == entry.size &&
               entry.extension == sdreadonly::EXTENSION_FWSC;
    }

    static bool include(void *context, const sdreadonly::CatalogEntry &entry) {
        return context && static_cast<const Store *>(context)->has(entry);
    }

    template <typename Backend>
    Result add(Backend &backend, const sdreadonly::CatalogEntry &entry, const uint8_t *digest) {
        if (!ready_ || !digest || entry.extension != sdreadonly::EXTENSION_FWSC) return FAILED;
        Record record;
        record.magic = RECORD_MAGIC;
        record.size = entry.size;
        memcpy(record.path, entry.path, sizeof record.path);
        memcpy(record.sha256, digest, sizeof record.sha256);
        if (!valid(record)) return FAILED;
        int index = find_path(record.path);
        if (index < 0) {
            for (uint8_t i = 0; i < MAX_FAVOURITES; ++i) {
                if (!records_[i].magic) { index = i; break; }
            }
        }
        if (index < 0) return FULL;
        if (!backend.write(static_cast<uint8_t>(index), record)) return FAILED;
        records_[index] = record;
        return SAVED;
    }

    template <typename Backend>
    Result remove(Backend &backend, const sdreadonly::CatalogEntry &entry) {
        if (!has(entry)) return FAILED;
        const int index = find_path(entry.path);
        if (!backend.erase(static_cast<uint8_t>(index))) return FAILED;
        records_[index] = Record{};
        return REMOVED;
    }

private:
    static bool valid(const Record &record) {
        return record.magic == RECORD_MAGIC && record.size && record.path[0] == '/' &&
               memchr(record.path, 0, sizeof record.path);
    }

    int find_path(const char *path) const {
        if (!ready_ || !path || !path[0]) return -1;
        for (uint8_t i = 0; i < MAX_FAVOURITES; ++i)
            if (records_[i].magic && strcmp(records_[i].path, path) == 0) return i;
        return -1;
    }

    bool ready_ = false;
    Record records_[MAX_FAVOURITES] = {};
};

}  // namespace firmware_favourites
