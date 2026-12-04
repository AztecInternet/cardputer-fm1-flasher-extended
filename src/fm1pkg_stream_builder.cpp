#include "fm1pkg_stream_builder.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace fm1pkg {
namespace portable {
namespace {

static constexpr uint8_t MAGIC[8] = {'F', 'M', '1', 'P', 'K', 'G', '\r', '\n'};
static constexpr uint16_t HEADER_SIZE = 68;
static constexpr uint16_t DIRECTORY_ENTRY_SIZE = 128;
static constexpr uint64_t FM1_FLASH_SIZE = 0x100000;

void set_error(char *error, size_t error_length, const char *format, ...) {
    if (!error || error_length == 0) return;
    va_list args;
    va_start(args, format);
    vsnprintf(error, error_length, format, args);
    va_end(args);
}

bool same_digest(const Digest &left, const Digest &right) {
    return memcmp(left.bytes, right.bytes, sizeof(left.bytes)) == 0;
}

bool digest_from_hex(const char *text, Digest *out) {
    if (!text || !out || strlen(text) != 64) return false;
    Digest digest;
    for (size_t i = 0; i < sizeof(digest.bytes); i++) {
        const auto nibble = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
            return -1;
        };
        const int high = nibble(text[i * 2]);
        const int low = nibble(text[i * 2 + 1]);
        if (high < 0 || low < 0) return false;
        digest.bytes[i] = static_cast<uint8_t>((high << 4) | low);
    }
    *out = digest;
    return true;
}

const PayloadRule *find_payload_rule(const Profile &profile, const char *payload_id) {
    if (!payload_id) return nullptr;
    for (const PayloadRule &rule : profile.payload_rules) {
        if (rule.payload_id && strcmp(rule.payload_id, payload_id) == 0) return &rule;
    }
    return nullptr;
}

bool valid_atom(const char *text, bool key) {
    if (!text || !text[0]) return false;
    for (const unsigned char *at = reinterpret_cast<const unsigned char *>(text); *at; at++) {
        const unsigned char c = *at;
        if (c < 0x20 || c > 0x7e || c == '=' || c == '\r' || c == '\n') return false;
        if (key && !(c == '.' || c == '_' || c == '-' ||
                     (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') ||
                     (c >= 'a' && c <= 'z'))) return false;
    }
    return true;
}

bool align16(uint64_t value, uint64_t *out) {
    if (!out || value > UINT64_MAX - 15) return false;
    *out = (value + 15) & ~UINT64_C(15);
    return true;
}

bool add_u64(uint64_t left, uint64_t right, uint64_t *out) {
    if (!out || left > UINT64_MAX - right) return false;
    *out = left + right;
    return true;
}

bool write_checked(ByteWriter *writer, const uint8_t *data, size_t length,
                   uint64_t output_capacity, char *error, size_t error_length) {
    if (!writer || (!data && length != 0)) {
        set_error(error, error_length, "invalid package writer request");
        return false;
    }
    const uint64_t before = writer->position();
    if (before > output_capacity || length > output_capacity - before ||
        before > UINT64_MAX - length) {
        set_error(error, error_length, "package output capacity exceeded");
        return false;
    }
    if (!writer->write(data, length)) {
        set_error(error, error_length, "package output write failed after %llu bytes",
                  static_cast<unsigned long long>(before));
        return false;
    }
    if (writer->position() != before + length) {
        set_error(error, error_length, "package output position mismatch after %llu bytes",
                  static_cast<unsigned long long>(before));
        return false;
    }
    return true;
}

bool write_zeros(ByteWriter *writer, uint64_t length, uint64_t output_capacity,
                 char *error, size_t error_length) {
    static const uint8_t ZEROS[16] = {};
    while (length > 0) {
        const size_t take = length < sizeof(ZEROS) ? static_cast<size_t>(length) : sizeof(ZEROS);
        if (!write_checked(writer, ZEROS, take, output_capacity, error, error_length)) return false;
        length -= take;
    }
    return true;
}

void put16(uint8_t *out, size_t at, uint16_t value) {
    out[at] = static_cast<uint8_t>(value);
    out[at + 1] = static_cast<uint8_t>(value >> 8);
}

void put32(uint8_t *out, size_t at, uint32_t value) {
    for (size_t i = 0; i < 4; i++) out[at + i] = static_cast<uint8_t>(value >> (i * 8));
}

void put64(uint8_t *out, size_t at, uint64_t value) {
    for (size_t i = 0; i < 8; i++) out[at + i] = static_cast<uint8_t>(value >> (i * 8));
}

const char *arena_text(const PackageBuilderWorkspace &workspace, uint16_t offset) {
    return workspace.manifest_arena + offset;
}

bool add_field(PackageBuilderWorkspace *workspace, PackageBuildPlan *plan,
               const char *key, const char *value, char *error, size_t error_length) {
    if (!workspace || !plan || !valid_atom(key, true) || !valid_atom(value, false)) {
        set_error(error, error_length, "manifest keys and values must be printable single-line ASCII");
        return false;
    }
    if (plan->field_count >= PACKAGE_MAX_MANIFEST_FIELDS) {
        set_error(error, error_length, "manifest field capacity exceeded");
        return false;
    }
    const size_t key_length = strlen(key);
    const size_t value_length = strlen(value);
    if (key_length > UINT16_MAX || value_length > UINT16_MAX ||
        workspace->manifest_arena_used > PACKAGE_MANIFEST_ARENA_SIZE ||
        key_length + 1 > PACKAGE_MANIFEST_ARENA_SIZE - workspace->manifest_arena_used) {
        set_error(error, error_length, "manifest text capacity exceeded");
        return false;
    }
    const size_t key_offset = workspace->manifest_arena_used;
    memcpy(workspace->manifest_arena + key_offset, key, key_length + 1);
    workspace->manifest_arena_used += key_length + 1;
    if (value_length + 1 > PACKAGE_MANIFEST_ARENA_SIZE - workspace->manifest_arena_used) {
        set_error(error, error_length, "manifest text capacity exceeded");
        return false;
    }
    const size_t value_offset = workspace->manifest_arena_used;
    memcpy(workspace->manifest_arena + value_offset, value, value_length + 1);
    workspace->manifest_arena_used += value_length + 1;
    PackageManifestField &field = workspace->fields[plan->field_count];
    field.key_offset = static_cast<uint16_t>(key_offset);
    field.key_length = static_cast<uint16_t>(key_length);
    field.value_offset = static_cast<uint16_t>(value_offset);
    field.value_length = static_cast<uint16_t>(value_length);
    workspace->field_order[plan->field_count] = plan->field_count;
    plan->field_count++;
    return true;
}

bool add_number(PackageBuilderWorkspace *workspace, PackageBuildPlan *plan,
                const char *key, uint64_t value, bool hexadecimal,
                char *error, size_t error_length) {
    char text[32];
    snprintf(text, sizeof(text), hexadecimal ? "0x%llX" : "%llu",
             static_cast<unsigned long long>(value));
    return add_field(workspace, plan, key, text, error, error_length);
}

bool indexed_key(char *out, size_t out_length, const char *group, size_t index,
                 const char *name, char *error, size_t error_length) {
    const int written = snprintf(out, out_length, "%s.%u.%s", group,
                                 static_cast<unsigned>(index), name);
    if (written < 0 || static_cast<size_t>(written) >= out_length) {
        set_error(error, error_length, "manifest key is too long");
        return false;
    }
    return true;
}

bool add_indexed_field(PackageBuilderWorkspace *workspace, PackageBuildPlan *plan,
                       const char *group, size_t index, const char *name,
                       const char *value, char *error, size_t error_length) {
    char key[64];
    return indexed_key(key, sizeof(key), group, index, name, error, error_length) &&
           add_field(workspace, plan, key, value, error, error_length);
}

bool add_indexed_number(PackageBuilderWorkspace *workspace, PackageBuildPlan *plan,
                        const char *group, size_t index, const char *name,
                        uint64_t value, bool hexadecimal,
                        char *error, size_t error_length) {
    char key[64];
    return indexed_key(key, sizeof(key), group, index, name, error, error_length) &&
           add_number(workspace, plan, key, value, hexadecimal, error, error_length);
}

void digest_hex(const Digest &digest, char out[65]) {
    static const char HEX[] = "0123456789abcdef";
    for (size_t i = 0; i < sizeof(digest.bytes); i++) {
        out[i * 2] = HEX[digest.bytes[i] >> 4];
        out[i * 2 + 1] = HEX[digest.bytes[i] & 15];
    }
    out[64] = 0;
}

int compare_fields(const PackageBuilderWorkspace &workspace, uint16_t left, uint16_t right) {
    return strcmp(arena_text(workspace, workspace.fields[left].key_offset),
                  arena_text(workspace, workspace.fields[right].key_offset));
}

bool sort_and_hash_manifest(PackageBuilderWorkspace *workspace, PackageBuildPlan *plan,
                            char *error, size_t error_length) {
    for (uint16_t i = 1; i < plan->field_count; i++) {
        const uint16_t item = workspace->field_order[i];
        uint16_t at = i;
        while (at > 0 && compare_fields(*workspace, item, workspace->field_order[at - 1]) < 0) {
            workspace->field_order[at] = workspace->field_order[at - 1];
            at--;
        }
        workspace->field_order[at] = item;
    }
    Sha256Context hash;
    sha256_init(&hash);
    uint64_t size = 0;
    for (uint16_t i = 0; i < plan->field_count; i++) {
        const PackageManifestField &field = workspace->fields[workspace->field_order[i]];
        if (i > 0 && compare_fields(*workspace, workspace->field_order[i - 1],
                                    workspace->field_order[i]) == 0) {
            set_error(error, error_length, "duplicate manifest key: %s",
                      arena_text(*workspace, field.key_offset));
            return false;
        }
        const uint64_t line_size = static_cast<uint64_t>(field.key_length) + 1 +
                                   field.value_length + 1;
        if (!add_u64(size, line_size, &size) || size > UINT32_MAX ||
            !sha256_update(&hash,
                           reinterpret_cast<const uint8_t *>(arena_text(*workspace, field.key_offset)),
                           field.key_length) ||
            !sha256_update(&hash, reinterpret_cast<const uint8_t *>("="), 1) ||
            !sha256_update(&hash,
                           reinterpret_cast<const uint8_t *>(arena_text(*workspace, field.value_offset)),
                           field.value_length) ||
            !sha256_update(&hash, reinterpret_cast<const uint8_t *>("\n"), 1)) {
            set_error(error, error_length, "manifest size or hash overflow");
            return false;
        }
    }
    if (!sha256_finish(&hash, &plan->manifest_sha256)) {
        set_error(error, error_length, "manifest SHA-256 failed");
        return false;
    }
    plan->manifest_size = static_cast<uint32_t>(size);
    return true;
}

bool validate_profile(const Profile &profile, char *error, size_t error_length) {
    Digest textual_digest;
    if (profile.registry_schema_version != 1 || profile.profile_schema_version != 1 ||
        !profile.offline_packaging_available || !valid_atom(profile.family_id, false) ||
        !valid_atom(profile.release_id, false) || !valid_atom(profile.source.profile_id, false) ||
        !profile.source.expected_sha256_hex || !profile.source.expected_identity ||
        profile.source.expected_size == 0 || profile.source.expected_logical_size == 0 ||
        profile.source.expected_woven_blocks == 0 || profile.source.components.empty() ||
        !profile.source.components.data ||
        profile.source.components.size() > fw::MAX_COMPONENTS ||
        !profile.target_model || profile.flash_geometry == 0 || profile.flash_geometry != FM1_FLASH_SIZE ||
        profile.jedec_ids.empty() || !profile.jedec_ids.data ||
        profile.payload_rules.empty() || !profile.payload_rules.data ||
        profile.payload_rules.size() > PACKAGE_MAX_PAYLOADS || profile.operations.empty() ||
        !profile.operations.data || profile.operations.size() > 64 ||
        profile.installation_map.empty() || !profile.installation_map.data ||
        profile.installation_map.size() > 64 || profile.unresolved_requirements.empty() ||
        !profile.unresolved_requirements.data ||
        (profile.policy_manifest_fields.size() != 0 && !profile.policy_manifest_fields.data) ||
        !profile.source_package_name || !profile.provenance_project ||
        !profile.provenance_release || !profile.provenance_review_status ||
        !profile.post_install_identity) {
        set_error(error, error_length, "incomplete or unsupported packaging profile");
        return false;
    }
    if (!digest_from_hex(profile.source.expected_sha256_hex, &textual_digest) ||
        !same_digest(textual_digest, profile.source.expected_sha256)) {
        set_error(error, error_length, "profile contains inconsistent source SHA-256 metadata");
        return false;
    }
    for (size_t i = 0; i < profile.payload_rules.size(); i++) {
        const PayloadRule &rule = profile.payload_rules[i];
        if (!valid_atom(rule.payload_id, true) || !valid_atom(rule.role, true) ||
            strlen(rule.payload_id) >= 32 || strlen(rule.role) >= 32 || rule.length == 0 ||
            rule.component_index >= profile.source.components.size() ||
            rule.source_offset > profile.source.components[rule.component_index].size ||
            rule.length > profile.source.components[rule.component_index].size - rule.source_offset) {
            set_error(error, error_length, "profile contains an invalid bounded payload extraction rule");
            return false;
        }
        for (size_t earlier = 0; earlier < i; earlier++) {
            if (strcmp(profile.payload_rules[earlier].payload_id, rule.payload_id) == 0) {
                set_error(error, error_length, "profile contains a duplicate payload id");
                return false;
            }
        }
    }
    size_t protected_regions = 0;
    for (const Region &region : profile.installation_map) {
        if (!region.id || !region.policy || region.length == 0 ||
            region.start > profile.flash_geometry ||
            region.length > profile.flash_geometry - region.start ||
            (strcmp(region.policy, "candidate_write") != 0 &&
             strcmp(region.policy, "protected") != 0 &&
             strcmp(region.policy, "preserve") != 0 &&
             strcmp(region.policy, "preserve_pending_resolution") != 0)) {
            set_error(error, error_length, "profile contains an invalid installation region");
            return false;
        }
        if (strcmp(region.policy, "candidate_write") != 0) protected_regions++;
    }
    if (protected_regions == 0) {
        set_error(error, error_length, "profile contains no protected or preserved regions");
        return false;
    }
    for (const Operation &operation : profile.operations) {
        if (!valid_atom(operation.id, true) || !operation.type ||
            (strcmp(operation.type, "compare_equal") != 0 &&
             strcmp(operation.type, "write") != 0 &&
             strcmp(operation.type, "verify_readback") != 0)) {
            set_error(error, error_length, "profile contains an unsupported declarative operation");
            return false;
        }
        for (const Operation &earlier : profile.operations) {
            if (&earlier == &operation) break;
            if (earlier.id && strcmp(earlier.id, operation.id) == 0) {
                set_error(error, error_length, "profile contains a duplicate operation id");
                return false;
            }
        }
        if (strcmp(operation.type, "compare_equal") == 0) {
            const PayloadRule *payload = find_payload_rule(profile, operation.payload_id);
            if (!payload || payload->writable || operation.destination_length == 0 ||
                operation.destination_length != payload->length ||
                operation.destination_start > profile.flash_geometry ||
                operation.destination_length > profile.flash_geometry - operation.destination_start) {
                set_error(error, error_length, "profile contains an invalid comparison operation");
                return false;
            }
        } else if (strcmp(operation.type, "write") == 0) {
            const PayloadRule *payload = find_payload_rule(profile, operation.payload_id);
            if (!payload || !payload->writable || operation.source_length == 0 ||
                operation.source_length != operation.destination_length ||
                operation.source_start > payload->length ||
                operation.source_length > payload->length - operation.source_start ||
                operation.destination_start > profile.flash_geometry ||
                operation.destination_length > profile.flash_geometry - operation.destination_start) {
                set_error(error, error_length, "profile contains an invalid write operation");
                return false;
            }
            for (const Region &region : profile.installation_map) {
                if (strcmp(region.policy, "candidate_write") != 0 &&
                    operation.destination_start < region.start + region.length &&
                    region.start < operation.destination_start + operation.destination_length) {
                    set_error(error, error_length, "profile write overlaps a protected or preserved region");
                    return false;
                }
            }
        } else {
            const Operation *target = nullptr;
            for (const Operation &earlier : profile.operations) {
                if (&earlier == &operation) break;
                if (earlier.id && operation.target_operation &&
                    strcmp(earlier.id, operation.target_operation) == 0) {
                    target = &earlier;
                    break;
                }
            }
            if (!target || !target->type || strcmp(target->type, "write") != 0 ||
                !valid_atom(operation.method, true)) {
                set_error(error, error_length, "profile contains an invalid verification operation");
                return false;
            }
        }
    }
    return true;
}

bool add_manifest_fields(const Profile &profile, PackageBuildPlan *plan,
                         PackageBuilderWorkspace *workspace,
                         char *error, size_t error_length) {
    char text[256];
    char hash[65];
    if (!add_field(workspace, plan, "authorization.live_flashing", "denied", error, error_length) ||
        !add_field(workspace, plan, "authorization.statement", "NOT AUTHORISED FOR LIVE FLASHING", error, error_length) ||
        !add_field(workspace, plan, "authorization.trust_model", "manifest_is_untrusted_input", error, error_length) ||
        !add_field(workspace, plan, "firmware.family", profile.family_id, error, error_length) ||
        !add_field(workspace, plan, "firmware.release", profile.release_id, error, error_length) ||
        !add_number(workspace, plan, "fm1pkg.format_version", PACKAGE_FORMAT_VERSION, false, error, error_length) ||
        !add_number(workspace, plan, "fm1pkg.manifest_schema", PACKAGE_MANIFEST_SCHEMA, false, error, error_length) ||
        !add_number(workspace, plan, "hardware.chip_key", profile.chip_key, true, error, error_length) ||
        !add_number(workspace, plan, "hardware.flash_geometry", profile.flash_geometry, true, error, error_length)) return false;

    size_t used = 0;
    text[0] = 0;
    for (size_t i = 0; i < profile.jedec_ids.size(); i++) {
        const int written = snprintf(text + used, sizeof(text) - used, i ? ",0x%llX" : "0x%llX",
                                     static_cast<unsigned long long>(profile.jedec_ids[i]));
        if (written < 0 || static_cast<size_t>(written) >= sizeof(text) - used) {
            set_error(error, error_length, "JEDEC id manifest value is too long");
            return false;
        }
        used += static_cast<size_t>(written);
    }
    if (!add_field(workspace, plan, "hardware.jedec_ids", text, error, error_length) ||
        !add_field(workspace, plan, "hardware.target_model", profile.target_model, error, error_length) ||
        (profile.installation_architecture &&
         !add_field(workspace, plan, "installation.architecture", profile.installation_architecture, error, error_length)) ||
        (profile.ota_payload_role &&
         !add_field(workspace, plan, "installation.ota_payload_role", profile.ota_payload_role, error, error_length)) ||
        (profile.simulation_limit &&
         !add_field(workspace, plan, "installation.simulation_limit", profile.simulation_limit, error, error_length)) ||
        !add_field(workspace, plan, "package.profile_id", profile.source.profile_id, error, error_length) ||
        !add_field(workspace, plan, "package.purpose", "inspection_and_deterministic_simulation_only", error, error_length) ||
        !add_number(workspace, plan, "package.recipe_revision", profile.source.recipe_revision, false, error, error_length)) return false;

    for (const Field &field : profile.policy_manifest_fields) {
        if (!add_field(workspace, plan, field.key, field.value, error, error_length)) return false;
    }
    for (size_t i = 0; i < profile.operations.size(); i++) {
        const Operation &operation = profile.operations[i];
        if (!add_indexed_field(workspace, plan, "operation", i, "id", operation.id, error, error_length) ||
            !add_indexed_field(workspace, plan, "operation", i, "type", operation.type, error, error_length)) return false;
        if (strcmp(operation.type, "compare_equal") == 0) {
            if (!operation.payload_id || operation.destination_length == 0 ||
                !add_indexed_number(workspace, plan, "operation", i, "length", operation.destination_length, true, error, error_length) ||
                !add_indexed_field(workspace, plan, "operation", i, "payload_id", operation.payload_id, error, error_length) ||
                !add_indexed_number(workspace, plan, "operation", i, "target_start", operation.destination_start, true, error, error_length)) return false;
        } else if (strcmp(operation.type, "write") == 0) {
            if (!operation.payload_id || operation.source_length == 0 || operation.destination_length == 0 ||
                !add_indexed_number(workspace, plan, "operation", i, "destination_length", operation.destination_length, true, error, error_length) ||
                !add_indexed_number(workspace, plan, "operation", i, "destination_start", operation.destination_start, true, error, error_length) ||
                !add_indexed_field(workspace, plan, "operation", i, "payload_id", operation.payload_id, error, error_length) ||
                !add_indexed_number(workspace, plan, "operation", i, "source_length", operation.source_length, true, error, error_length) ||
                !add_indexed_number(workspace, plan, "operation", i, "source_start", operation.source_start, true, error, error_length)) return false;
        } else if (strcmp(operation.type, "verify_readback") == 0) {
            if (!operation.target_operation || !operation.method ||
                !add_indexed_field(workspace, plan, "operation", i, "method", operation.method, error, error_length) ||
                !add_indexed_field(workspace, plan, "operation", i, "target_operation", operation.target_operation, error, error_length)) return false;
        }
    }
    if (!add_number(workspace, plan, "operation.count", profile.operations.size(), false, error, error_length)) return false;

    for (size_t i = 0; i < plan->payload_count; i++) {
        const PayloadRule &rule = *workspace->payloads[i].rule;
        digest_hex(workspace->payloads[i].sha256, hash);
        if (!add_indexed_field(workspace, plan, "payload", i, "id", rule.payload_id, error, error_length) ||
            !add_indexed_field(workspace, plan, "payload", i, "role", rule.role, error, error_length) ||
            !add_indexed_field(workspace, plan, "payload", i, "sha256", hash, error, error_length) ||
            !add_indexed_number(workspace, plan, "payload", i, "size", rule.length, false, error, error_length) ||
            !add_indexed_field(workspace, plan, "payload", i, "writable", rule.writable ? "true" : "false", error, error_length)) return false;
    }
    if (!add_number(workspace, plan, "payload.count", plan->payload_count, false, error, error_length)) return false;

    size_t protected_index = 0;
    for (const Region &region : profile.installation_map) {
        if (strcmp(region.policy, "candidate_write") == 0) continue;
        if (!add_indexed_field(workspace, plan, "region", protected_index, "id", region.id, error, error_length) ||
            !add_indexed_number(workspace, plan, "region", protected_index, "length", region.length, true, error, error_length) ||
            !add_indexed_field(workspace, plan, "region", protected_index, "policy", region.policy, error, error_length) ||
            !add_indexed_number(workspace, plan, "region", protected_index, "start", region.start, true, error, error_length)) return false;
        protected_index++;
    }
    if (!add_number(workspace, plan, "region.count", protected_index, false, error, error_length)) return false;

    for (size_t i = 0; i < profile.source.components.size(); i++) {
        const ComponentExpectation &component = profile.source.components[i];
        if (!add_indexed_number(workspace, plan, "source.component", i, "crc16", component.expected_crc16, true, error, error_length) ||
            !add_indexed_number(workspace, plan, "source.component", i, "index", component.index, false, error, error_length) ||
            !add_indexed_number(workspace, plan, "source.component", i, "logical_offset", component.logical_offset, true, error, error_length) ||
            !add_indexed_field(workspace, plan, "source.component", i, "name", component.name, error, error_length) ||
            !add_indexed_number(workspace, plan, "source.component", i, "size", component.size,
                                component.manifest_size_hex, error, error_length) ||
            !add_indexed_number(workspace, plan, "source.component", i, "type", component.type, false, error, error_length)) return false;
    }
    digest_hex(plan->source_sha256, hash);
    if (!add_number(workspace, plan, "source.component.count", profile.source.components.size(), false, error, error_length) ||
        !add_field(workspace, plan, "source.fwsc_identity", profile.source.expected_identity, error, error_length) ||
        !add_number(workspace, plan, "source.logical_size", profile.source.expected_logical_size, false, error, error_length) ||
        !add_field(workspace, plan, "source.package_name", profile.source_package_name, error, error_length) ||
        !add_field(workspace, plan, "source.package_sha256", hash, error, error_length) ||
        !add_number(workspace, plan, "source.package_size", profile.source.expected_size, false, error, error_length) ||
        !add_field(workspace, plan, "source.provenance.project", profile.provenance_project, error, error_length) ||
        !add_field(workspace, plan, "source.provenance.release", profile.provenance_release, error, error_length) ||
        !add_field(workspace, plan, "source.provenance.review_status", profile.provenance_review_status, error, error_length)) return false;

    for (size_t i = 0; i < profile.unresolved_requirements.size(); i++) {
        const Requirement &requirement = profile.unresolved_requirements[i];
        if (!requirement.id || !requirement.required_evidence ||
            !add_indexed_field(workspace, plan, "unresolved", i, "blocking", "true", error, error_length) ||
            !add_indexed_field(workspace, plan, "unresolved", i, "id", requirement.id, error, error_length) ||
            !add_indexed_field(workspace, plan, "unresolved", i, "required_evidence", requirement.required_evidence, error, error_length)) return false;
    }
    return add_number(workspace, plan, "unresolved.count", profile.unresolved_requirements.size(), false, error, error_length);
}

bool write_manifest(const PackageBuildPlan &plan, PackageBuilderWorkspace *workspace,
                    ByteWriter *writer, uint64_t output_capacity,
                    char *error, size_t error_length) {
    static const uint8_t EQUALS = '=';
    static const uint8_t NEWLINE = '\n';
    for (uint16_t i = 0; i < plan.field_count; i++) {
        const PackageManifestField &field = workspace->fields[workspace->field_order[i]];
        if (!write_checked(writer, reinterpret_cast<const uint8_t *>(arena_text(*workspace, field.key_offset)),
                           field.key_length, output_capacity, error, error_length) ||
            !write_checked(writer, &EQUALS, 1, output_capacity, error, error_length) ||
            !write_checked(writer, reinterpret_cast<const uint8_t *>(arena_text(*workspace, field.value_offset)),
                           field.value_length, output_capacity, error, error_length) ||
            !write_checked(writer, &NEWLINE, 1, output_capacity, error, error_length)) return false;
    }
    return true;
}

}  // namespace

bool prepare_package(fw::Stream &source, const Profile &profile,
                     PackageBuildPlan *plan, PackageBuilderWorkspace *workspace,
                     char *error, size_t error_length) {
    if (!plan || !workspace) {
        set_error(error, error_length, "no package plan destination or workspace");
        return false;
    }
    *plan = PackageBuildPlan{};
    workspace->manifest_arena_used = 0;
    workspace->generation++;
    if (workspace->generation == 0) workspace->generation = 1;
    if (!validate_profile(profile, error, error_length)) return false;

    if (!recognise_firmware(source, {&profile, 1}, &workspace->recognition,
                            &workspace->stream, error, error_length)) return false;
    if (workspace->recognition.level != RECOGNITION_EXACT_MATCH ||
        workspace->recognition.selected_profile != &profile) {
        set_error(error, error_length, "source is not the exact registered profile release");
        return false;
    }
    plan->profile = &profile;
    plan->workspace_generation = workspace->generation;
    plan->source_sha256 = workspace->recognition.sha256;
    plan->payload_count = static_cast<uint16_t>(profile.payload_rules.size());

    for (size_t i = 0; i < profile.payload_rules.size(); i++) {
        const PayloadRule &rule = profile.payload_rules[i];
        const fw::ComponentInfo &component = workspace->recognition.contents.components[rule.component_index];
        workspace->payloads[i].rule = &rule;
        if (!process_ufw_component_range(source,
                                         workspace->recognition.contents.ufw_woven_blocks,
                                         workspace->recognition.contents.logical_size,
                                         component.logical_offset, component.size,
                                         rule.source_offset, rule.length, nullptr,
                                         &workspace->payloads[i].sha256, &workspace->stream,
                                         error, error_length)) return false;
    }
    if (!add_manifest_fields(profile, plan, workspace,
                             error, error_length) ||
        !sort_and_hash_manifest(workspace, plan, error, error_length)) return false;

    plan->directory_offset = HEADER_SIZE + static_cast<uint64_t>(plan->manifest_size);
    const uint64_t directory_size =
        static_cast<uint64_t>(plan->payload_count) * DIRECTORY_ENTRY_SIZE;
    uint64_t directory_end = 0;
    if (!add_u64(plan->directory_offset, directory_size, &directory_end) ||
        !align16(directory_end, &plan->data_offset)) {
        set_error(error, error_length, "package directory offset overflow");
        return false;
    }
    uint64_t current = plan->data_offset;
    for (size_t i = 0; i < plan->payload_count; i++) {
        workspace->payloads[i].data_offset = current;
        uint64_t end = 0;
        if (!add_u64(current, workspace->payloads[i].rule->length, &end) ||
            !align16(end, &current)) {
            set_error(error, error_length, "package payload offset overflow");
            return false;
        }
    }
    if (current > UINT32_MAX) {
        set_error(error, error_length, "package is too large for format version 1");
        return false;
    }
    plan->total_size = current;
    plan->prepared = true;
    return true;
}

bool write_prepared_package(fw::Stream &source, const PackageBuildPlan &plan,
                            PackageBuilderWorkspace *workspace, ByteWriter *writer,
                            uint64_t output_capacity, char *error, size_t error_length) {
    if (!plan.prepared || !plan.profile || !workspace || !writer ||
        plan.workspace_generation == 0 ||
        plan.workspace_generation != workspace->generation) {
        set_error(error, error_length, "package plan is not prepared");
        return false;
    }
    if (writer->position() != 0) {
        set_error(error, error_length, "package writer must begin at position zero");
        return false;
    }
    if (output_capacity < plan.total_size) {
        set_error(error, error_length, "package output capacity is too small");
        return false;
    }
    Digest current_source;
    if (!hash_stream(source, &current_source, &workspace->stream, error, error_length) ||
        !same_digest(current_source, plan.source_sha256) || source.size != plan.profile->source.expected_size) {
        set_error(error, error_length, "source changed after package metadata preparation");
        return false;
    }

    uint8_t header[HEADER_SIZE] = {};
    memcpy(header, MAGIC, sizeof(MAGIC));
    put16(header, 8, PACKAGE_FORMAT_VERSION);
    put16(header, 10, HEADER_SIZE);
    put32(header, 12, plan.manifest_size);
    put16(header, 16, plan.payload_count);
    put16(header, 18, DIRECTORY_ENTRY_SIZE);
    put64(header, 20, plan.directory_offset);
    put64(header, 28, plan.total_size);
    memcpy(header + 36, plan.manifest_sha256.bytes, sizeof(plan.manifest_sha256.bytes));
    if (!write_checked(writer, header, sizeof(header), output_capacity, error, error_length) ||
        !write_manifest(plan, workspace, writer, output_capacity, error, error_length)) return false;

    for (size_t i = 0; i < plan.payload_count; i++) {
        uint8_t entry[DIRECTORY_ENTRY_SIZE] = {};
        const PackagePayloadMetadata &metadata = workspace->payloads[i];
        memcpy(entry, metadata.rule->payload_id, strlen(metadata.rule->payload_id));
        memcpy(entry + 32, metadata.rule->role, strlen(metadata.rule->role));
        put64(entry, 64, metadata.data_offset);
        put64(entry, 72, metadata.rule->length);
        memcpy(entry + 80, metadata.sha256.bytes, sizeof(metadata.sha256.bytes));
        put32(entry, 112, metadata.rule->writable ? 1u : 0u);
        if (!write_checked(writer, entry, sizeof(entry), output_capacity, error, error_length)) return false;
    }
    if (writer->position() > plan.data_offset ||
        !write_zeros(writer, plan.data_offset - writer->position(), output_capacity, error, error_length)) return false;

    for (size_t i = 0; i < plan.payload_count; i++) {
        const PackagePayloadMetadata &metadata = workspace->payloads[i];
        const fw::ComponentInfo &component =
            workspace->recognition.contents.components[metadata.rule->component_index];
        if (writer->position() != metadata.data_offset) {
            set_error(error, error_length, "package payload output position mismatch");
            return false;
        }
        Digest written_hash;
        if (!process_ufw_component_range(source,
                                         workspace->recognition.contents.ufw_woven_blocks,
                                         workspace->recognition.contents.logical_size,
                                         component.logical_offset, component.size,
                                         metadata.rule->source_offset, metadata.rule->length,
                                         writer, &written_hash, &workspace->stream,
                                         error, error_length)) {
            if (writer->position() > 0 && error && error_length > 0) {
                char detail[PACKAGE_ERROR_SIZE];
                snprintf(detail, sizeof(detail), "%s", error);
                set_error(error, error_length, "partial package output after %llu bytes: %s",
                          static_cast<unsigned long long>(writer->position()), detail);
            }
            return false;
        }
        if (!same_digest(written_hash, metadata.sha256)) {
            set_error(error, error_length, "partial package output: payload changed during generation");
            return false;
        }
        uint64_t aligned = 0;
        if (!align16(writer->position(), &aligned) || aligned > plan.total_size ||
            !write_zeros(writer, aligned - writer->position(), output_capacity, error, error_length)) return false;
    }
    if (writer->position() != plan.total_size) {
        set_error(error, error_length, "package output size mismatch");
        return false;
    }
    return true;
}

bool build_package(fw::Stream &source, const Profile &profile, ByteWriter *writer,
                   uint64_t output_capacity, PackageBuildPlan *plan,
                   PackageBuilderWorkspace *workspace,
                   char *error, size_t error_length) {
    if (!prepare_package(source, profile, plan, workspace, error, error_length)) return false;
    return write_prepared_package(source, *plan, workspace, writer, output_capacity,
                                  error, error_length);
}

}  // namespace portable
}  // namespace fm1pkg