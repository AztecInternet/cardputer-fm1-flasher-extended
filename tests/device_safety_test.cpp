#include "engine_identity.h"
#include "writer.h"

#include <stdio.h>
#include <string.h>

namespace {

static int passed;
static int failed;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                                      \
            return false;                                                                                              \
        }                                                                                                              \
    } while (0)

bool dummy_read(void *, uint32_t, uint8_t[writer::SECTOR], char *, size_t) { return true; }

bool fm1_variants_are_authorized() {
    const engine::Unit old_flash = engine::classify_unit(0x980F, 0x856014, true, false, false);
    const engine::Unit new_flash = engine::classify_unit(0x980F, 0xB36014, true, false, false);
    CHECK(old_flash.model == engine::MODEL_FM1);
    CHECK(new_flash.model == engine::MODEL_FM1);
    CHECK(engine::fm1_operation_allowed(old_flash.model));
    CHECK(engine::fm1_operation_allowed(new_flash.model));
    CHECK(engine::backup_identity_safe(old_flash.model, false));
    return true;
}

bool smk37_is_detected_but_never_authorized() {
    const engine::Unit by_flash = engine::classify_unit(0x980F, 0xEB6014, true, false, false);
    const engine::Unit by_trimdat = engine::classify_unit(0x980F, 0x856014, true, true, false);
    const engine::Unit by_trimcopy = engine::classify_unit(0x980F, 0xB36014, true, false, true);
    CHECK(by_flash.model == engine::MODEL_SMK37);
    CHECK(by_trimdat.model == engine::MODEL_SMK37);
    CHECK(by_trimcopy.model == engine::MODEL_SMK37);
    CHECK(!engine::fm1_operation_allowed(by_flash.model));
    CHECK(!engine::backup_identity_safe(by_trimdat.model, false));
    CHECK(!engine::backup_identity_safe(engine::MODEL_FM1, true));
    return true;
}

bool unknown_identity_is_never_authorized() {
    const engine::Unit wrong_key = engine::classify_unit(0x1234, 0x856014, true, false, false);
    const engine::Unit unknown_flash = engine::classify_unit(0x980F, 0x123456, true, false, false);
    const engine::Unit unreadable_calibration = engine::classify_unit(0x980F, 0x856014, false, false, false);
    CHECK(wrong_key.model == engine::MODEL_UNKNOWN);
    CHECK(unknown_flash.model == engine::MODEL_UNKNOWN);
    CHECK(unreadable_calibration.model == engine::MODEL_UNKNOWN);
    CHECK(!engine::fm1_operation_allowed(wrong_key.model));
    CHECK(!engine::backup_identity_safe(unknown_flash.model, false));
    CHECK(!engine::fm1_operation_allowed(unreadable_calibration.model));
    return true;
}

bool fm1_application_write_preserves_boot_and_top() {
    writer::Source source{"FM-1 app", writer::BOOT_AREA, writer::END, 0, 0, dummy_read, nullptr};
    CHECK(writer::preserves_bootloader(source));
    CHECK(!writer::sector_is_writable(source, 0));
    CHECK(writer::sector_is_writable(source, writer::BOOT_AREA));
    CHECK(writer::sector_is_writable(source, writer::END - writer::SECTOR));
    CHECK(!writer::sector_is_writable(source, writer::END));
    CHECK(!writer::sector_is_writable(source, writer::BOOT_AREA + 1));
    return true;
}

bool shared_protected_interval_remains_enforced() {
    writer::Source source{"protected", writer::BOOT_AREA, writer::END,
                          0x80000, 0x82000, dummy_read, nullptr};
    CHECK(writer::sector_is_writable(source, 0x7F000));
    CHECK(!writer::sector_is_writable(source, 0x80000));
    CHECK(!writer::sector_is_writable(source, 0x81000));
    CHECK(writer::sector_is_writable(source, 0x82000));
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
    run("FM-1 variants are authorized", fm1_variants_are_authorized);
    run("SMK-37 is detected but never authorized", smk37_is_detected_but_never_authorized);
    run("unknown identity is never authorized", unknown_identity_is_never_authorized);
    run("FM-1 application write preserves boot and top", fm1_application_write_preserves_boot_and_top);
    run("shared protected interval remains enforced", shared_protected_interval_remains_enforced);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}