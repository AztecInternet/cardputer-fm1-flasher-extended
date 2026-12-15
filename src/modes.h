// Which mode runs, across a restart of the Cardputer: the USB host can only be
// let go of by restarting, so "try again" after a connection restarts into
// the step it came from.
#pragma once
#include <stdint.h>

namespace modes {

enum Mode : uint32_t { GUIDED = 1, ADVANCED = 2, GUIDED_SWITCH_ON = 3, FIRMWARE_HUB = 4 };

// Only an explicit, valid software restart can request a non-default mode.
constexpr Mode requested_mode(bool software_restart, bool valid_magic, uint32_t stored) {
    return software_restart && valid_magic &&
           (stored == GUIDED || stored == ADVANCED || stored == GUIDED_SWITCH_ON ||
            stored == FIRMWARE_HUB) ? static_cast<Mode>(stored) : GUIDED;
}

[[noreturn]] void restart_into(Mode m);
// What restart_into asked for; GUIDED after a power-on.
Mode at_boot();

}  // namespace modes
