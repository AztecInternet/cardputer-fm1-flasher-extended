#pragma once

#include <stdint.h>

namespace hub_cache_session {

template <typename Info>
class Session {
  public:
    void establish(const char *path, const Info &info, uint32_t storage_generation) {
        path_ = path;
        info_ = info;
        storage_generation_ = storage_generation;
    }

    void invalidate() {
        path_ = nullptr;
        info_ = Info{};
        storage_generation_ = 0;
    }

    bool get(uint32_t storage_generation, const char **path, Info *info) {
        if (!path_ || storage_generation != storage_generation_) {
            invalidate();
            return false;
        }
        if (path) *path = path_;
        if (info) *info = info_;
        return true;
    }

  private:
    const char *path_ = nullptr;
    Info info_{};
    uint32_t storage_generation_ = 0;
};

}  // namespace hub_cache_session