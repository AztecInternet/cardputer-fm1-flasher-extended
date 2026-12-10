#include "ota_capability.h"

#include <string.h>

namespace ota_capability {

namespace {

static constexpr size_t RESPONSE_SIZE = 47;
static constexpr size_t RAW_MAX = 527;

bool decode_frame(const uint8_t *sysex, size_t length, uint8_t *raw,
                  size_t capacity, size_t *raw_length) {
    if (raw_length) *raw_length = 0;
    if (!sysex || !raw || !raw_length || length < 10 || length > 608 ||
        sysex[0] != 0xF0 || sysex[length - 1] != 0xF7) return false;
    size_t decoded = 0;
    uint32_t value = 0;
    unsigned bits = 0;
    for (size_t i = 1; i + 1 < length; ++i) {
        if (sysex[i] > 0x7F) return false;
        value |= (uint32_t)sysex[i] << bits;
        bits += 7;
        if (bits >= 8) {
            if (decoded >= capacity) return false;
            raw[decoded++] = value & 0xFF;
            value >>= 8;
            bits -= 8;
        }
    }
    if (bits >= 7 || value || decoded < 7 || raw[0] || raw[1] != 89) return false;
    const uint32_t payload_length = raw[3] | ((uint32_t)raw[4] << 8) |
                                    ((uint32_t)raw[5] << 16);
    if (payload_length != decoded - 7) return false;
    uint8_t sum = 0;
    for (size_t i = 6; i < decoded; ++i) sum = (uint8_t)(sum + raw[i]);
    if (sum != 0xFF) return false;
    *raw_length = decoded;
    return true;
}

uint16_t little16(const uint8_t *bytes) {
    return (uint16_t)(bytes[0] | ((uint16_t)bytes[1] << 8));
}

uint32_t little32(const uint8_t *bytes) {
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8) |
           ((uint32_t)bytes[2] << 16) | ((uint32_t)bytes[3] << 24);
}

}  // namespace

ParseResult parse_response(const uint8_t *sysex, size_t length, Capability *out) {
    uint8_t raw[RAW_MAX];
    size_t raw_length = 0;
    if (!out || !decode_frame(sysex, length, raw, sizeof raw, &raw_length))
        return PARSE_MALFORMED;
    const size_t payload_length = raw_length - 7;
    if (raw[2] == 0 && payload_length == 1 && raw[6] == 1) return PARSE_REFUSED;
    if (raw[2] != 0x31 || payload_length != RESPONSE_SIZE) return PARSE_MALFORMED;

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

bool parse_bootloader_info(const uint8_t *sysex, size_t length, BootloaderInfo *out) {
    uint8_t raw[RAW_MAX];
    size_t raw_length = 0;
    if (out) *out = BootloaderInfo{};
    if (!out || !decode_frame(sysex, length, raw, sizeof raw, &raw_length) ||
        raw[2] != 0x12 || raw_length - 7 < 29) return false;
    const uint8_t *data = raw + 6;
    const size_t payload_length = raw_length - 7;
    if (memcmp(data, "MBOOT", 5) || data[5] != 1 || data[26] || data[27]) return false;
    size_t version_length = 0;
    while (28 + version_length < payload_length && data[28 + version_length]) {
        const uint8_t c = data[28 + version_length];
        if (c < 0x20 || c > 0x7E || version_length + 1 >= sizeof out->version) return false;
        ++version_length;
    }
    if (!version_length || 28 + version_length >= payload_length) return false;
    for (size_t i = 29 + version_length; i < payload_length; ++i)
        if (data[i]) return false;
    out->protocol_version = data[5];
    out->kind = data[6];
    out->flags = data[7];
    out->chip_key = little16(data + 8);
    out->flash_size = little32(data + 10);
    out->jedec_id = little32(data + 14);
    memcpy(out->uid, data + 18, sizeof out->uid);
    memcpy(out->version, data + 28, version_length);
    out->version[version_length] = 0;
    return true;
}

}  // namespace ota_capability