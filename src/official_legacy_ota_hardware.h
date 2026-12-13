// Deliberately build-gated hardware entry point for the reference-compatible
// FM-1 OTA core.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "official_legacy_ota.h"
#include "official_legacy_ota_transport.h"

namespace official_legacy_ota_hardware {

using Cancel = bool (*)(void *context);

// True only in the Cardputer firmware environment that explicitly defines
// FM1_ENABLE_PHYSICAL_OTA=1. Native host tests leave it undefined and disabled.
bool enabled();

// The enabled Cardputer branch dispatches to the native ESP-IDF USB-MIDI link.
// Disabled builds return RESULT_INVALID_ARGUMENT without touching USB.
official_legacy_ota_transport::Result run(
    official_legacy_ota::Session *session,
    const fm1_fwsc_package::Package &package,
    const official_legacy_ota::SessionConfig &config,
    const official_legacy_ota::Selection &selection,
    uint32_t device_timeout_ms,
    Cancel cancel, void *cancel_context,
    official_legacy_ota::ProgressCallback progress = nullptr,
    void *progress_context = nullptr,
    official_legacy_ota_transport::EventCallback events = nullptr,
    void *event_context = nullptr,
    official_legacy_ota_transport::ServiceCallback service = nullptr,
    void *service_context = nullptr);

}  // namespace official_legacy_ota_hardware