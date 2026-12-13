#include "official_legacy_ota_hardware.h"

#include "uboot_host.h"
#include "uboot_host_legacy_ota.h"

namespace official_legacy_ota_hardware {

// Complete native execution body behind the public compile-time build gate.
official_legacy_ota_transport::Result run_locked_usb_transport(
    official_legacy_ota::Session *session,
    const fm1_fwsc_package::Package &package,
    const official_legacy_ota::SessionConfig &config,
    const official_legacy_ota::Selection &selection,
    uint32_t device_timeout_ms,
    Cancel cancel, void *cancel_context,
    official_legacy_ota::ProgressCallback progress, void *progress_context,
    official_legacy_ota_transport::EventCallback events, void *event_context,
    official_legacy_ota_transport::ServiceCallback service, void *service_context) {
    if (!enabled()) return official_legacy_ota_transport::RESULT_INVALID_ARGUMENT;

    official_legacy_ota_transport::Link &link =
        host::legacy_ota_midi_link(cancel, cancel_context);
    official_legacy_ota_transport::Adapter adapter(link);
    official_legacy_ota_transport::Result result =
        adapter.start(session, package, config, selection, device_timeout_ms,
                      progress, progress_context, events, event_context,
                      service, service_context);
    adapter.close();
    host::suspend();
    return result;
}

}  // namespace official_legacy_ota_hardware