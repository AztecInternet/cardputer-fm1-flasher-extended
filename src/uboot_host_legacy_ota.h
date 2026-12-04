// Internal bridge from the dormant legacy OTA hardware adapter to the existing
// single ESP-IDF USB host. This is intentionally not included by application UI.
#pragma once

#include <stdint.h>

#include "official_legacy_ota_transport.h"

namespace host {

using LegacyOtaCancel = bool (*)(void *context);
using LegacyOtaLog = void (*)(const char *fmt, ...);

official_legacy_ota_transport::Link &legacy_ota_midi_link(
    LegacyOtaCancel cancel, void *cancel_context, LegacyOtaLog log = nullptr);

}  // namespace host