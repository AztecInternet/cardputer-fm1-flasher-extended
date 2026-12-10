#include "ota_capability.h"

#include <stdio.h>
#include <string.h>

#include <vector>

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

std::vector<uint8_t> pack7(const std::vector<uint8_t> &raw) {
    std::vector<uint8_t> out = {0xF0};
    uint32_t value = 0;
    unsigned bits = 0;
    for (uint8_t byte : raw) {
        value |= (uint32_t)byte << bits;
        bits += 8;
        while (bits >= 7) {
            out.push_back(value & 0x7F);
            value >>= 7;
            bits -= 7;
        }
    }
    if (bits) out.push_back(value & 0x7F);
    out.push_back(0xF7);
    return out;
}

std::vector<uint8_t> frame_for(uint8_t command, std::vector<uint8_t> payload) {
    std::vector<uint8_t> raw = {0, 89, command, (uint8_t)payload.size(), 0, 0};
    raw.insert(raw.end(), payload.begin(), payload.end());
    uint8_t sum = 0;
    for (uint8_t byte : payload) sum = (uint8_t)(sum + byte);
    raw.push_back((uint8_t)~sum);
    return pack7(raw);
}

std::vector<uint8_t> frame_for(std::vector<uint8_t> payload) {
    return frame_for(0x31, payload);
}

std::vector<uint8_t> capability_payload(uint8_t protocol = 1, uint8_t family = 7, uint8_t updater = 1,
                                        uint16_t maximum = 512, uint32_t flash = 1048576) {
    std::vector<uint8_t> payload(47, 0);
    memcpy(payload.data(), "FMC1", 4);
    payload[4] = protocol;
    payload[5] = family;
    payload[6] = 2;
    payload[7] = updater;
    payload[8] = maximum & 0xFF;
    payload[9] = maximum >> 8;
    payload[10] = flash & 0xFF;
    payload[11] = (flash >> 8) & 0xFF;
    payload[12] = (flash >> 16) & 0xFF;
    payload[13] = flash >> 24;
    for (size_t i = 0; i < ota_capability::BUILD_HASH_SIZE; i++) payload[14 + i] = (uint8_t)i;
    payload[46] = 9;
    return payload;
}

std::vector<uint8_t> response(uint8_t protocol = 1, uint8_t family = 7, uint8_t updater = 1,
                              uint16_t maximum = 512, uint32_t flash = 1048576) {
    return frame_for(capability_payload(protocol, family, updater, maximum, flash));
}

bool valid_response() {
    const std::vector<uint8_t> frame = response();
    ota_capability::Capability cap;
    CHECK(ota_capability::parse_response(frame.data(), frame.size(), &cap) == ota_capability::PARSE_OK);
    CHECK(cap.protocol_version == 1);
    CHECK(cap.product_family == 7);
    CHECK(cap.updater_state == 2);
    CHECK(cap.updater_format == 1);
    CHECK(cap.maximum_request_length == 512);
    CHECK(cap.flash_size == 1048576);
    CHECK(cap.build_hash[0] == 0 && cap.build_hash[31] == 31);
    CHECK(cap.error_status == 9);
    return true;
}

bool incorrect_length() {
    ota_capability::Capability cap;
    std::vector<uint8_t> payload = capability_payload();
    payload.pop_back();
    const std::vector<uint8_t> frame = frame_for(payload);
    CHECK(ota_capability::parse_response(frame.data(), frame.size(), &cap) ==
          ota_capability::PARSE_MALFORMED);
    return true;
}

bool invalid_framing_and_checksum() {
    ota_capability::Capability cap;
    std::vector<uint8_t> frame = response();
    frame[0] = 0;
    CHECK(ota_capability::parse_response(frame.data(), frame.size(), &cap) == ota_capability::PARSE_MALFORMED);
    frame = response();
    frame[frame.size() - 2] ^= 1;
    CHECK(ota_capability::parse_response(frame.data(), frame.size(), &cap) == ota_capability::PARSE_MALFORMED);
    return true;
}

bool unsupported_values() {
    ota_capability::Capability cap;
    for (const std::vector<uint8_t> &frame : {response(2), response(1, 8), response(1, 7, 2),
                                              response(1, 7, 1, 256), response(1, 7, 1, 512, 524288)}) {
        CHECK(ota_capability::parse_response(frame.data(), frame.size(), &cap) ==
              ota_capability::PARSE_UNSUPPORTED);
    }
    return true;
}

bool malformed_fields() {
    ota_capability::Capability cap;
    std::vector<uint8_t> payload = capability_payload();
    payload[0] = 'X';
    std::vector<uint8_t> frame = frame_for(payload);
    CHECK(ota_capability::parse_response(frame.data(), frame.size(), &cap) == ota_capability::PARSE_MALFORMED);
    frame = response();
    frame[3] ^= 1;  // corrupt packed manufacturer/header data
    CHECK(ota_capability::parse_response(frame.data(), frame.size(), &cap) == ota_capability::PARSE_MALFORMED);
    return true;
}

bool exact_refusal_is_distinct_from_malformed() {
    ota_capability::Capability cap;
    const std::vector<uint8_t> refused = frame_for(0, {1});
    CHECK(ota_capability::parse_response(refused.data(), refused.size(), &cap) ==
          ota_capability::PARSE_REFUSED);
    const std::vector<uint8_t> wrong_body = frame_for(0, {2});
    CHECK(ota_capability::parse_response(wrong_body.data(), wrong_body.size(), &cap) ==
          ota_capability::PARSE_MALFORMED);
    return true;
}

bool bootloader_info_is_strictly_parsed() {
    std::vector<uint8_t> payload(41, 0);
    memcpy(payload.data(), "MBOOT", 5);
    payload[5] = 1;
    payload[6] = 1;
    payload[7] = 1;
    payload[8] = 0x0F;
    payload[9] = 0x98;
    payload[10] = 0x00;
    payload[11] = 0x00;
    payload[12] = 0x10;
    payload[13] = 0x00;
    payload[14] = 0x14;
    payload[15] = 0x60;
    payload[16] = 0x85;
    memcpy(payload.data() + 28, "2.3-6bc8f45", 12);
    ota_capability::BootloaderInfo info;
    std::vector<uint8_t> frame = frame_for(0x12, payload);
    CHECK(ota_capability::parse_bootloader_info(frame.data(), frame.size(), &info));
    CHECK(info.protocol_version == 1 && info.kind == 1 && info.flags == 1);
    CHECK(info.chip_key == 0x980F && info.flash_size == 1048576);
    CHECK(info.jedec_id == 0x856014);
    CHECK(strcmp(info.version, "2.3-6bc8f45") == 0);

    payload[6] = 2;
    frame = frame_for(0x12, payload);
    CHECK(ota_capability::parse_bootloader_info(frame.data(), frame.size(), &info));
    payload[0] = 'X';
    frame = frame_for(0x12, payload);
    CHECK(!ota_capability::parse_bootloader_info(frame.data(), frame.size(), &info));
    return true;
}

void run(const char *name, bool (*test)()) {
    if (test()) {
        passed++;
        printf("PASS %s\n", name);
    } else {
        failed++;
        printf("FAIL %s\n", name);
    }
}

}  // namespace

int main() {
    run("valid response", valid_response);
    run("incorrect length", incorrect_length);
    run("invalid framing and checksum", invalid_framing_and_checksum);
    run("unsupported values", unsupported_values);
    run("malformed fields", malformed_fields);
    run("exact refusal is distinct from malformed", exact_refusal_is_distinct_from_malformed);
    run("bootloader info is strictly parsed", bootloader_info_is_strictly_parsed);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}