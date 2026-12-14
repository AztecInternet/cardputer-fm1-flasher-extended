#include "sdcard.h"

#include <SPI.h>

bool sd_ok;
static uint32_t mount_generation;

static bool mount_card() {
    static bool spi_started;
    if (!spi_started) {
        SPI.begin(40, 39, 14, 12);  // SCK, MISO, MOSI, CS (Cardputer ADV)
        spi_started = true;
    }
    ++mount_generation;
    SD.end();
    sd_ok = SD.begin(12, SPI, 20000000);
    return sd_ok;
}

bool sd_mount() {
    if (!mount_card()) return false;
    if (sd_ok) {
        SD.mkdir("/fm1");
        SD.mkdir("/fm1/firmware");
        SD.mkdir("/fm1/install-logs");
    }
    return sd_ok;
}

bool sd_mount_read_only() {
    return sd_mount_read_only_status() == SD_READ_ONLY_MOUNTED;
}

SdReadOnlyMountStatus sd_mount_read_only_status() {
    // Deliberately do not call sd_mount(): that path creates application
    // directories. SD.begin() mounts an existing FAT filesystem but the Arduino
    // SD/FAT layer offers no physical read-only mount or write-protect guarantee.
    if (mount_card()) return SD_READ_ONLY_MOUNTED;
    return SD.cardType() == CARD_NONE ? SD_READ_ONLY_NO_CARD : SD_READ_ONLY_MOUNT_FAILED;
}

bool sd_ready() {
    if (sd_ok && SD.exists("/fm1")) return true;
    return sd_mount();
}

uint32_t sd_mount_generation() { return mount_generation; }
