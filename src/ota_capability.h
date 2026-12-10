// Read-only manufacturer OTA capability protocol decoding.
//
// This module parses read-only commands 0x31 and 0x12 only. It contains no
// update arming, loader activation, firmware-transfer response, erase or write
// operation.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace ota_capability {

static constexpr size_t BUILD_HASH_SIZE = 32;

enum ParseResult : uint8_t {
    PARSE_OK = 0,
    PARSE_MALFORMED,
    PARSE_UNSUPPORTED,
    PARSE_REFUSED,
};

struct Capability {
    uint8_t protocol_version = 0;
    uint8_t product_family = 0;
    uint8_t updater_state = 0;
    uint8_t updater_format = 0;
    uint16_t maximum_request_length = 0;
    uint32_t flash_size = 0;
    uint8_t build_hash[BUILD_HASH_SIZE] = {};
    uint8_t error_status = 0;
};

static constexpr size_t BOOTLOADER_VERSION_SIZE = 24;

struct BootloaderInfo {
    uint8_t protocol_version = 0;
    uint8_t kind = 0;
    uint8_t flags = 0;
    uint16_t chip_key = 0;
    uint32_t flash_size = 0;
    uint32_t jedec_id = 0;
    uint8_t uid[8] = {};
    char version[BOOTLOADER_VERSION_SIZE] = {};
};

// Parses the complete F0...F7 command-0x31 SysEx response, including 7-bit
// unpacking, manufacturer header, declared length and checksum validation.
ParseResult parse_response(const uint8_t *sysex, size_t length, Capability *out);

// Parses m-bootloader's read-only command-0x12 information response. This is
// used only to distinguish the known rescue bootloader from firmware-specific
// OTA loaders that may share its ota-FM-1_900 identity.
bool parse_bootloader_info(const uint8_t *sysex, size_t length, BootloaderInfo *out);

}  // namespace ota_capability