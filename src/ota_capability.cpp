#include "ota_capability.h"

#include <string.h>

namespace ota_capability {

namespace {

static constexpr size_t RESPONSE_SIZE = 47;
static constexpr size_t RAW_MAX = 64;

uint16_t little16(const uint8_t *bytes) {
    return (uint16_t)(bytes[0] | ((uint16_t)bytes[1] << 8));
}

uint32_t little32(const uint8_t *bytes) {
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8) |
           ((uint32_t)bytes[2] << 16) | ((uint32_t)bytes[3] << 24);
}

}  // namespace

ParseResult parse_response(const uint8_t *sysex, size_t length, Capability *out) {
    if (!sysex || !out || length < 10 || length > 608 || sysex[0] != 0xF0 || sysex[length - 1] != 0xF7) {
        return PARSE_MALFORMED;
    }

    uint8_t raw[RAW_MAX];
    size_t raw_length = 0;
    uint32_t value = 0;
    unsigned bits = 0;
    for (size_t i = 1; i + 1 < length; i++) {
        if (sysex[i] > 0x7F) return PARSE_MALFORMED;
        value |= (uint32_t)sysex[i] << bits;
        bits += 7;
        if (bits >= 8) {
            if (raw_length >= sizeof raw) return PARSE_MALFORMED;
            raw[raw_length++] = value & 0xFF;
            value >>= 8;
            bits -= 8;
        }
    }
    if (bits >= 7 || value != 0 || raw_length < 7 || raw[0] != 0 || raw[1] != 89 || raw[2] != 0x31) {
        return PARSE_MALFORMED;
    }

    const uint32_t payload_length = raw[3] | ((uint32_t)raw[4] << 8) | ((uint32_t)raw[5] << 16);
    if (payload_length != RESPONSE_SIZE || payload_length != raw_length - 7) return PARSE_MALFORMED;
    uint8_t sum = 0;
    for (size_t i = 6; i < raw_length; i++) sum = (uint8_t)(sum + raw[i]);
    if (sum != 0xFF) return PARSE_MALFORMED;

    const uint8_t *data = raw + 6;
    if (memcmp(data, "FMC1", 4) != 0) return PARSE_MALFORMED;

    Capability parsed;
    parsed.protocol_version = data[4];
    parsed.product_family = data[5];
    parsed.updater_state = data[6];
    parsed.updater_format = data[7];
    parsed.maximum_request_length = little16(data + 8);
    parsed.flash_size = little32(data + 10);
    memcpy(parsed.build_hash, data + 14, sizeof parsed.build_hash);
    parsed.error_status = data[46];
    *out = parsed;

    if (parsed.protocol_version != 1 || parsed.product_family > 7 || parsed.updater_format != 1 ||
        parsed.maximum_request_length != 512 || parsed.flash_size != 1048576) {
        return PARSE_UNSUPPORTED;
    }
    return PARSE_OK;
}

}  // namespace ota_capability