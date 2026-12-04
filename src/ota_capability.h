// Read-only manufacturer OTA capability protocol decoding.
//
// This module parses command 0x31 only. It contains no update arming, loader
// activation, firmware-transfer response, erase or write operation.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace ota_capability {

static constexpr size_t BUILD_HASH_SIZE = 32;

enum ParseResult : uint8_t {
    PARSE_OK = 0,
    PARSE_MALFORMED,
    PARSE_UNSUPPORTED,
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

// Parses the complete F0...F7 command-0x31 SysEx response, including 7-bit
// unpacking, manufacturer header, declared length and checksum validation.
ParseResult parse_response(const uint8_t *sysex, size_t length, Capability *out);

}  // namespace ota_capability