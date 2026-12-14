#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "hub_catalog.h"
#include "hub_security.h"

namespace hub_availability {

static constexpr bool DEFAULT_INSTALLABLE_ONLY = true;

inline bool local_path(const hub_catalog::HubEntry &entry, char *path, size_t capacity) {
    char filename[88];
    if (!path || !capacity ||
        !hub_security::safe_firmware_filename(entry.pkg, filename, sizeof filename)) return false;
    const int length = snprintf(path, capacity, "/fm1/firmware/%s", filename);
    return length > 0 && static_cast<size_t>(length) < capacity;
}

inline bool has_asset_metadata(const hub_catalog::HubMetadata &metadata) {
    return (metadata.flags & hub_catalog::META_REPO_PRESENT) &&
           (metadata.flags & hub_catalog::META_ASSET_PRESENT) &&
           (metadata.flags & hub_catalog::META_ASSET_VALID) &&
           metadata.repo_offset != hub_catalog::NO_STRING && metadata.asset_id != 0;
}

inline bool direct_download(const hub_catalog::HubEntry &entry,
                            const hub_catalog::HubMetadata &metadata,
                            const char *repository) {
    char filename[88];
    return has_asset_metadata(metadata) &&
           hub_security::safe_firmware_filename(entry.pkg, filename, sizeof filename) &&
           hub_security::acquisition_decision(false, repository, true, true, metadata.asset_id) ==
               hub_security::ACQUIRE_GITHUB;
}

// A bounded window on the validated string pool. Most consecutive repository
// offsets are in the same or next window. Restore the record cursor on refills.
// Overlong repository names are informational; an actual short read is an error.
class RepositoryWindow {
  public:
    template <typename File>
    bool read(File &file, uint32_t base, uint32_t size, uint16_t offset,
              uint32_t resume, char (&output)[97]) {
        output[0] = 0;
        if (offset == hub_catalog::NO_STRING) return true;
        if (offset >= size) return false;
        for (size_t used = 0; used < sizeof output; ++used) {
            const uint32_t pos = static_cast<uint32_t>(offset) + used;
            if (pos >= size) { output[0] = 0; return false; }
            if (!length_ || pos < start_ || pos - start_ >= length_) {
                start_ = pos - pos % sizeof bytes_;
                const uint32_t remaining = size - start_;
                length_ = remaining < sizeof bytes_ ? remaining : sizeof bytes_;
                if (!file.seek(base + start_) || file.read(bytes_, length_) != length_ ||
                    !file.seek(resume)) {
                    length_ = 0;
                    output[0] = 0;
                    return false;
                }
            }
            const char byte = static_cast<char>(bytes_[pos - start_]);
            output[used] = byte;
            if (!byte) return true;
        }
        output[0] = 0;
        return true;
    }

  private:
    uint8_t bytes_[256]{};
    uint32_t start_ = 0;
    uint32_t length_ = 0;
};

}  // namespace hub_availability
