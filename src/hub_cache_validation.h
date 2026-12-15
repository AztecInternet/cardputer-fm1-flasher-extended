#pragma once

#include <stddef.h>
#include <stdint.h>

namespace hub_cache_validation {

static constexpr size_t STRING_READ_BUFFER_SIZE = 256;

struct StringPoolSummary {
    bool has_nul = false;
    uint16_t final_nul = 0;
};

template <typename File>
bool scan_string_pool(File &file, uint32_t base, uint32_t size,
                      StringPoolSummary *summary,
                      void (*service)(void *) = nullptr, void *context = nullptr) {
    if (!summary) return false;
    *summary = StringPoolSummary{};
    if (!size) return true;
    if (!file.seek(base)) return false;
    uint8_t buffer[STRING_READ_BUFFER_SIZE];
    uint32_t consumed = 0;
    while (consumed < size) {
        const size_t wanted = size - consumed < sizeof buffer
                                  ? static_cast<size_t>(size - consumed)
                                  : sizeof buffer;
        if (file.read(buffer, wanted) != wanted) return false;
        for (size_t index = 0; index < wanted; ++index) {
            if (buffer[index] != 0) continue;
            summary->has_nul = true;
            summary->final_nul = static_cast<uint16_t>(consumed + index);
        }
        consumed += static_cast<uint32_t>(wanted);
        if (service) service(context);
    }
    return true;
}

inline bool valid_string_offset(uint16_t offset, uint16_t no_string,
                                uint32_t strings_size,
                                const StringPoolSummary &summary) {
    if (offset == no_string) return true;
    return offset < strings_size && summary.has_nul && offset <= summary.final_nul;
}

}  // namespace hub_cache_validation