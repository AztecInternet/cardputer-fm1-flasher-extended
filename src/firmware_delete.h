#pragma once

#include <ctype.h>
#include <stdint.h>
#include <string.h>

#include "contextual_ui.h"
#include "sd_readonly_core.h"

namespace firmware_delete {

// Only individual FWSC packages in the existing non-recursive SD library roots.
// Never accept a directory, backup, temporary file, or arbitrary path.
inline const char *filename(const char *path) {
    if (!path || path[0] != '/' || strlen(path) >= sdreadonly::MAX_CATALOG_PATH) return nullptr;
    const char *name = strrchr(path, '/') + 1;
    const size_t prefix = static_cast<size_t>(name - path);
    if (!(prefix == 1 || (prefix == 5 && strncmp(path, "/fm1/", 5) == 0) ||
          (prefix == 14 && strncmp(path, "/fm1/firmware/", 14) == 0))) return nullptr;
    const size_t length = strlen(name);
    if (length <= 5 || length >= sdreadonly::MAX_CATALOG_NAME || name[0] == '.') return nullptr;
    for (const unsigned char *p = reinterpret_cast<const unsigned char *>(name); *p; ++p) {
        if (*p < 0x20 || *p == 0x7f || *p == '\\' || *p == ':' || *p == '*' ||
            *p == '?' || *p == '"' || *p == '<' || *p == '>' || *p == '|') return nullptr;
    }
    const char *extension = name + length - 5;
    const char *suffix = ".fwsc";
    for (size_t i = 0; i < 5; ++i)
        if (tolower(static_cast<unsigned char>(extension[i])) != suffix[i]) return nullptr;
    return name;
}

inline contextual_ui::Actions confirmation_actions(bool name_visible) {
    return {"CANCEL", nullptr, name_visible ? "DELETE" : nullptr};
}

enum Decision : uint8_t { WAIT, CANCEL, REMOVE };
inline Decision decision(contextual_ui::Input input, bool name_visible) {
    if (input == contextual_ui::INPUT_BACK || input == contextual_ui::INPUT_ACTION_LEFT) return CANCEL;
    return input == contextual_ui::INPUT_ACTION_RIGHT && name_visible ? REMOVE : WAIT;
}

enum Result : uint8_t { CANCELLED, DELETED, FAILED };

// The adapter opens read-only, checks a regular file and closes before remove.
// Recheck the selected size and mount generation after explicit confirmation.
template <typename Storage>
bool remove_selected(Storage &storage, const char *path, uint32_t size, uint32_t generation) {
    if (!filename(path) || storage.generation() != generation || !storage.matches(path, size) ||
        storage.generation() != generation) return false;
    return storage.remove(path);
}

#ifdef ARDUINO
bool available(const char *path, uint32_t size);
Result confirm(const char *path, uint32_t size, uint32_t generation);
#endif

}  // namespace firmware_delete
