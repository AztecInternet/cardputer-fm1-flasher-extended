#pragma once

#include <stddef.h>
#include <stdint.h>

#include <string>
#include <utility>
#include <vector>

#include "fm1pkg_io.h"
#include "fm1pkg_profile_recognition.h"
#include "fm1pkg_stream_builder.h"

namespace fm1pkg {

static constexpr uint16_t FORMAT_VERSION = 1;
static constexpr uint16_t MANIFEST_SCHEMA_VERSION = 1;
static constexpr uint64_t FM1_FLASH_SIZE = 0x100000;

struct Manifest {
    std::vector<std::pair<std::string, std::string>> fields;

    bool add(const std::string &key, const std::string &value, std::string *error);
    const std::string *find(const std::string &key) const;
    std::string canonical() const;
};

struct Payload {
    std::string id;
    std::string role;
    std::vector<uint8_t> data;
    Digest sha256;
    bool writable = false;
};

struct Package {
    uint16_t format_version = 0;
    Manifest manifest;
    std::vector<Payload> payloads;
    std::vector<uint8_t> encoded;
};

struct SourceComponentExpectation {
    const char *name = nullptr;
    uint16_t type = 0;
    uint16_t index = 0;
    uint32_t logical_offset = 0;
    uint32_t size = 0;
    uint16_t expected_crc16 = 0;
    bool manifest_size_hex = true;
};

struct PayloadExtractionRule {
    const char *payload_id = nullptr;
    const char *role = nullptr;
    uint16_t component_index = 0;
    uint32_t source_offset = 0;
    uint32_t length = 0;
    bool writable = false;
};

struct ProfileOperation {
    const char *id = nullptr;
    const char *type = nullptr;
    const char *payload_id = nullptr;
    uint32_t source_start = 0;
    uint32_t source_length = 0;
    uint32_t destination_start = 0;
    uint32_t destination_length = 0;
    const char *target_operation = nullptr;
    const char *method = nullptr;
};

struct ProfileField {
    const char *key = nullptr;
    const char *value = nullptr;
};

struct SourceProfile {
    const char *profile_id = nullptr;
    uint32_t recipe_revision = 0;
    const char *expected_sha256 = nullptr;
    uint32_t expected_size = 0;
    const char *expected_identity = nullptr;
    uint32_t expected_logical_size = 0;
    uint32_t expected_woven_blocks = 0;
    std::vector<SourceComponentExpectation> components;
};

struct ProfileRegion {
    const char *id = nullptr;
    uint32_t start = 0;
    uint32_t length = 0;
    const char *policy = nullptr;
};

struct ProfileRequirement {
    const char *id = nullptr;
    const char *required_evidence = nullptr;
};

struct PackagingProfile;
using PackageBuilder = bool (*)(fw::Stream &, const PackagingProfile &,
                                std::vector<uint8_t> *, std::string *);

struct PackagingProfile {
    uint32_t registry_schema_version = 0;
    uint32_t profile_schema_version = 0;
    const char *family_id = nullptr;
    const char *release_id = nullptr;
    SourceProfile source;
    const char *transformation = nullptr;
    const char *target_model = nullptr;
    uint32_t flash_geometry = 0;
    uint16_t chip_key = 0;
    std::vector<uint32_t> jedec_ids;
    std::vector<PayloadExtractionRule> payload_rules;
    std::vector<ProfileOperation> operations;
    std::vector<ProfileRegion> installation_map;
    std::vector<ProfileRequirement> unresolved_requirements;
    std::vector<ProfileField> policy_manifest_fields;
    const char *source_package_name = nullptr;
    const char *provenance_project = nullptr;
    const char *provenance_release = nullptr;
    const char *provenance_review_status = nullptr;
    const char *post_install_identity = nullptr;
    const char *installation_architecture = nullptr;
    const char *ota_payload_role = nullptr;
    const char *simulation_limit = nullptr;
    PackageBuilder builder = nullptr;
};

enum RecognitionLevel {
    RECOGNITION_EXACT_MATCH = 0,
    RECOGNITION_EXACT_LAYOUT_CANDIDATE,
    RECOGNITION_SHARED_ARCHITECTURE_EVIDENCE,
    RECOGNITION_UNKNOWN,
};

enum InspectionStatus {
    INSPECTION_VALID_FWSC = 0,
    INSPECTION_CORRUPTED_OR_MALFORMED,
    INSPECTION_UNSUPPORTED,
};

struct RecognitionReport {
    RecognitionLevel level = RECOGNITION_UNKNOWN;
    InspectionStatus inspection = INSPECTION_UNSUPPORTED;
    Digest sha256;
    uint32_t source_size = 0;
    std::string family_id;
    std::string release_id;
    std::string profile_id;
    std::vector<std::string> evidence;
    std::vector<std::string> discrepancies;
    fw::PackageContents contents;
    std::string inspection_error;
};

bool sha256_stream(fw::Stream &stream, Digest *out, std::string *error);
std::string digest_hex(const Digest &digest);
bool digest_from_hex(const std::string &text, Digest *out);
bool digest_equal(const Digest &a, const Digest &b);

bool parse_manifest(const std::string &text, Manifest *out, std::string *error);
bool validate_manifest(const Manifest &manifest, const std::vector<Payload> &payloads,
                       std::string *error);

bool encode_package(const Manifest &manifest, std::vector<Payload> payloads,
                    std::vector<uint8_t> *out, std::string *error);
bool decode_package(const std::vector<uint8_t> &bytes, Package *out, std::string *error);

SourceProfile sloop_285_profile();
SourceProfile transit_014_profile();
SourceProfile felucca_182_profile();
const std::vector<PackagingProfile> &packaging_profile_registry();
const PackagingProfile *find_packaging_profile(const std::string &profile_id);
bool recognise_firmware(fw::Stream &source, const std::vector<PackagingProfile> &registry,
                        RecognitionReport *report, std::string *error);
bool recognise_firmware(fw::Stream &source, RecognitionReport *report, std::string *error);
const char *recognition_level_name(RecognitionLevel level);
const char *inspection_status_name(InspectionStatus status);
bool source_identity_matches(const SourceProfile &profile, uint32_t size,
                             const Digest &digest);
bool build_profile_package(fw::Stream &source, const PackagingProfile &profile,
                           std::vector<uint8_t> *out, std::string *error);
bool build_profile_package_legacy(fw::Stream &source, const PackagingProfile &profile,
                                  std::vector<uint8_t> *out, std::string *error);
bool build_sloop_285_package(fw::Stream &source, std::vector<uint8_t> *out,
                             std::string *error);

bool simulate(const Package &package, const std::vector<uint8_t> &initial_flash,
              std::vector<uint8_t> *result_flash, std::string *error);

// This boundary is intentionally permanent for format version 1. A package may
// describe candidate operations, but this prototype never grants live authority.
bool authorised_for_live_installation(const Package &package, std::string *reason);

bool read_file(const char *path, std::vector<uint8_t> *out, std::string *error);
bool write_file(const char *path, const std::vector<uint8_t> &data, std::string *error);

class MemoryStream : public fw::Stream {
public:
    explicit MemoryStream(const std::vector<uint8_t> &bytes) : bytes_(bytes) {
        size = bytes.size() <= UINT32_MAX ? (uint32_t)bytes.size() : 0;
    }
    bool read_at(uint32_t offset, uint8_t *buf, size_t length) override;

private:
    const std::vector<uint8_t> &bytes_;
};

class VectorByteWriter : public ByteWriter {
public:
    explicit VectorByteWriter(std::vector<uint8_t> *bytes) : bytes_(bytes) {}
    bool write(const uint8_t *data, size_t length) override;
    uint64_t position() const override;

private:
    std::vector<uint8_t> *bytes_ = nullptr;
};

}  // namespace fm1pkg