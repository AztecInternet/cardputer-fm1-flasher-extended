#pragma once

#include "fm1pkg_profile_recognition.h"

namespace fm1pkg {
namespace portable {

static constexpr uint16_t PACKAGE_FORMAT_VERSION = 1;
static constexpr uint16_t PACKAGE_MANIFEST_SCHEMA = 1;
static constexpr size_t PACKAGE_MAX_PAYLOADS = 32;
static constexpr size_t PACKAGE_MAX_MANIFEST_FIELDS = 192;
static constexpr size_t PACKAGE_MANIFEST_ARENA_SIZE = 16384;
static constexpr size_t PACKAGE_ERROR_SIZE = 192;

struct PackagePayloadMetadata {
    const PayloadRule *rule = nullptr;
    Digest sha256;
    uint64_t data_offset = 0;
};

struct PackageManifestField {
    uint16_t key_offset = 0;
    uint16_t key_length = 0;
    uint16_t value_offset = 0;
    uint16_t value_length = 0;
};

struct PackageBuildPlan {
    const Profile *profile = nullptr;
    Digest source_sha256;
    Digest manifest_sha256;
    uint32_t manifest_size = 0;
    uint16_t payload_count = 0;
    uint16_t field_count = 0;
    uint64_t directory_offset = 0;
    uint64_t data_offset = 0;
    uint64_t total_size = 0;
    uint32_t workspace_generation = 0;
    bool prepared = false;
};

struct PackageBuilderWorkspace {
    StreamWorkspace stream;
    RecognitionReport recognition;
    PackagePayloadMetadata payloads[PACKAGE_MAX_PAYLOADS];
    PackageManifestField fields[PACKAGE_MAX_MANIFEST_FIELDS];
    uint16_t field_order[PACKAGE_MAX_MANIFEST_FIELDS];
    char manifest_arena[PACKAGE_MANIFEST_ARENA_SIZE];
    size_t manifest_arena_used = 0;
    uint32_t generation = 0;
};

bool prepare_package(fw::Stream &source, const Profile &profile,
                     PackageBuildPlan *plan, PackageBuilderWorkspace *workspace,
                     char *error, size_t error_length);

bool write_prepared_package(fw::Stream &source, const PackageBuildPlan &plan,
                            PackageBuilderWorkspace *workspace, ByteWriter *writer,
                            uint64_t output_capacity, char *error, size_t error_length);

bool build_package(fw::Stream &source, const Profile &profile, ByteWriter *writer,
                   uint64_t output_capacity, PackageBuildPlan *plan,
                   PackageBuilderWorkspace *workspace,
                   char *error, size_t error_length);

}  // namespace portable
}  // namespace fm1pkg