#include "firmware_dispatch.h"

#include <stdio.h>

namespace {

int passed;
int failed;

#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); return false; } } while (0)

bool fwsc_uses_generic_ota() {
    CHECK(firmware_dispatch::classify_path("/fm1/firmware/shrub.fwsc") ==
          firmware_dispatch::PATH_GENERIC_OTA);
    CHECK(firmware_dispatch::classify_path("/fm1/firmware/JAMESOS.FWSC") ==
          firmware_dispatch::PATH_GENERIC_OTA);
    return true;
}

bool bin_preserves_raw_flash_path() {
    CHECK(firmware_dispatch::classify_path("/fm1/firmware/recovery.bin") ==
          firmware_dispatch::PATH_RAW_BIN);
    CHECK(firmware_dispatch::classify_path("/fm1/firmware/RECOVERY.BIN") ==
          firmware_dispatch::PATH_RAW_BIN);
    return true;
}

bool unsupported_paths_fail_closed() {
    CHECK(firmware_dispatch::classify_path(nullptr) == firmware_dispatch::PATH_UNSUPPORTED);
    CHECK(firmware_dispatch::classify_path("") == firmware_dispatch::PATH_UNSUPPORTED);
    CHECK(firmware_dispatch::classify_path("firmware.fwsc.tmp") == firmware_dispatch::PATH_UNSUPPORTED);
    CHECK(firmware_dispatch::classify_path("firmware.ufw") == firmware_dispatch::PATH_UNSUPPORTED);
    return true;
}

void run(const char *name, bool (*test)()) {
    if (test()) {
        ++passed;
        printf("PASS %s\n", name);
    } else {
        ++failed;
        printf("FAIL %s\n", name);
    }
}

}  // namespace

int main() {
    run("FWSC uses generic OTA", fwsc_uses_generic_ota);
    run("BIN preserves raw flash path", bin_preserves_raw_flash_path);
    run("unsupported paths fail closed", unsupported_paths_fail_closed);
    printf("%d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}