// The SD card: mounted whenever one is needed, so it may go in at any time.
#pragma once
#include <SD.h>

extern bool sd_ok;

enum SdReadOnlyMountStatus : uint8_t {
    SD_READ_ONLY_MOUNTED = 0,
    SD_READ_ONLY_NO_CARD,
    SD_READ_ONLY_MOUNT_FAILED,
};

// Mounts the card (again).
bool sd_mount();
// Mounts an existing filesystem without creating directories or log files.
// This is an application-level read-only policy; the underlying SD/FAT stack
// does not expose a physical write-protect mount mode.
bool sd_mount_read_only();
// Same operation with a diagnostic result suitable for read-only UI flows.
SdReadOnlyMountStatus sd_mount_read_only_status();
// A mounted card that still answers, or one mounted now.
bool sd_ready();
// Changes whenever the SD/FAT stack is remounted, including failed remounts.
uint32_t sd_mount_generation();
