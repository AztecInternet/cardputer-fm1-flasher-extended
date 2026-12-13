#include <stdio.h>

#include "official_legacy_ota_hardware.h"

namespace {

bool dispatched;

}  // namespace

namespace official_legacy_ota_hardware {

official_legacy_ota_transport::Result run_locked_usb_transport(
    official_legacy_ota::Session *, const fm1_fwsc_package::Package &,
    const official_legacy_ota::SessionConfig &,
    const official_legacy_ota::Selection &, uint32_t, Cancel, void *,
    official_legacy_ota::ProgressCallback, void *,
    official_legacy_ota_transport::EventCallback, void *,
    official_legacy_ota_transport::ServiceCallback, void *) {
    dispatched = true;
    return official_legacy_ota_transport::RESULT_COMPLETE;
}

}  // namespace official_legacy_ota_hardware

int main() {
    fm1_fwsc_package::Package package;
    official_legacy_ota::SessionConfig config;
    official_legacy_ota::Selection selection;
    if (!official_legacy_ota_hardware::enabled()) {
        fprintf(stderr, "enabled Cardputer build did not report physical OTA enabled\n");
        return 1;
    }
    const official_legacy_ota_transport::Result result =
        official_legacy_ota_hardware::run(nullptr, package, config, selection, 1,
                                          nullptr, nullptr);
    if (!dispatched || result != official_legacy_ota_transport::RESULT_COMPLETE) {
        fprintf(stderr, "enabled Cardputer build did not dispatch to native runner\n");
        return 1;
    }
    printf("PASS enabled Cardputer physical OTA dispatch\n");
    return 0;
}