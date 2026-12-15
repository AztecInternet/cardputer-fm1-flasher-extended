#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "hub_catalog.h"
#include "hub_security.h"
#include "hub_release.h"
#include "hub_origin.h"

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

inline bool has_release_tag(const hub_catalog::HubMetadata &metadata) {
    return (!(metadata.flags & hub_catalog::META_ASSET_PRESENT) || has_asset_metadata(metadata)) &&
           (metadata.flags & hub_catalog::META_REPO_PRESENT) &&
           (metadata.flags & hub_catalog::META_TAG_PRESENT) &&
           metadata.repo_offset != hub_catalog::NO_STRING &&
           metadata.tag_offset != hub_catalog::NO_STRING;
}

inline bool has_tag_metadata(const hub_catalog::HubMetadata &metadata) {
    return !(metadata.flags & hub_catalog::META_ASSET_PRESENT) && has_release_tag(metadata);
}

inline bool needs_repository(const hub_catalog::HubEntry &entry,
                             const hub_catalog::HubMetadata &metadata) {
    return has_asset_metadata(metadata) || has_tag_metadata(metadata) ||
           ((metadata.flags & hub_catalog::META_REPO_PRESENT) &&
            metadata.repo_offset != hub_catalog::NO_STRING && entry.size &&
            hub_catalog::valid_sha256(entry.sha256));
}

inline const hub_origin::Route *creator_route(const hub_catalog::HubEntry &entry,
                                             const hub_catalog::HubMetadata &metadata,
                                             const char *repository) {
    // A known creator path is also a fallback for a valid asset or tag.
    // Never reinterpret malformed asset metadata.
    if (((metadata.flags & hub_catalog::META_ASSET_PRESENT) && !has_asset_metadata(metadata)) ||
        !(metadata.flags & hub_catalog::META_REPO_PRESENT) ||
        metadata.repo_offset == hub_catalog::NO_STRING) return nullptr;
    return hub_origin::find(entry, repository);
}

inline bool direct_download(const hub_catalog::HubEntry &entry,
                            const hub_catalog::HubMetadata &metadata,
                            const char *repository, const char *tag = "") {
    char filename[88];
    if (!hub_security::safe_firmware_filename(entry.pkg, filename, sizeof filename)) return false;
    if (has_asset_metadata(metadata))
        return hub_security::acquisition_decision(false, repository, true, true, metadata.asset_id) ==
               hub_security::ACQUIRE_GITHUB;
    if (creator_route(entry, metadata, repository)) return true;
    char url[256];
    return has_tag_metadata(metadata) && entry.size && hub_catalog::valid_sha256(entry.sha256) &&
           hub_release::api_url(repository, tag, url, sizeof url);
}

// A temporary size prefilter for the SD library. A missing bit skips a filename
// probe; a matching bit is only a hint and always needs an exact path/size check.
// Using sizes avoids FAT case/filename alias issues. Collisions are harmless.
class LocalSizeFilter {
  public:
    void add(uint64_t size) {
        if (!size || size > UINT32_MAX) return;
        const uint16_t bit = bucket(static_cast<uint32_t>(size));
        bits_[bit / 8] |= static_cast<uint8_t>(1u << (bit % 8));
    }
    bool may_contain(uint32_t size) const {
        const uint16_t bit = bucket(size);
        return size && (bits_[bit / 8] & (1u << (bit % 8)));
    }

  private:
    static uint16_t bucket(uint32_t size) {
        return static_cast<uint16_t>(((size ^ (size >> 16)) * 0x9E3779B1u) >> 22);
    }
    uint8_t bits_[128]{};
};

inline bool local_size_matches(const hub_catalog::HubEntry &entry, uint64_t size,
                               bool is_directory) {
    return !is_directory && entry.size && size == entry.size;
}

// A bounded window on the validated string pool. Most consecutive repository
// offsets are in the same or next window. Restore the record cursor on refills.
// Overlong repository names are informational; an actual short read is an error.
template <size_t WindowBytes = 256>
class RepositoryWindow {
    static_assert(WindowBytes > 0 && WindowBytes <= 1024, "Bounded repository read window");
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
    uint8_t bytes_[WindowBytes]{};
    uint32_t start_ = 0;
    uint32_t length_ = 0;
};

}  // namespace hub_availability
