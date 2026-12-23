#pragma once

#include <stddef.h>
#include <stdint.h>

namespace diagnostic_log {

static constexpr char CURRENT_PATH[] = "/fm1/log.txt";
static constexpr char PREVIOUS_PATH[] = "/fm1/log.previous.txt";
static constexpr size_t MAX_BYTES = 2u * 1024u * 1024u;

// Storage must provide open_append, exists, remove_file and rename_file;
// its File supports the existing Arduino append interface. The caller
// already owns the mounted SD card. Do not remount or create directories.
// A failed rotation must not append past the limit or touch other files.
template <typename Storage>
bool append(Storage &storage, const char *text, size_t length,
            const char *rotation_header, size_t header_length) {
    if (!text || !length || length > MAX_BYTES ||
        header_length > MAX_BYTES - length || (header_length && !rotation_header))
        return false;

    auto file = storage.open_append(CURRENT_PATH);
    if (!file || file.isDirectory()) {
        if (file) file.close();
        return false;
    }
    if (file.size() <= MAX_BYTES - length) {
        const bool ok = file.write(reinterpret_cast<const uint8_t *>(text), length) == length;
        file.close();
        return ok;
    }
    file.close();

    // Close before rename. If removal or rename fails, the newest active
    // history remains in place and we skip only this diagnostic SD write.
    if (storage.exists(PREVIOUS_PATH) && !storage.remove_file(PREVIOUS_PATH)) return false;
    if (!storage.rename_file(CURRENT_PATH, PREVIOUS_PATH)) return false;

    // Power loss/failure here leaves the preceding history in the archive.
    // A later append will create the active file. Preserve an oversized
    // pre-rotation legacy log once; normal generated archives are bounded.
    auto fresh = storage.open_append(CURRENT_PATH);
    if (!fresh || fresh.isDirectory() || fresh.size() != 0) {
        if (fresh) fresh.close();
        return false;
    }
    const bool ok = (!header_length ||
        fresh.write(reinterpret_cast<const uint8_t *>(rotation_header), header_length) == header_length) &&
        fresh.write(reinterpret_cast<const uint8_t *>(text), length) == length;
    fresh.close();
    return ok;
}

// Best-effort SD logging. The console, USB serial and per-installation
// recorder continue independently even if this optional write fails.
bool append_record(const char *text, size_t length);

}  // namespace diagnostic_log
