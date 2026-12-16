// Which mode runs, across a restart of the Cardputer: the USB host can only be
// let go of by restarting, so "try again" after a connection restarts into
// the step it came from.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace modes {

enum Mode : uint32_t { GUIDED = 1, ADVANCED = 2, GUIDED_SWITCH_ON = 3, FIRMWARE_HUB = 4,
                       SD_FIRMWARE_RETRY = 5 };

static constexpr size_t RETRY_PATH_CAPACITY = 128;
struct BootRequest {
    Mode mode = GUIDED;
    char retry_path[RETRY_PATH_CAPACITY] = {};
};

// Only an explicit, valid software restart can request a non-default mode.
constexpr Mode requested_mode(bool software_restart, bool valid_magic, uint32_t stored) {
    return software_restart && valid_magic &&
           (stored == GUIDED || stored == ADVANCED || stored == GUIDED_SWITCH_ON ||
            stored == FIRMWARE_HUB || stored == SD_FIRMWARE_RETRY) ? static_cast<Mode>(stored) : GUIDED;
}

// Only a Hub-origin connection timeout before installation redirects to SD.
constexpr Mode installation_return_mode(Mode original, bool connection_timeout) {
    return original == FIRMWARE_HUB && connection_timeout ? SD_FIRMWARE_RETRY : original;
}

// The path is a browsing hint only. Reject an unterminated or oversized hint.
inline bool set_retry_path(BootRequest &request, const char *path) {
    request.retry_path[0] = 0;
    if (request.mode != SD_FIRMWARE_RETRY || !path) return false;
    size_t length = 0;
    while (length < RETRY_PATH_CAPACITY && path[length]) ++length;
    if (!length || length == RETRY_PATH_CAPACITY) return false;
    memcpy(request.retry_path, path, length + 1);
    return true;
}

inline BootRequest decode_boot_request(bool software_restart, bool valid_magic,
                                      uint32_t stored, const char *path) {
    BootRequest request;
    request.mode = requested_mode(software_restart, valid_magic, stored);
    set_retry_path(request, path);
    return request;
}

[[noreturn]] void restart_into(Mode m, const char *retry_path = nullptr);
// One-shot request; GUIDED with no path after a power-on.
BootRequest at_boot();

}  // namespace modes
