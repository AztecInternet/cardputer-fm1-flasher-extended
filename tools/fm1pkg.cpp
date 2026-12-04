#include "fm1pkg.h"

#include <algorithm>
#include <stdio.h>
#include <string.h>

namespace fm1pkg {
namespace {

static const uint8_t MAGIC[8] = {'F', 'M', '1', 'P', 'K', 'G', '\r', '\n'};
static constexpr uint16_t HEADER_SIZE = 68;
static constexpr uint16_t DIRECTORY_ENTRY_SIZE = 128;
static constexpr uint32_t MAX_PAYLOADS = 32;

static void put16(std::vector<uint8_t> &out, size_t at, uint16_t value) {
    out[at] = (uint8_t)value;
    out[at + 1] = (uint8_t)(value >> 8);
}

static void put32(std::vector<uint8_t> &out, size_t at, uint32_t value) {
    for (size_t i = 0; i < 4; i++) out[at + i] = (uint8_t)(value >> (i * 8));
}

static void put64(std::vector<uint8_t> &out, size_t at, uint64_t value) {
    for (size_t i = 0; i < 8; i++) out[at + i] = (uint8_t)(value >> (i * 8));
}

static uint16_t get16(const std::vector<uint8_t> &in, size_t at) {
    return (uint16_t)in[at] | ((uint16_t)in[at + 1] << 8);
}

static uint32_t get32(const std::vector<uint8_t> &in, size_t at) {
    uint32_t value = 0;
    for (size_t i = 0; i < 4; i++) value |= (uint32_t)in[at + i] << (i * 8);
    return value;
}

static uint64_t get64(const std::vector<uint8_t> &in, size_t at) {
    uint64_t value = 0;
    for (size_t i = 0; i < 8; i++) value |= (uint64_t)in[at + i] << (i * 8);
    return value;
}

static uint64_t align16(uint64_t value) { return (value + 15) & ~UINT64_C(15); }

static bool valid_atom(const std::string &text, bool key) {
    if (text.empty()) return false;
    for (unsigned char c : text) {
        if (c < 0x20 || c > 0x7e || c == '\n' || c == '\r' || c == '=') return false;
        if (key && !(c == '.' || c == '_' || c == '-' || (c >= '0' && c <= '9') ||
                     (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))) return false;
    }
    return true;
}

static bool parse_u64(const std::string &text, uint64_t *out) {
    if (!out || text.empty()) return false;
    uint64_t value = 0;
    size_t at = 0;
    int base = 10;
    if (text.size() > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
        base = 16;
        at = 2;
    }
    if (at == text.size()) return false;
    for (; at < text.size(); at++) {
        unsigned digit;
        char c = text[at];
        if (c >= '0' && c <= '9') digit = (unsigned)(c - '0');
        else if (base == 16 && c >= 'a' && c <= 'f') digit = (unsigned)(c - 'a' + 10);
        else if (base == 16 && c >= 'A' && c <= 'F') digit = (unsigned)(c - 'A' + 10);
        else return false;
        if (digit >= (unsigned)base || value > (UINT64_MAX - digit) / (unsigned)base) return false;
        value = value * (unsigned)base + digit;
    }
    *out = value;
    return true;
}

static std::string number(uint64_t value) {
    char text[32];
    snprintf(text, sizeof(text), "%llu", (unsigned long long)value);
    return text;
}

static std::string hex_number(uint64_t value) {
    char text[32];
    snprintf(text, sizeof(text), "0x%llX", (unsigned long long)value);
    return text;
}

static const Payload *find_payload(const std::vector<Payload> &payloads, const std::string &id) {
    for (const Payload &payload : payloads) if (payload.id == id) return &payload;
    return nullptr;
}

static bool require_field(const Manifest &manifest, const char *key, const char *expected,
                          std::string *error) {
    const std::string *value = manifest.find(key);
    if (!value || (expected && *value != expected)) {
        if (error) *error = std::string("manifest field missing or invalid: ") + key;
        return false;
    }
    return true;
}

static bool add_field(Manifest &manifest, const std::string &key, const std::string &value,
                      std::string *error) {
    return manifest.add(key, value, error);
}

static bool read_component(fw::Stream &source, const fw::PackageContents &contents,
                           const fw::ComponentInfo &component, uint32_t offset, uint32_t length,
                           std::vector<uint8_t> *out, std::string *error) {
    if (offset > component.size || length > component.size - offset) {
        if (error) *error = "requested component range is outside the source component";
        return false;
    }
    out->resize(length);
    if (!fw::read_ufw_bytes(source, contents.ufw_woven_blocks, contents.logical_size,
                            component.logical_offset + offset, out->data(), out->size())) {
        if (error) *error = "failed to extract logical UFW component bytes";
        return false;
    }
    return true;
}

static bool range_inside(uint64_t outer_start, uint64_t outer_length,
                         uint64_t inner_start, uint64_t inner_length) {
    return inner_length != 0 && inner_start >= outer_start &&
           inner_start - outer_start <= outer_length &&
           inner_length <= outer_length - (inner_start - outer_start);
}

static bool structure_matches(const SourceProfile &profile, const fw::PackageContents &contents,
                              std::vector<std::string> *evidence,
                              std::vector<std::string> *discrepancies) {
    bool matches = true;
    auto difference = [&](const std::string &text) {
        matches = false;
        if (discrepancies) discrepancies->push_back(text);
    };
    if (!profile.expected_identity || strcmp(contents.identity, profile.expected_identity) != 0) {
        difference("FWSC identity differs from the registered family fingerprint");
    } else if (evidence) {
        evidence->push_back("reviewed FWSC identity matches");
    }
    if (contents.logical_size != profile.expected_logical_size ||
        contents.declared_size != profile.expected_logical_size) {
        difference("logical or declared UFW size differs");
    } else if (evidence) {
        evidence->push_back("logical and declared UFW sizes match");
    }
    if (contents.ufw_woven_blocks != profile.expected_woven_blocks) {
        difference("woven identity-block count differs");
    } else if (evidence) {
        evidence->push_back("woven identity-block count matches");
    }
    if ((size_t)contents.component_count != profile.components.size()) {
        difference("component count differs");
        return matches;
    }
    bool components_match = true;
    for (size_t i = 0; i < profile.components.size(); i++) {
        const SourceComponentExpectation &expected = profile.components[i];
        const fw::ComponentInfo &actual = contents.components[i];
        if (!expected.name || strcmp(actual.name, expected.name) != 0 ||
            actual.type != expected.type || actual.index != expected.index ||
            actual.logical_offset != expected.logical_offset || actual.size != expected.size ||
            !actual.crc_valid || actual.declared_crc != expected.expected_crc16 ||
            actual.calculated_crc != expected.expected_crc16) {
            components_match = false;
        }
    }
    if (!components_match) difference("ordered component layout differs");
    else if (evidence) evidence->push_back("ordered CRC-valid component layout matches");
    return matches;
}

}  // namespace

bool Manifest::add(const std::string &key, const std::string &value, std::string *error) {
    if (!valid_atom(key, true) || !valid_atom(value, false)) {
        if (error) *error = "manifest keys and values must be printable single-line ASCII";
        return false;
    }
    if (find(key)) {
        if (error) *error = "duplicate manifest key: " + key;
        return false;
    }
    fields.emplace_back(key, value);
    return true;
}

const std::string *Manifest::find(const std::string &key) const {
    for (const auto &field : fields) if (field.first == key) return &field.second;
    return nullptr;
}

std::string Manifest::canonical() const {
    std::vector<std::pair<std::string, std::string>> sorted = fields;
    std::sort(sorted.begin(), sorted.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    std::string out;
    for (const auto &field : sorted) out += field.first + "=" + field.second + "\n";
    return out;
}

bool sha256_stream(fw::Stream &stream, Digest *out, std::string *error) {
    StreamWorkspace workspace;
    char bounded_error[128] = {};
    bool ok = hash_stream(stream, out, &workspace, bounded_error, sizeof(bounded_error));
    if (!ok && error) *error = bounded_error;
    return ok;
}

std::string digest_hex(const Digest &digest) {
    static const char HEX[] = "0123456789abcdef";
    std::string out(64, '0');
    for (size_t i = 0; i < 32; i++) {
        out[i * 2] = HEX[digest.bytes[i] >> 4];
        out[i * 2 + 1] = HEX[digest.bytes[i] & 15];
    }
    return out;
}

bool digest_from_hex(const std::string &text, Digest *out) {
    if (!out || text.size() != 64) return false;
    Digest digest;
    for (size_t i = 0; i < 32; i++) {
        auto nibble = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
            return -1;
        };
        int high = nibble(text[i * 2]), low = nibble(text[i * 2 + 1]);
        if (high < 0 || low < 0) return false;
        digest.bytes[i] = (uint8_t)((high << 4) | low);
    }
    *out = digest;
    return true;
}

bool digest_equal(const Digest &a, const Digest &b) {
    return memcmp(a.bytes, b.bytes, sizeof(a.bytes)) == 0;
}

bool parse_manifest(const std::string &text, Manifest *out, std::string *error) {
    if (!out) {
        if (error) *error = "no manifest destination";
        return false;
    }
    *out = Manifest{};
    if (text.empty() || text.back() != '\n') {
        if (error) *error = "manifest is empty or lacks its canonical final newline";
        return false;
    }
    size_t start = 0;
    while (start < text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos || end == start) {
            if (error) *error = "manifest contains an empty or unterminated line";
            return false;
        }
        std::string line = text.substr(start, end - start);
        size_t equals = line.find('=');
        if (equals == std::string::npos || equals == 0 || equals + 1 == line.size() ||
            line.find('=', equals + 1) != std::string::npos) {
            if (error) *error = "manifest line is not canonical key=value";
            return false;
        }
        if (!out->add(line.substr(0, equals), line.substr(equals + 1), error)) return false;
        start = end + 1;
    }
    if (out->canonical() != text) {
        if (error) *error = "manifest fields are not in canonical sorted order";
        return false;
    }
    return true;
}

bool validate_manifest(const Manifest &manifest, const std::vector<Payload> &payloads,
                       std::string *error) {
    if (!require_field(manifest, "fm1pkg.format_version", "1", error) ||
        !require_field(manifest, "fm1pkg.manifest_schema", "1", error) ||
        !require_field(manifest, "authorization.live_flashing", "denied", error) ||
        !require_field(manifest, "authorization.statement", "NOT AUTHORISED FOR LIVE FLASHING", error) ||
        !require_field(manifest, "authorization.trust_model", "manifest_is_untrusted_input", error) ||
        !require_field(manifest, "package.purpose", "inspection_and_deterministic_simulation_only", error)) return false;

    uint64_t payload_count = 0, operation_count = 0, unresolved_count = 0, region_count = 0;
    const std::string *payload_count_text = manifest.find("payload.count");
    const std::string *operation_count_text = manifest.find("operation.count");
    const std::string *unresolved_count_text = manifest.find("unresolved.count");
    const std::string *region_count_text = manifest.find("region.count");
    if (!payload_count_text || !parse_u64(*payload_count_text, &payload_count) ||
        payload_count != payloads.size() || payload_count > MAX_PAYLOADS ||
        !operation_count_text || !parse_u64(*operation_count_text, &operation_count) ||
        operation_count == 0 || operation_count > 64 ||
        !unresolved_count_text || !parse_u64(*unresolved_count_text, &unresolved_count) || unresolved_count == 0 ||
        !region_count_text || !parse_u64(*region_count_text, &region_count) || region_count == 0 || region_count > 64) {
        if (error) *error = "manifest requires bounded payload, operation, region and unresolved-requirement counts";
        return false;
    }
    for (size_t i = 0; i < payloads.size(); i++) {
        std::string prefix = "payload." + number(i) + ".";
        const std::string *id = manifest.find(prefix + "id");
        const std::string *role = manifest.find(prefix + "role");
        const std::string *size = manifest.find(prefix + "size");
        const std::string *hash = manifest.find(prefix + "sha256");
        const std::string *writable = manifest.find(prefix + "writable");
        uint64_t parsed_size = 0;
        if (!id || *id != payloads[i].id || !role || *role != payloads[i].role ||
            !size || !parse_u64(*size, &parsed_size) || parsed_size != payloads[i].data.size() ||
            !hash || *hash != digest_hex(payloads[i].sha256) || !writable ||
            *writable != (payloads[i].writable ? "true" : "false")) {
            if (error) *error = "manifest payload declaration does not match package directory";
            return false;
        }
    }
    for (uint64_t i = 0; i < unresolved_count; i++) {
        std::string prefix = "unresolved." + number(i) + ".";
        if (!manifest.find(prefix + "id") || !manifest.find(prefix + "blocking") ||
            *manifest.find(prefix + "blocking") != "true") {
            if (error) *error = "unresolved requirements must be explicit machine-readable blockers";
            return false;
        }
    }
    for (uint64_t i = 0; i < region_count; i++) {
        std::string prefix = "region." + number(i) + ".";
        const std::string *id = manifest.find(prefix + "id");
        const std::string *start = manifest.find(prefix + "start");
        const std::string *length = manifest.find(prefix + "length");
        const std::string *policy = manifest.find(prefix + "policy");
        uint64_t parsed_start = 0, parsed_length = 0;
        if (!id || !start || !length || !policy || !parse_u64(*start, &parsed_start) ||
            !parse_u64(*length, &parsed_length) || parsed_length == 0 ||
            !range_inside(0, FM1_FLASH_SIZE, parsed_start, parsed_length) ||
            (*policy != "protected" && *policy != "preserve" &&
             *policy != "preserve_pending_resolution")) {
            if (error) *error = "manifest contains an invalid protected/preserved region";
            return false;
        }
    }
    for (uint64_t i = 0; i < operation_count; i++) {
        std::string prefix = "operation." + number(i) + ".";
        const std::string *id = manifest.find(prefix + "id");
        const std::string *type = manifest.find(prefix + "type");
        if (!id || !type) {
            if (error) *error = "manifest operation lacks an id or type";
            return false;
        }
        if (*type == "compare_equal") {
            const std::string *payload_id = manifest.find(prefix + "payload_id");
            const std::string *target = manifest.find(prefix + "target_start");
            const std::string *length = manifest.find(prefix + "length");
            uint64_t parsed_target = 0, parsed_length = 0;
            const Payload *payload = payload_id ? find_payload(payloads, *payload_id) : nullptr;
            if (!payload || payload->writable || !target || !length ||
                !parse_u64(*target, &parsed_target) || !parse_u64(*length, &parsed_length) ||
                parsed_length != payload->data.size() ||
                !range_inside(0, FM1_FLASH_SIZE, parsed_target, parsed_length)) {
                if (error) *error = "manifest contains an invalid comparison operation";
                return false;
            }
        } else if (*type == "write") {
            const std::string *payload_id = manifest.find(prefix + "payload_id");
            const std::string *source_start = manifest.find(prefix + "source_start");
            const std::string *source_length = manifest.find(prefix + "source_length");
            const std::string *destination_start = manifest.find(prefix + "destination_start");
            const std::string *destination_length = manifest.find(prefix + "destination_length");
            uint64_t ss = 0, sl = 0, ds = 0, dl = 0;
            const Payload *payload = payload_id ? find_payload(payloads, *payload_id) : nullptr;
            if (!payload || !payload->writable || !source_start || !source_length ||
                !destination_start || !destination_length || !parse_u64(*source_start, &ss) ||
                !parse_u64(*source_length, &sl) || !parse_u64(*destination_start, &ds) ||
                !parse_u64(*destination_length, &dl) || sl != dl ||
                !range_inside(0, payload->data.size(), ss, sl) ||
                !range_inside(0, FM1_FLASH_SIZE, ds, dl)) {
                if (error) *error = "manifest contains an invalid write operation";
                return false;
            }
            for (uint64_t r = 0; r < region_count; r++) {
                std::string region_prefix = "region." + number(r) + ".";
                uint64_t region_start = 0, region_length = 0;
                const std::string *region_start_text = manifest.find(region_prefix + "start");
                const std::string *region_length_text = manifest.find(region_prefix + "length");
                if (!region_start_text || !region_length_text ||
                    !parse_u64(*region_start_text, &region_start) ||
                    !parse_u64(*region_length_text, &region_length) ||
                    (ds < region_start + region_length && region_start < ds + dl)) {
                    if (error) *error = "manifest write overlaps a protected or preserved region";
                    return false;
                }
            }
        } else if (*type == "erase") {
            const std::string *destination_start = manifest.find(prefix + "destination_start");
            const std::string *destination_length = manifest.find(prefix + "destination_length");
            const std::string *fill = manifest.find(prefix + "fill");
            uint64_t ds = 0, dl = 0, fill_value = 0;
            if (!destination_start || !destination_length || !fill ||
                !parse_u64(*destination_start, &ds) || !parse_u64(*destination_length, &dl) ||
                !parse_u64(*fill, &fill_value) || fill_value != 0xFF ||
                !range_inside(0, FM1_FLASH_SIZE, ds, dl)) {
                if (error) *error = "manifest contains an invalid erase operation";
                return false;
            }
            for (uint64_t r = 0; r < region_count; r++) {
                std::string region_prefix = "region." + number(r) + ".";
                uint64_t region_start = 0, region_length = 0;
                const std::string *region_start_text = manifest.find(region_prefix + "start");
                const std::string *region_length_text = manifest.find(region_prefix + "length");
                if (!region_start_text || !region_length_text ||
                    !parse_u64(*region_start_text, &region_start) ||
                    !parse_u64(*region_length_text, &region_length) ||
                    (ds < region_start + region_length && region_start < ds + dl)) {
                    if (error) *error = "manifest erase overlaps a protected or preserved region";
                    return false;
                }
            }
        } else if (*type == "verify_readback") {
            const std::string *target = manifest.find(prefix + "target_operation");
            const std::string *method = manifest.find(prefix + "method");
            bool earlier_modifying_target = false;
            for (uint64_t earlier = 0; target && earlier < i; earlier++) {
                std::string earlier_prefix = "operation." + number(earlier) + ".";
                const std::string *earlier_id = manifest.find(earlier_prefix + "id");
                const std::string *earlier_type = manifest.find(earlier_prefix + "type");
                if (earlier_id && earlier_type && *earlier_id == *target &&
                    (*earlier_type == "write" || *earlier_type == "erase")) {
                    earlier_modifying_target = true;
                }
            }
            if (!target || !method || !earlier_modifying_target) {
                if (error) *error = "manifest contains an invalid readback verification operation";
                return false;
            }
        } else if (*type == "post_install_check") {
            if (!manifest.find(prefix + "requirement")) {
                if (error) *error = "manifest contains an invalid post-install check";
                return false;
            }
        } else {
            if (error) *error = "manifest contains an unsupported operation type";
            return false;
        }
    }
    return true;
}

bool encode_package(const Manifest &manifest, std::vector<Payload> payloads,
                    std::vector<uint8_t> *out, std::string *error) {
    if (!out || payloads.empty() || payloads.size() > MAX_PAYLOADS) {
        if (error) *error = "invalid package output or payload count";
        return false;
    }
    for (size_t i = 0; i < payloads.size(); i++) {
        if (!valid_atom(payloads[i].id, true) || !valid_atom(payloads[i].role, true) ||
            payloads[i].id.size() >= 32 || payloads[i].role.size() >= 32) {
            if (error) *error = "payload ids and roles must be short canonical atoms";
            return false;
        }
        for (size_t j = 0; j < i; j++) if (payloads[j].id == payloads[i].id) {
            if (error) *error = "duplicate payload id";
            return false;
        }
        payloads[i].sha256 = sha256(payloads[i].data.data(), payloads[i].data.size());
    }
    if (!validate_manifest(manifest, payloads, error)) return false;
    std::string manifest_text = manifest.canonical();
    Digest manifest_hash = sha256((const uint8_t *)manifest_text.data(), manifest_text.size());
    uint64_t directory_offset = HEADER_SIZE + manifest_text.size();
    uint64_t data_offset = align16(directory_offset + payloads.size() * DIRECTORY_ENTRY_SIZE);
    uint64_t total_size = data_offset;
    for (const Payload &payload : payloads) total_size = align16(total_size + payload.data.size());
    if (total_size > UINT32_MAX) {
        if (error) *error = "package is too large for format version 1";
        return false;
    }
    out->assign((size_t)total_size, 0);
    memcpy(out->data(), MAGIC, sizeof(MAGIC));
    put16(*out, 8, FORMAT_VERSION);
    put16(*out, 10, HEADER_SIZE);
    put32(*out, 12, (uint32_t)manifest_text.size());
    put16(*out, 16, (uint16_t)payloads.size());
    put16(*out, 18, DIRECTORY_ENTRY_SIZE);
    put64(*out, 20, directory_offset);
    put64(*out, 28, total_size);
    memcpy(out->data() + 36, manifest_hash.bytes, 32);
    memcpy(out->data() + HEADER_SIZE, manifest_text.data(), manifest_text.size());

    uint64_t current = data_offset;
    for (size_t i = 0; i < payloads.size(); i++) {
        size_t entry = (size_t)directory_offset + i * DIRECTORY_ENTRY_SIZE;
        memcpy(out->data() + entry, payloads[i].id.c_str(), payloads[i].id.size());
        memcpy(out->data() + entry + 32, payloads[i].role.c_str(), payloads[i].role.size());
        put64(*out, entry + 64, current);
        put64(*out, entry + 72, payloads[i].data.size());
        memcpy(out->data() + entry + 80, payloads[i].sha256.bytes, 32);
        put32(*out, entry + 112, payloads[i].writable ? 1u : 0u);
        memcpy(out->data() + current, payloads[i].data.data(), payloads[i].data.size());
        current = align16(current + payloads[i].data.size());
    }
    return true;
}

bool decode_package(const std::vector<uint8_t> &bytes, Package *out, std::string *error) {
    if (!out) {
        if (error) *error = "no package destination";
        return false;
    }
    *out = Package{};
    if (bytes.size() < HEADER_SIZE || memcmp(bytes.data(), MAGIC, sizeof(MAGIC)) != 0) {
        if (error) *error = "not an FM1PKG container";
        return false;
    }
    uint16_t version = get16(bytes, 8), header_size = get16(bytes, 10);
    uint32_t manifest_size = get32(bytes, 12);
    uint16_t payload_count = get16(bytes, 16), entry_size = get16(bytes, 18);
    uint64_t directory_offset = get64(bytes, 20), total_size = get64(bytes, 28);
    if (version != FORMAT_VERSION || header_size != HEADER_SIZE || entry_size != DIRECTORY_ENTRY_SIZE ||
        payload_count == 0 || payload_count > MAX_PAYLOADS || total_size != bytes.size() ||
        manifest_size == 0 || manifest_size > bytes.size() - HEADER_SIZE ||
        directory_offset != HEADER_SIZE + manifest_size ||
        directory_offset > bytes.size() || payload_count > (bytes.size() - directory_offset) / entry_size) {
        if (error) *error = "unsupported or malformed FM1PKG envelope";
        return false;
    }
    Digest expected_manifest;
    memcpy(expected_manifest.bytes, bytes.data() + 36, 32);
    std::string manifest_text((const char *)bytes.data() + HEADER_SIZE, manifest_size);
    Digest actual_manifest = sha256((const uint8_t *)manifest_text.data(), manifest_text.size());
    if (!digest_equal(expected_manifest, actual_manifest)) {
        if (error) *error = "manifest SHA-256 mismatch";
        return false;
    }
    if (!parse_manifest(manifest_text, &out->manifest, error)) return false;
    uint64_t minimum_data = align16(directory_offset + (uint64_t)payload_count * entry_size);
    uint64_t previous_end = minimum_data;
    for (uint16_t i = 0; i < payload_count; i++) {
        size_t entry = (size_t)directory_offset + i * entry_size;
        auto read_string = [&](size_t at) {
            size_t length = 0;
            while (length < 32 && bytes[entry + at + length]) length++;
            return std::string((const char *)bytes.data() + entry + at, length);
        };
        Payload payload;
        payload.id = read_string(0);
        payload.role = read_string(32);
        uint64_t offset = get64(bytes, entry + 64), size = get64(bytes, entry + 72);
        memcpy(payload.sha256.bytes, bytes.data() + entry + 80, 32);
        uint32_t flags = get32(bytes, entry + 112);
        payload.writable = (flags & 1) != 0;
        bool reserved_zero = true;
        for (size_t at = 116; at < DIRECTORY_ENTRY_SIZE; at++) reserved_zero &= bytes[entry + at] == 0;
        if (bytes[entry + 31] != 0 || bytes[entry + 63] != 0 || !reserved_zero ||
            !valid_atom(payload.id, true) || !valid_atom(payload.role, true) || (flags & ~1u) != 0 ||
            offset % 16 != 0 || offset < minimum_data || offset < previous_end ||
            offset > bytes.size() || size > bytes.size() - offset) {
            if (error) *error = "invalid or overlapping payload directory entry";
            return false;
        }
        payload.data.assign(bytes.begin() + (ptrdiff_t)offset, bytes.begin() + (ptrdiff_t)(offset + size));
        Digest actual = sha256(payload.data.data(), payload.data.size());
        if (!digest_equal(actual, payload.sha256)) {
            if (error) *error = "payload SHA-256 mismatch: " + payload.id;
            return false;
        }
        previous_end = align16(offset + size);
        out->payloads.push_back(std::move(payload));
    }
    if (!validate_manifest(out->manifest, out->payloads, error)) return false;
    out->format_version = version;
    out->encoded = bytes;
    return true;
}

namespace {

SourceProfile host_source_profile(const portable::SourceProfile &source) {
    SourceProfile result;
    result.profile_id = source.profile_id;
    result.recipe_revision = source.recipe_revision;
    result.expected_sha256 = source.expected_sha256_hex;
    result.expected_size = source.expected_size;
    result.expected_identity = source.expected_identity;
    result.expected_logical_size = source.expected_logical_size;
    result.expected_woven_blocks = source.expected_woven_blocks;
    result.components.reserve(source.components.size());
    for (const portable::ComponentExpectation &component : source.components) {
        result.components.push_back({component.name, component.type, component.index,
                                     component.logical_offset, component.size,
                                     component.expected_crc16, component.manifest_size_hex});
    }
    return result;
}

void append_codes(const portable::CodeList &codes, std::vector<std::string> *out) {
    for (uint8_t i = 0; i < codes.count; i++)
        out->push_back(portable::report_code_text(codes.items[i]));
    if (codes.truncated)
        out->push_back(portable::report_code_text(portable::REPORT_CAPACITY_EXCEEDED));
}

void copy_portable_report(const portable::RecognitionReport &source,
                          RecognitionReport *report) {
    report->level = static_cast<RecognitionLevel>(source.level);
    report->inspection = static_cast<InspectionStatus>(source.inspection);
    report->sha256 = source.sha256;
    report->source_size = source.source_size;
    report->contents = source.contents;
    report->inspection_error = source.inspection_error;
    if (source.selected_profile) {
        if (source.level == portable::RECOGNITION_EXACT_MATCH) {
            report->family_id = source.selected_profile->family_id
                                    ? source.selected_profile->family_id : "";
            report->release_id = source.selected_profile->release_id
                                     ? source.selected_profile->release_id : "";
            report->profile_id = source.selected_profile->source.profile_id
                                     ? source.selected_profile->source.profile_id : "";
        } else if (source.level == portable::RECOGNITION_EXACT_LAYOUT_CANDIDATE) {
            report->family_id = source.selected_profile->family_id
                                    ? source.selected_profile->family_id : "";
        }
    }
    append_codes(source.evidence, &report->evidence);
    if (source.inspection != portable::INSPECTION_VALID_FWSC && source.inspection_error[0])
        report->discrepancies.push_back(source.inspection_error);
    else
        append_codes(source.discrepancies, &report->discrepancies);
}

}  // namespace

SourceProfile sloop_285_profile() {
    return host_source_profile(portable::find_profile("sloop.felucca.2.8.5")->source);
}

SourceProfile transit_014_profile() {
    return host_source_profile(portable::find_profile("transitfm1.0.1.4")->source);
}

SourceProfile felucca_182_profile() {
    return host_source_profile(portable::find_profile("felucca.1.8.2")->source);
}

const std::vector<PackagingProfile> &packaging_profile_registry() {
    static const std::vector<PackagingProfile> registry = [] {
        std::vector<PackagingProfile> result;
        portable::RegistryView shared = portable::profile_registry();
        result.reserve(shared.count);
        for (size_t i = 0; i < shared.count; i++) {
            const portable::Profile &profile = shared.profiles[i];
            PackagingProfile host;
            host.registry_schema_version = profile.registry_schema_version;
            host.profile_schema_version = profile.profile_schema_version;
            host.family_id = profile.family_id;
            host.release_id = profile.release_id;
            host.source = host_source_profile(profile.source);
            host.transformation = profile.transformation;
            host.target_model = profile.target_model;
            host.flash_geometry = profile.flash_geometry;
            host.chip_key = profile.chip_key;
            host.jedec_ids.assign(profile.jedec_ids.begin(), profile.jedec_ids.end());
            for (const portable::PayloadRule &rule : profile.payload_rules)
                host.payload_rules.push_back({rule.payload_id, rule.role, rule.component_index,
                                              rule.source_offset, rule.length, rule.writable});
            for (const portable::Operation &operation : profile.operations)
                host.operations.push_back({operation.id, operation.type, operation.payload_id,
                                           operation.source_start, operation.source_length,
                                           operation.destination_start, operation.destination_length,
                                           operation.target_operation, operation.method});
            for (const portable::Region &region : profile.installation_map)
                host.installation_map.push_back({region.id, region.start, region.length, region.policy});
            for (const portable::Requirement &requirement : profile.unresolved_requirements)
                host.unresolved_requirements.push_back({requirement.id, requirement.required_evidence});
            for (const portable::Field &field : profile.policy_manifest_fields)
                host.policy_manifest_fields.push_back({field.key, field.value});
            host.source_package_name = profile.source_package_name;
            host.provenance_project = profile.provenance_project;
            host.provenance_release = profile.provenance_release;
            host.provenance_review_status = profile.provenance_review_status;
            host.post_install_identity = profile.post_install_identity;
            host.installation_architecture = profile.installation_architecture;
            host.ota_payload_role = profile.ota_payload_role;
            host.simulation_limit = profile.simulation_limit;
            host.builder = profile.offline_packaging_available ? build_profile_package : nullptr;
            result.push_back(std::move(host));
        }
        return result;
    }();
    return registry;
}

const PackagingProfile *find_packaging_profile(const std::string &profile_id) {
    for (const PackagingProfile &profile : packaging_profile_registry()) {
        if (profile.source.profile_id && profile_id == profile.source.profile_id) return &profile;
    }
    return nullptr;
}

bool recognise_firmware(fw::Stream &source, const std::vector<PackagingProfile> &registry,
                        RecognitionReport *report, std::string *error) {
    if (!report) {
        if (error) *error = "no recognition report destination";
        return false;
    }
    *report = RecognitionReport{};
#if 0
    const PackagingProfile *architecture = nullptr;
    for (const PackagingProfile &profile : registry) {
        if (!architecture_matches(profile.source, report->contents)) continue;
        if (architecture && architecture->family_id && profile.family_id &&
            strcmp(architecture->family_id, profile.family_id) != 0) {
            report->discrepancies.push_back(
                "multiple registered families share the observed installation-architecture layout");
            return true;
        }
        architecture = &profile;
    }
    if (architecture) {
        report->level = RECOGNITION_SHARED_ARCHITECTURE_EVIDENCE;
        report->evidence.push_back(
            "component names, types, indexes, offsets and lengths match reviewed architecture evidence");
        report->discrepancies.push_back(
            "identity, logical size and/or exact component CRC fingerprint differs");
        report->discrepancies.push_back(
            "shared architecture evidence does not identify a family or authorise packaging");
    } else {
        report->discrepancies.push_back("no registered family fingerprint is sufficiently supported");
    }
    return true;
#endif
    if (registry.size() > portable::PROFILE_REGISTRY_CAPACITY) {
        if (error) *error = "profile registry exceeds bounded capacity";
        return false;
    }
    portable::Profile profiles[portable::PROFILE_REGISTRY_CAPACITY] = {};
    portable::ComponentExpectation
        components[portable::PROFILE_REGISTRY_CAPACITY][fw::MAX_COMPONENTS] = {};
    for (size_t i = 0; i < registry.size(); i++) {
        const PackagingProfile &host = registry[i];
        if (host.source.components.size() > fw::MAX_COMPONENTS) {
            if (error) *error = "profile component list exceeds bounded capacity";
            return false;
        }
        Digest expected = {};
        if (!host.source.expected_sha256 ||
            !digest_from_hex(host.source.expected_sha256, &expected)) {
            if (error) *error = "profile contains an invalid SHA-256";
            return false;
        }
        for (size_t j = 0; j < host.source.components.size(); j++) {
            const SourceComponentExpectation &item = host.source.components[j];
            components[i][j] = {item.name, item.type, item.index, item.logical_offset,
                                item.size, item.expected_crc16, item.manifest_size_hex};
        }
        profiles[i].family_id = host.family_id;
        profiles[i].release_id = host.release_id;
        profiles[i].source = {host.source.profile_id, host.source.recipe_revision,
                              host.source.expected_sha256, expected, host.source.expected_size,
                              host.source.expected_identity, host.source.expected_logical_size,
                              host.source.expected_woven_blocks,
                              {components[i], host.source.components.size()}};
        profiles[i].offline_packaging_available = host.builder != nullptr;
    }
    portable::RecognitionReport shared_report;
    StreamWorkspace workspace;
    char bounded_error[160] = {};
    bool ok = portable::recognise_firmware(source, {profiles, registry.size()},
                                           &shared_report, &workspace,
                                           bounded_error, sizeof(bounded_error));
    copy_portable_report(shared_report, report);
    if (!ok && error) *error = bounded_error;
    return ok;
}

bool recognise_firmware(fw::Stream &source, RecognitionReport *report, std::string *error) {
    if (!report) {
        if (error) *error = "no recognition report destination";
        return false;
    }
    *report = RecognitionReport{};
    portable::RecognitionReport shared_report;
    StreamWorkspace workspace;
    char bounded_error[160] = {};
    bool ok = portable::recognise_firmware(source, &shared_report, &workspace,
                                           bounded_error, sizeof(bounded_error));
    copy_portable_report(shared_report, report);
    if (!ok && error) *error = bounded_error;
    return ok;
}

const char *recognition_level_name(RecognitionLevel level) {
    return portable::recognition_level_name(static_cast<portable::RecognitionLevel>(level));
}

const char *inspection_status_name(InspectionStatus status) {
    return portable::inspection_status_name(static_cast<portable::InspectionStatus>(status));
}

bool source_identity_matches(const SourceProfile &profile, uint32_t size, const Digest &digest) {
    Digest expected;
    return profile.expected_sha256 && digest_from_hex(profile.expected_sha256, &expected) &&
           size == profile.expected_size && digest_equal(digest, expected);
}

bool build_profile_package_legacy(fw::Stream &source, const PackagingProfile &packaging_profile,
                                  std::vector<uint8_t> *out, std::string *error) {
    const SourceProfile &profile = packaging_profile.source;
    if (!out || !profile.profile_id || !profile.expected_identity || profile.components.empty() ||
        packaging_profile.payload_rules.empty() || packaging_profile.operations.empty()) {
        if (error) *error = "invalid source profile";
        return false;
    }
    Digest source_hash;
    if (!sha256_stream(source, &source_hash, error)) return false;
    if (!source_identity_matches(profile, source.size, source_hash)) {
        if (error) *error = "source package size or SHA-256 is not the exact reviewed release";
        return false;
    }
    fw::PackageContents contents;
    char fw_error[160] = {};
    if (!fw::inspect_components(source, &contents, fw_error, sizeof(fw_error))) {
        if (error) *error = std::string("FWSC/UFW validation failed: ") + fw_error;
        return false;
    }
    if (!structure_matches(profile, contents, nullptr, nullptr)) {
        if (error) *error = "reviewed FWSC identity or component structure does not match the profile";
        return false;
    }
    std::vector<Payload> payloads;
    payloads.reserve(packaging_profile.payload_rules.size());
    for (const PayloadExtractionRule &rule : packaging_profile.payload_rules) {
        if (!rule.payload_id || !rule.role || rule.length == 0 ||
            rule.component_index >= contents.component_count) {
            if (error) *error = "profile contains an invalid bounded payload extraction rule";
            return false;
        }
        Payload payload;
        payload.id = rule.payload_id;
        payload.role = rule.role;
        payload.writable = rule.writable;
        if (!read_component(source, contents, contents.components[rule.component_index],
                            rule.source_offset, rule.length, &payload.data, error)) return false;
        payload.sha256 = sha256(payload.data.data(), payload.data.size());
        payloads.push_back(std::move(payload));
    }

    Manifest manifest;
    auto add = [&](const std::string &key, const std::string &value) {
        return add_field(manifest, key, value, error);
    };
    std::string jedec_ids;
    for (size_t i = 0; i < packaging_profile.jedec_ids.size(); i++) {
        if (i) jedec_ids += ",";
        jedec_ids += hex_number(packaging_profile.jedec_ids[i]);
    }
    std::vector<ProfileRegion> protected_regions;
    for (const ProfileRegion &region : packaging_profile.installation_map) {
        if (region.policy && strcmp(region.policy, "candidate_write") != 0) protected_regions.push_back(region);
    }
    if (!packaging_profile.family_id || !packaging_profile.release_id ||
        !packaging_profile.target_model || packaging_profile.flash_geometry == 0 ||
        packaging_profile.jedec_ids.empty() || protected_regions.empty() ||
        packaging_profile.unresolved_requirements.empty() || packaging_profile.policy_manifest_fields.empty() ||
        !packaging_profile.source_package_name ||
        !packaging_profile.provenance_project || !packaging_profile.provenance_release ||
        !packaging_profile.provenance_review_status || !packaging_profile.post_install_identity) {
        if (error) *error = "incomplete packaging profile manifest metadata";
        return false;
    }
    if (!add("authorization.live_flashing", "denied") ||
        !add("authorization.statement", "NOT AUTHORISED FOR LIVE FLASHING") ||
        !add("authorization.trust_model", "manifest_is_untrusted_input") ||
        !add("firmware.family", packaging_profile.family_id) ||
        !add("firmware.release", packaging_profile.release_id) ||
        !add("fm1pkg.format_version", number(FORMAT_VERSION)) ||
        !add("fm1pkg.manifest_schema", number(MANIFEST_SCHEMA_VERSION)) ||
        !add("hardware.chip_key", hex_number(packaging_profile.chip_key)) ||
        !add("hardware.flash_geometry", hex_number(packaging_profile.flash_geometry)) ||
        !add("hardware.jedec_ids", jedec_ids) ||
        !add("hardware.target_model", packaging_profile.target_model) ||
        (packaging_profile.installation_architecture &&
         !add("installation.architecture", packaging_profile.installation_architecture)) ||
        (packaging_profile.ota_payload_role &&
         !add("installation.ota_payload_role", packaging_profile.ota_payload_role)) ||
        (packaging_profile.simulation_limit &&
         !add("installation.simulation_limit", packaging_profile.simulation_limit)) ||
        !add("package.profile_id", profile.profile_id) ||
        !add("package.purpose", "inspection_and_deterministic_simulation_only") ||
        !add("package.recipe_revision", number(profile.recipe_revision))) return false;
    for (const ProfileField &field : packaging_profile.policy_manifest_fields) {
        if (!field.key || !field.value || !add(field.key, field.value)) return false;
    }
    for (size_t i = 0; i < packaging_profile.operations.size(); i++) {
        const ProfileOperation &operation = packaging_profile.operations[i];
        const std::string prefix = "operation." + number(i) + ".";
        if (!operation.id || !operation.type || !add(prefix + "id", operation.id) ||
            !add(prefix + "type", operation.type)) return false;
        if (strcmp(operation.type, "compare_equal") == 0) {
            if (!operation.payload_id || operation.destination_length == 0 ||
                !add(prefix + "length", hex_number(operation.destination_length)) ||
                !add(prefix + "payload_id", operation.payload_id) ||
                !add(prefix + "target_start", hex_number(operation.destination_start))) return false;
        } else if (strcmp(operation.type, "write") == 0) {
            if (!operation.payload_id || operation.source_length == 0 ||
                operation.destination_length == 0 ||
                !add(prefix + "destination_length", hex_number(operation.destination_length)) ||
                !add(prefix + "destination_start", hex_number(operation.destination_start)) ||
                !add(prefix + "payload_id", operation.payload_id) ||
                !add(prefix + "source_length", hex_number(operation.source_length)) ||
                !add(prefix + "source_start", hex_number(operation.source_start))) return false;
        } else if (strcmp(operation.type, "verify_readback") == 0) {
            if (!operation.target_operation || !operation.method ||
                !add(prefix + "method", operation.method) ||
                !add(prefix + "target_operation", operation.target_operation)) return false;
        } else {
            if (error) *error = "profile contains an unsupported declarative operation";
            return false;
        }
    }
    if (!add("operation.count", number(packaging_profile.operations.size()))) return false;
    for (size_t i = 0; i < payloads.size(); i++) {
        const Payload &payload = payloads[i];
        const std::string prefix = "payload." + number(i) + ".";
        if (!add(prefix + "id", payload.id) || !add(prefix + "role", payload.role) ||
            !add(prefix + "sha256", digest_hex(payload.sha256)) ||
            !add(prefix + "size", number(payload.data.size())) ||
            !add(prefix + "writable", payload.writable ? "true" : "false")) return false;
    }
    if (!add("payload.count", number(payloads.size()))) return false;
    for (size_t i = 0; i < protected_regions.size(); i++) {
        const ProfileRegion &region = protected_regions[i];
        const std::string prefix = "region." + number(i) + ".";
        if (!region.id || !region.policy || !add(prefix + "id", region.id) ||
            !add(prefix + "length", hex_number(region.length)) ||
            !add(prefix + "policy", region.policy) ||
            !add(prefix + "start", hex_number(region.start))) return false;
    }
    if (!add("region.count", number(protected_regions.size()))) return false;
    for (uint16_t i = 0; i < contents.component_count; i++) {
        const fw::ComponentInfo &component = contents.components[i];
        const std::string prefix = "source.component." + number(i) + ".";
        if (!add(prefix + "crc16", hex_number(component.declared_crc)) ||
            !add(prefix + "index", number(component.index)) ||
            !add(prefix + "logical_offset", hex_number(component.logical_offset)) ||
            !add(prefix + "name", component.name) ||
            !add(prefix + "size", profile.components[i].manifest_size_hex
                                      ? hex_number(component.size)
                                      : number(component.size)) ||
            !add(prefix + "type", number(component.type))) return false;
    }
    if (!add("source.component.count", number(contents.component_count)) ||
        !add("source.fwsc_identity", contents.identity) ||
        !add("source.logical_size", number(contents.logical_size)) ||
        !add("source.package_name", packaging_profile.source_package_name) ||
        !add("source.package_sha256", digest_hex(source_hash)) ||
        !add("source.package_size", number(source.size)) ||
        !add("source.provenance.project", packaging_profile.provenance_project) ||
        !add("source.provenance.release", packaging_profile.provenance_release) ||
        !add("source.provenance.review_status", packaging_profile.provenance_review_status)) return false;
    for (size_t i = 0; i < packaging_profile.unresolved_requirements.size(); i++) {
        const ProfileRequirement &requirement = packaging_profile.unresolved_requirements[i];
        const std::string prefix = "unresolved." + number(i) + ".";
        if (!requirement.id || !requirement.required_evidence ||
            !add(prefix + "blocking", "true") || !add(prefix + "id", requirement.id) ||
            !add(prefix + "required_evidence", requirement.required_evidence)) return false;
    }
    if (!add("unresolved.count", number(packaging_profile.unresolved_requirements.size()))) return false;

    return encode_package(manifest, std::move(payloads), out, error);
}

bool build_profile_package(fw::Stream &source, const PackagingProfile &packaging_profile,
                           std::vector<uint8_t> *out, std::string *error) {
    if (!out || !packaging_profile.source.profile_id) {
        if (error) *error = "invalid package output or source profile";
        return false;
    }
    const portable::Profile *shared =
        portable::find_profile(packaging_profile.source.profile_id);
    if (!shared) {
        // Retained compatibility path for host-only synthetic/custom profiles.
        return build_profile_package_legacy(source, packaging_profile, out, error);
    }
    out->clear();
    VectorByteWriter writer(out);
    portable::PackageBuildPlan plan;
    portable::PackageBuilderWorkspace workspace;
    char bounded_error[portable::PACKAGE_ERROR_SIZE] = {};
    const bool ok = portable::build_package(source, *shared, &writer, UINT32_MAX,
                                             &plan, &workspace, bounded_error,
                                             sizeof(bounded_error));
    if (!ok) {
        out->clear();
        if (error) *error = bounded_error;
        return false;
    }
    return true;
}

bool build_sloop_285_package(fw::Stream &source, std::vector<uint8_t> *out,
                             std::string *error) {
    const PackagingProfile *profile = find_packaging_profile("sloop.felucca.2.8.5");
    if (!profile) {
        if (error) *error = "SLOOP 2.8.5 profile is not registered";
        return false;
    }
    return build_profile_package(source, *profile, out, error);
}

bool simulate(const Package &package, const std::vector<uint8_t> &initial_flash,
              std::vector<uint8_t> *result_flash, std::string *error) {
    if (!result_flash || initial_flash.size() != FM1_FLASH_SIZE) {
        if (error) *error = "simulation requires an artificial 1 MiB flash image";
        return false;
    }
    if (!validate_manifest(package.manifest, package.payloads, error)) return false;
    std::string reason;
    if (authorised_for_live_installation(package, &reason)) {
        if (error) *error = "simulation refuses a package claiming live authority";
        return false;
    }
    uint64_t region_count = 0, operation_count = 0;
    const std::string *region_count_text = package.manifest.find("region.count");
    const std::string *operation_count_text = package.manifest.find("operation.count");
    if (!region_count_text || !parse_u64(*region_count_text, &region_count) ||
        !operation_count_text || !parse_u64(*operation_count_text, &operation_count)) {
        if (error) *error = "manifest lacks simulation region or operation declarations";
        return false;
    }
    struct Region { uint64_t start; uint64_t length; std::string policy; };
    std::vector<Region> regions;
    for (uint64_t i = 0; i < region_count; i++) {
        std::string prefix = "region." + number(i) + ".";
        const std::string *start = package.manifest.find(prefix + "start");
        const std::string *length = package.manifest.find(prefix + "length");
        const std::string *policy = package.manifest.find(prefix + "policy");
        Region region{};
        if (!start || !length || !policy || !parse_u64(*start, &region.start) ||
            !parse_u64(*length, &region.length) || region.length == 0 ||
            !range_inside(0, FM1_FLASH_SIZE, region.start, region.length)) {
            if (error) *error = "invalid simulation preservation region";
            return false;
        }
        region.policy = *policy;
        regions.push_back(region);
    }
    *result_flash = initial_flash;
    for (uint64_t i = 0; i < operation_count; i++) {
        std::string prefix = "operation." + number(i) + ".";
        const std::string *type = package.manifest.find(prefix + "type");
        if (!type) {
            if (error) *error = "operation lacks type";
            return false;
        }
        if (*type == "compare_equal") {
            const std::string *payload_id = package.manifest.find(prefix + "payload_id");
            const std::string *target = package.manifest.find(prefix + "target_start");
            const std::string *length = package.manifest.find(prefix + "length");
            uint64_t target_value = 0, length_value = 0;
            const Payload *payload = payload_id ? find_payload(package.payloads, *payload_id) : nullptr;
            if (!payload || !target || !length || !parse_u64(*target, &target_value) ||
                !parse_u64(*length, &length_value) || length_value != payload->data.size() ||
                !range_inside(0, FM1_FLASH_SIZE, target_value, length_value) ||
                memcmp(initial_flash.data() + target_value, payload->data.data(), payload->data.size()) != 0) {
                if (error) *error = "required comparison precondition failed";
                return false;
            }
        } else if (*type == "write") {
            const std::string *payload_id = package.manifest.find(prefix + "payload_id");
            const std::string *source_start = package.manifest.find(prefix + "source_start");
            const std::string *source_length = package.manifest.find(prefix + "source_length");
            const std::string *destination_start = package.manifest.find(prefix + "destination_start");
            const std::string *destination_length = package.manifest.find(prefix + "destination_length");
            uint64_t ss = 0, sl = 0, ds = 0, dl = 0;
            const Payload *payload = payload_id ? find_payload(package.payloads, *payload_id) : nullptr;
            if (!payload || !payload->writable || !source_start || !source_length || !destination_start ||
                !destination_length || !parse_u64(*source_start, &ss) || !parse_u64(*source_length, &sl) ||
                !parse_u64(*destination_start, &ds) || !parse_u64(*destination_length, &dl) || sl != dl ||
                !range_inside(0, payload->data.size(), ss, sl) || !range_inside(0, FM1_FLASH_SIZE, ds, dl)) {
                if (error) *error = "invalid simulated write operation";
                return false;
            }
            for (const Region &region : regions) {
                if (ds < region.start + region.length && region.start < ds + dl) {
                    if (error) *error = "simulated write overlaps a protected or preserved region";
                    return false;
                }
            }
            memcpy(result_flash->data() + ds, payload->data.data() + ss, (size_t)sl);
        } else if (*type == "erase") {
            const std::string *destination_start = package.manifest.find(prefix + "destination_start");
            const std::string *destination_length = package.manifest.find(prefix + "destination_length");
            const std::string *fill = package.manifest.find(prefix + "fill");
            uint64_t ds = 0, dl = 0, fill_value = 0;
            if (!destination_start || !destination_length || !fill ||
                !parse_u64(*destination_start, &ds) || !parse_u64(*destination_length, &dl) ||
                !parse_u64(*fill, &fill_value) || fill_value != 0xFF ||
                !range_inside(0, FM1_FLASH_SIZE, ds, dl)) {
                if (error) *error = "invalid simulated erase operation";
                return false;
            }
            for (const Region &region : regions) {
                if (ds < region.start + region.length && region.start < ds + dl) {
                    if (error) *error = "simulated erase overlaps a protected or preserved region";
                    return false;
                }
            }
            memset(result_flash->data() + ds, 0xFF, (size_t)dl);
        } else if (*type == "verify_readback" || *type == "post_install_check") {
            continue;
        } else {
            if (error) *error = "unsupported simulation operation: " + *type;
            return false;
        }
    }
    for (uint64_t at = 0; at < FM1_FLASH_SIZE; at++) {
        if ((*result_flash)[at] == initial_flash[at]) continue;
        bool permitted = false;
        for (uint64_t i = 0; i < operation_count; i++) {
            std::string prefix = "operation." + number(i) + ".";
            const std::string *type = package.manifest.find(prefix + "type");
            if (!type || (*type != "write" && *type != "erase")) continue;
            uint64_t start = 0, length = 0;
            const std::string *s = package.manifest.find(prefix + "destination_start");
            const std::string *l = package.manifest.find(prefix + "destination_length");
            if (s && l && parse_u64(*s, &start) && parse_u64(*l, &length) &&
                at >= start && at - start < length) permitted = true;
        }
        if (!permitted) {
            if (error) *error = "simulation changed a byte outside candidate write destinations";
            return false;
        }
    }
    return true;
}

bool authorised_for_live_installation(const Package &package, std::string *reason) {
    const std::string *state = package.manifest.find("authorization.live_flashing");
    const std::string *statement = package.manifest.find("authorization.statement");
    const std::string *unresolved = package.manifest.find("unresolved.count");
    if (reason) {
        *reason = "FM1PKG format version 1 is inspection/simulation only; manifest authority is untrusted and live flashing is denied";
        if (!state || *state != "denied" || !statement || !unresolved) {
            *reason += "; package safety declarations are also missing or invalid";
        }
    }
    return false;
}

bool read_file(const char *path, std::vector<uint8_t> *out, std::string *error) {
    if (!path || !out) {
        if (error) *error = "invalid file read request";
        return false;
    }
    FILE *file = fopen(path, "rb");
    if (!file) {
        if (error) *error = std::string("cannot open ") + path;
        return false;
    }
    if (fseek(file, 0, SEEK_END) != 0) { fclose(file); if (error) *error = "file seek failed"; return false; }
    long length = ftell(file);
    if (length < 0 || (unsigned long)length > UINT32_MAX || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file); if (error) *error = "file size is unsupported"; return false;
    }
    out->resize((size_t)length);
    bool ok = out->empty() || fread(out->data(), 1, out->size(), file) == out->size();
    fclose(file);
    if (!ok) { if (error) *error = "file read failed"; return false; }
    return true;
}

bool write_file(const char *path, const std::vector<uint8_t> &data, std::string *error) {
    if (!path) { if (error) *error = "invalid file write request"; return false; }
    FILE *file = fopen(path, "wb");
    if (!file) { if (error) *error = std::string("cannot create ") + path; return false; }
    bool ok = data.empty() || fwrite(data.data(), 1, data.size(), file) == data.size();
    if (fclose(file) != 0) ok = false;
    if (!ok) { if (error) *error = "file write failed"; return false; }
    return true;
}

bool MemoryStream::read_at(uint32_t offset, uint8_t *buf, size_t length) {
    if (offset > bytes_.size() || length > bytes_.size() - offset) return false;
    memcpy(buf, bytes_.data() + offset, length);
    return true;
}

bool VectorByteWriter::write(const uint8_t *data, size_t length) {
    if (!bytes_ || (!data && length != 0) || length > bytes_->max_size() - bytes_->size()) return false;
    if (length == 0) return true;
    bytes_->insert(bytes_->end(), data, data + length);
    return true;
}

uint64_t VectorByteWriter::position() const {
    return bytes_ ? (uint64_t)bytes_->size() : 0;
}

}  // namespace fm1pkg