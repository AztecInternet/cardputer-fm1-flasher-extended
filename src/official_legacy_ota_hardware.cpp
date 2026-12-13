#include "official_legacy_ota_hardware.h"

#ifndef FM1_ENABLE_PHYSICAL_OTA
#define FM1_ENABLE_PHYSICAL_OTA 0
#endif

#if FM1_ENABLE_PHYSICAL_OTA && !defined(ARDUINO_ARCH_ESP32)
#error "Physical FM-1 OTA may only be enabled for the Cardputer ESP32 build"
#endif

namespace official_legacy_ota_hardware {
namespace {

static constexpr bool HARDWARE_EXECUTION_ENABLED = FM1_ENABLE_PHYSICAL_OTA != 0;

}  // namespace

official_legacy_ota_transport::Result run_locked_usb_transport(
    official_legacy_ota::Session *session,
    const fm1_fwsc_package::Package &package,
    const official_legacy_ota::SessionConfig &config,
    const official_legacy_ota::Selection &selection,
    uint32_t device_timeout_ms, Cancel cancel, void *cancel_context,
    official_legacy_ota::ProgressCallback progress, void *progress_context,
    official_legacy_ota_transport::EventCallback events, void *event_context,
    official_legacy_ota_transport::ServiceCallback service, void *service_context);

bool enabled() { return HARDWARE_EXECUTION_ENABLED; }

official_legacy_ota_transport::Result run(
    official_legacy_ota::Session *session,
    const fm1_fwsc_package::Package &package,
    const official_legacy_ota::SessionConfig &config,
    const official_legacy_ota::Selection &selection,
    uint32_t device_timeout_ms, Cancel cancel, void *cancel_context,
    official_legacy_ota::ProgressCallback progress, void *progress_context,
    official_legacy_ota_transport::EventCallback events, void *event_context,
    official_legacy_ota_transport::ServiceCallback service, void *service_context) {
    if constexpr (!HARDWARE_EXECUTION_ENABLED) {
        (void)session;
        (void)package;
        (void)config;
        (void)selection;
        (void)device_timeout_ms;
        (void)cancel;
        (void)cancel_context;
        (void)progress;
        (void)progress_context;
        (void)events;
        (void)event_context;
        (void)service;
        (void)service_context;
        return official_legacy_ota_transport::RESULT_INVALID_ARGUMENT;
    } else {
        return run_locked_usb_transport(session, package, config, selection,
                                        device_timeout_ms, cancel, cancel_context,
                                        progress, progress_context, events, event_context,
                                        service, service_context);
    }
}

}  // namespace official_legacy_ota_hardware