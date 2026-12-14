#pragma once

namespace hub_cache_promotion {

template <typename Filesystem>
bool promote(Filesystem &filesystem, const char *temporary_path,
             const char *active_path, const char *backup_path) {
    if (!filesystem.valid_hub3(temporary_path)) return false;

    const bool active_valid = filesystem.valid(active_path);
    const bool backup_valid = filesystem.valid(backup_path);
    if (active_valid) {
        if (filesystem.exists(backup_path) && !filesystem.remove(backup_path)) return false;
        if (!filesystem.rename(active_path, backup_path)) return false;
    } else if (filesystem.exists(active_path) && !filesystem.remove(active_path)) {
        return false;
    } else if (!backup_valid && filesystem.exists(backup_path) &&
               !filesystem.remove(backup_path)) {
        return false;
    }

    if (!filesystem.rename(temporary_path, active_path)) {
        if ((active_valid || backup_valid) && !filesystem.exists(active_path))
            filesystem.rename(backup_path, active_path);
        return false;
    }
    if (!filesystem.valid(active_path)) {
        filesystem.remove(active_path);
        if (active_valid || backup_valid) filesystem.rename(backup_path, active_path);
        return false;
    }
    if (active_valid || backup_valid) filesystem.remove(backup_path);
    return true;
}

}  // namespace hub_cache_promotion