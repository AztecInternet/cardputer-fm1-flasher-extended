#pragma once

#include <stdint.h>

#include "battery_policy.h"

namespace battery_monitor {

static constexpr uint32_t REFRESH_INTERVAL_MS = 5000;

// Polls the installed M5Unified power API at a bounded interval. Returns true
// only when the presentation-relevant reading changed.
bool refresh(uint32_t now_ms, bool force = false);
const battery_policy::Reading &current();
bool active_write_warning(uint32_t now_ms);

}  // namespace battery_monitor