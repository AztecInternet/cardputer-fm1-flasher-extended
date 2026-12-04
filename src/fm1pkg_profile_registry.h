#pragma once

#include <stddef.h>
#include <stdint.h>

#include "fm1pkg_io.h"

namespace fm1pkg {
namespace portable {

template <typename T>
struct ArrayView {
    const T *data = nullptr;
    size_t count = 0;

    constexpr const T *begin() const { return data; }
    constexpr const T *end() const { return data ? data + count : data; }
    constexpr size_t size() const { return count; }
    constexpr bool empty() const { return count == 0; }
    constexpr const T &operator[](size_t index) const { return data[index]; }
};

struct ComponentExpectation {
    const char *name;
    uint16_t type;
    uint16_t index;
    uint32_t logical_offset;
    uint32_t size;
    uint16_t expected_crc16;
    bool manifest_size_hex;
};

struct PayloadRule {
    const char *payload_id;
    const char *role;
    uint16_t component_index;
    uint32_t source_offset;
    uint32_t length;
    bool writable;
};

struct Operation {
    const char *id;
    const char *type;
    const char *payload_id;
    uint32_t source_start;
    uint32_t source_length;
    uint32_t destination_start;
    uint32_t destination_length;
    const char *target_operation;
    const char *method;
};

struct Region {
    const char *id;
    uint32_t start;
    uint32_t length;
    const char *policy;
};

struct Requirement {
    const char *id;
    const char *required_evidence;
};

struct Field {
    const char *key;
    const char *value;
};

struct SourceProfile {
    const char *profile_id;
    uint32_t recipe_revision;
    const char *expected_sha256_hex;
    Digest expected_sha256;
    uint32_t expected_size;
    const char *expected_identity;
    uint32_t expected_logical_size;
    uint32_t expected_woven_blocks;
    ArrayView<ComponentExpectation> components;
};

struct Profile {
    uint32_t registry_schema_version;
    uint32_t profile_schema_version;
    const char *family_id;
    const char *release_id;
    SourceProfile source;
    const char *transformation;
    const char *target_model;
    uint32_t flash_geometry;
    uint16_t chip_key;
    ArrayView<uint32_t> jedec_ids;
    ArrayView<PayloadRule> payload_rules;
    ArrayView<Operation> operations;
    ArrayView<Region> installation_map;
    ArrayView<Requirement> unresolved_requirements;
    ArrayView<Field> policy_manifest_fields;
    const char *source_package_name;
    const char *provenance_project;
    const char *provenance_release;
    const char *provenance_review_status;
    const char *post_install_identity;
    const char *installation_architecture;
    const char *ota_payload_role;
    const char *simulation_limit;
    bool offline_packaging_available;
};

static constexpr size_t PROFILE_REGISTRY_CAPACITY = 8;

struct RegistryView {
    const Profile *profiles = nullptr;
    size_t count = 0;
};

RegistryView profile_registry();
const Profile *find_profile(const char *profile_id);

}  // namespace portable
}  // namespace fm1pkg