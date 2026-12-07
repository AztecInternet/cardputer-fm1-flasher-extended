#include "installation_log_sd.h"

#include <SD.h>
#include <stdio.h>
#include <string.h>

#include "sdcard.h"

namespace installation_log_sd {
namespace {

class SdStorage : public installation_log::Storage {
public:
    bool create(const char *path, const char *text) override {
        if (!path || !text || SD.exists(path)) return false;
        File file = SD.open(path, FILE_WRITE);
        if (!file) return false;
        const size_t length = strlen(text);
        const bool ok = file.write(reinterpret_cast<const uint8_t *>(text), length) == length;
        file.close();
        return ok;
    }

    bool append(const char *path, const char *text) override {
        if (!path || !text) return false;
        File file = SD.open(path, FILE_APPEND);
        if (!file) return false;
        const size_t length = strlen(text);
        const bool ok = file.write(reinterpret_cast<const uint8_t *>(text), length) == length;
        file.close();
        return ok;
    }
};

SdStorage storage;

void insert_entry(Catalog *catalog, const Entry &entry) {
    if (!catalog) return;
    uint8_t at = 0;
    while (at < catalog->count && catalog->entries[at].identifier > entry.identifier) ++at;
    if (at < catalog->count && catalog->entries[at].identifier == entry.identifier) return;
    if (catalog->count < MAX_ENTRIES) ++catalog->count;
    if (at >= MAX_ENTRIES) return;
    for (uint8_t move = catalog->count - 1; move > at; --move)
        catalog->entries[move] = catalog->entries[move - 1];
    catalog->entries[at] = entry;
}

bool scan_directory(Catalog *catalog, uint32_t *maximum) {
    if (catalog) *catalog = Catalog{};
    if (maximum) *maximum = 0;
    File directory = SD.open(DIRECTORY, FILE_READ);
    if (!directory || !directory.isDirectory()) {
        if (directory) directory.close();
        return false;
    }
    for (;;) {
        File file = directory.openNextFile(FILE_READ);
        if (!file) break;
        uint32_t identifier = 0;
        const char *name = file.name();
        const char *base = name ? strrchr(name, '/') : nullptr;
        base = base ? base + 1 : name;
        if (!file.isDirectory() && installation_log::parse_filename(base, &identifier)) {
            if (maximum && identifier > *maximum) *maximum = identifier;
            if (catalog) {
                Entry entry;
                entry.identifier = identifier;
                entry.size = static_cast<uint32_t>(file.size());
                snprintf(entry.name, sizeof entry.name, "%s", base);
                snprintf(entry.path, sizeof entry.path, "%s/%s", DIRECTORY, base);
                insert_entry(catalog, entry);
            }
        }
        file.close();
    }
    directory.close();
    return true;
}

void apply_retention() {
    for (;;) {
        File directory = SD.open(DIRECTORY, FILE_READ);
        if (!directory || !directory.isDirectory()) {
            if (directory) directory.close();
            return;
        }
        uint16_t count = 0;
        uint32_t oldest = UINT32_MAX;
        char oldest_path[installation_log::MAX_PATH] = {};
        for (;;) {
            File file = directory.openNextFile(FILE_READ);
            if (!file) break;
            uint32_t identifier = 0;
            const char *name = file.name();
            const char *base = name ? strrchr(name, '/') : nullptr;
            base = base ? base + 1 : name;
            if (!file.isDirectory() && installation_log::parse_filename(base, &identifier)) {
                ++count;
                if (identifier < oldest) {
                    oldest = identifier;
                    snprintf(oldest_path, sizeof oldest_path, "%s/%s", DIRECTORY, base);
                }
            }
            file.close();
        }
        directory.close();
        if (count <= installation_log::RETAINED_ATTEMPTS || !oldest_path[0]) return;
        if (!SD.remove(oldest_path)) return;
    }
}

}  // namespace

bool scan(Catalog *catalog) {
    if (!catalog || !sd_ready()) return false;
    if (!SD.exists(DIRECTORY) && !SD.mkdir(DIRECTORY)) return false;
    return scan_directory(catalog, nullptr);
}

bool begin_attempt(installation_log::Recorder *recorder, uint32_t started_ms,
                   const installation_log::Metadata &metadata) {
    if (!recorder || !sd_ready()) return false;
    if (!SD.exists(DIRECTORY) && !SD.mkdir(DIRECTORY)) return false;
    uint32_t maximum = 0;
    if (!scan_directory(nullptr, &maximum) || maximum == UINT32_MAX) return false;
    const uint32_t identifier = maximum + 1;
    char filename[installation_log::MAX_FILENAME];
    char path[installation_log::MAX_PATH];
    if (!installation_log::format_filename(identifier, filename, sizeof filename)) return false;
    snprintf(path, sizeof path, "%s/%s", DIRECTORY, filename);
    const bool opened = recorder->begin(&storage, path, identifier, started_ms, metadata);
    if (opened) apply_retention();
    return opened;
}

}  // namespace installation_log_sd