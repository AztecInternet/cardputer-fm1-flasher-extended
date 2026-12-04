#pragma once

#include <ctype.h>
#include <stddef.h>
#include <string.h>

namespace firmware_dispatch {

enum PathKind : unsigned char {
    PATH_UNSUPPORTED = 0,
    PATH_GENERIC_OTA,
    PATH_RAW_BIN,
};

inline bool ends_with_ci(const char *path, const char *extension) {
    if (!path || !extension) return false;
    const size_t path_length = strlen(path);
    const size_t extension_length = strlen(extension);
    if (path_length < extension_length) return false;
    const char *suffix = path + path_length - extension_length;
    for (size_t i = 0; i < extension_length; ++i) {
        if (tolower(static_cast<unsigned char>(suffix[i])) !=
            tolower(static_cast<unsigned char>(extension[i]))) return false;
    }
    return true;
}

inline PathKind classify_path(const char *path) {
    if (ends_with_ci(path, ".fwsc")) return PATH_GENERIC_OTA;
    if (ends_with_ci(path, ".bin")) return PATH_RAW_BIN;
    return PATH_UNSUPPORTED;
}

}  // namespace firmware_dispatch