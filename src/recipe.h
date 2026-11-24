// Bounded installation recipe schema and structural validation.
//
// Recipes describe requirements and permitted operation shapes. This module
// does not bind a recipe to an artifact or device, establish trust, perform
// preflight, create an executable plan, communicate with hardware or write data.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "artifact.h"
#include "recognition.h"

namespace recipe {

static constexpr uint16_t SCHEMA_VERSION = 1;
static constexpr uint8_t MAX_ARTIFACT_REQUIREMENTS = 8;
static constexpr uint8_t MAX_COMPONENT_REQUIREMENTS = 16;
static constexpr uint8_t MAX_HARDWARE_REQUIREMENTS = 8;
static constexpr uint8_t MAX_PROTECTED_REGIONS = 12;
static constexpr uint8_t MAX_OPERATIONS = 16;
static constexpr uint8_t MAX_VALIDATION_ISSUES = 24;
static constexpr uint8_t NO_INDEX = 0xFF;

enum ProvenanceKind : uint8_t {
    PROVENANCE_UNKNOWN = 0,
    PROVENANCE_BUILTIN,
    PROVENANCE_REVIEWED_LOCAL,
    PROVENANCE_EXTERNAL,
};

enum TrustState : uint8_t {
    TRUST_UNTRUSTED = 0,
    TRUST_CLAIMED,
    TRUST_VERIFIED,
};

enum TrustBasis : uint8_t {
    TRUST_BASIS_NONE = 0,
    TRUST_BASIS_BUILTIN,
    TRUST_BASIS_LOCAL_REVIEW,
    TRUST_BASIS_AUTHENTICATED_METADATA,
};

enum AddressSpace : uint8_t {
    ADDRESS_UNKNOWN = 0,
    ADDRESS_ARTIFACT_BYTES,
    ADDRESS_DEVICE_FLASH,
    ADDRESS_DEVICE_MEMORY,
    ADDRESS_OTA_LOGICAL,
};

enum HardwareMatch : uint8_t {
    HARDWARE_MATCH_UNKNOWN = 0,
    HARDWARE_MATCH_EXACT,
    HARDWARE_MATCH_ONE_OF,
};

enum BackupPolicy : uint8_t {
    BACKUP_UNSPECIFIED = 0,
    BACKUP_REQUIRED,
    BACKUP_NOT_REQUIRED,
};

enum RecoveryPolicy : uint8_t {
    RECOVERY_UNSPECIFIED = 0,
    RECOVERY_REQUIRED,
    RECOVERY_NOT_REQUIRED,
};

enum BackupScope : uint8_t {
    BACKUP_SCOPE_UNKNOWN = 0,
    BACKUP_SCOPE_FULL_DEVICE,
    BACKUP_SCOPE_AFFECTED_REGIONS,
};

enum OperationType : uint8_t {
    OPERATION_UNKNOWN = 0,
    OPERATION_DIRECT_WRITE,
    OPERATION_OTA_TRANSFER,
    OPERATION_VERIFY,
    OPERATION_POST_INSTALL_REQUIREMENT,
};

enum VerificationMethod : uint8_t {
    VERIFY_UNKNOWN = 0,
    VERIFY_READBACK_COMPARE,
    VERIFY_DECLARED_INTEGRITY,
    VERIFY_TRUSTED_HASH,
    VERIFY_BACKEND_ATTESTATION,
};

enum ValidationCode : uint8_t {
    VALIDATION_UNSUPPORTED_SCHEMA = 1,
    VALIDATION_MISSING_IDENTITY,
    VALIDATION_MISSING_PROVENANCE,
    VALIDATION_CAPACITY_EXCEEDED,
    VALIDATION_MISSING_ARTIFACT_REQUIREMENT,
    VALIDATION_INVALID_REQUIREMENT,
    VALIDATION_CONFLICTING_REQUIREMENT,
    VALIDATION_AMBIGUOUS_HARDWARE,
    VALIDATION_INVALID_RANGE,
    VALIDATION_DESTINATION_OVERFLOW,
    VALIDATION_PROTECTED_OVERLAP,
    VALIDATION_UNKNOWN_OPERATION,
    VALIDATION_INVALID_OPERATION,
    VALIDATION_INVALID_OPERATION_ORDER,
    VALIDATION_MISSING_BACKUP_POLICY,
    VALIDATION_MISSING_RECOVERY_POLICY,
    VALIDATION_MISSING_VERIFICATION,
    VALIDATION_INVALID_TRUST_CLAIM,
};

struct Provenance {
    ProvenanceKind kind = PROVENANCE_UNKNOWN;
    char issuer[48] = {};
    char source_reference[96] = {};
    char review_reference[64] = {};
};

// A separate, externally supplied assertion. Structural validation only checks
// its shape and never verifies the claim or promotes an untrusted recipe.
struct TrustClaim {
    uint16_t schema_version = SCHEMA_VERSION;
    char recipe_id[48] = {};
    uint32_t recipe_revision = 0;
    TrustState state = TRUST_UNTRUSTED;
    TrustBasis basis = TRUST_BASIS_NONE;
    char authority[48] = {};
    char verification_reference[96] = {};
};

struct AddressRange {
    AddressSpace space = ADDRESS_UNKNOWN;
    uint32_t start = 0;
    uint32_t length = 0;
};

struct ArtifactRequirement {
    char id[24] = {};
    artifact::Format format = artifact::FORMAT_UNKNOWN;
    artifact::StructureStatus structure = artifact::STRUCTURE_NOT_APPLICABLE;
    artifact::IntegrityStatus integrity = artifact::INTEGRITY_NOT_AVAILABLE;
    recognition::ArtifactRole role = recognition::ROLE_UNKNOWN;
    recognition::EvidenceLevel minimum_evidence = recognition::E0_WEAK_HINT;
    recognition::Status recognition_status = recognition::STATUS_UNKNOWN;
    recognition::Family family = recognition::FAMILY_UNKNOWN;
    char variant[32] = {};
    char version[24] = {};
    char hardware_target[32] = {};
    uint32_t minimum_size = 0;
    uint32_t maximum_size = 0;
    bool require_recognised_identity = false;
    bool require_unambiguous = true;
};

struct ComponentRequirement {
    char id[24] = {};
    uint8_t artifact_requirement = NO_INDEX;
    char name[17] = {};
    bool require_name = false;
    uint16_t component_type = 0;
    bool require_type = false;
    artifact::Format format = artifact::FORMAT_UNKNOWN;
    artifact::IntegrityStatus integrity = artifact::INTEGRITY_NOT_AVAILABLE;
    recognition::ArtifactRole role = recognition::ROLE_UNKNOWN;
    uint32_t minimum_size = 0;
    uint32_t maximum_size = 0;
    uint8_t minimum_count = 1;
    uint8_t maximum_count = 1;
};

struct HardwareRequirement {
    char namespace_id[24] = {};
    char key[32] = {};
    HardwareMatch match = HARDWARE_MATCH_UNKNOWN;
    char expected[48] = {};
    char alternative[48] = {};
    recognition::EvidenceLevel minimum_evidence = recognition::E2_FIRMWARE_MARKER;
    bool require_verified_compatibility = true;
};

struct ProtectedRegion {
    char id[24] = {};
    AddressRange range = {};
};

struct BackupRequirement {
    BackupPolicy policy = BACKUP_UNSPECIFIED;
    BackupScope scope = BACKUP_SCOPE_UNKNOWN;
    bool require_versioned_manifest = false;
    bool require_integrity = false;
    bool require_same_device = false;
    char exemption_reason[80] = {};
};

struct RecoveryRequirement {
    RecoveryPolicy policy = RECOVERY_UNSPECIFIED;
    bool require_prevalidated_restore = false;
    char recovery_profile[48] = {};
    char exemption_reason[80] = {};
};

struct Operation {
    OperationType type = OPERATION_UNKNOWN;
    uint8_t sequence = 0;
    char id[24] = {};

    // Direct-write and OTA source. This references an artifact requirement;
    // source_range must use ADDRESS_ARTIFACT_BYTES.
    uint8_t source_artifact = NO_INDEX;
    AddressRange source_range = {};

    // Direct writes use a physical device address space. OTA transfers use
    // ADDRESS_OTA_LOGICAL. These values are recipe declarations, never UFW
    // logical offsets inferred by this module.
    AddressRange destination_range = {};
    char adapter_id[40] = {};

    // Verification and post-install requirements refer only to an earlier
    // modifying operation.
    uint8_t target_operation = NO_INDEX;
    VerificationMethod verification = VERIFY_UNKNOWN;
    char requirement[80] = {};

    bool verification_required = false;
};

struct Definition {
    uint16_t schema_version = SCHEMA_VERSION;
    char recipe_id[48] = {};
    uint32_t revision = 0;
    char display_name[64] = {};
    Provenance provenance = {};

    uint8_t artifact_requirement_count = 0;
    uint8_t component_requirement_count = 0;
    uint8_t hardware_requirement_count = 0;
    uint8_t protected_region_count = 0;
    uint8_t operation_count = 0;

    ArtifactRequirement artifact_requirements[MAX_ARTIFACT_REQUIREMENTS] = {};
    ComponentRequirement component_requirements[MAX_COMPONENT_REQUIREMENTS] = {};
    HardwareRequirement hardware_requirements[MAX_HARDWARE_REQUIREMENTS] = {};
    ProtectedRegion protected_regions[MAX_PROTECTED_REGIONS] = {};
    Operation operations[MAX_OPERATIONS] = {};

    BackupRequirement backup = {};
    RecoveryRequirement recovery = {};
};

struct ValidationIssue {
    ValidationCode code = VALIDATION_INVALID_REQUIREMENT;
    uint8_t index = NO_INDEX;
    char text[112] = {};
};

struct ValidationReport {
    bool structurally_valid = false;
    uint8_t issue_count = 0;
    ValidationIssue issues[MAX_VALIDATION_ISSUES] = {};
};

// False is reserved for an invalid API call. A malformed definition still
// returns true with structurally_valid=false and one or more issues.
bool validate(const Definition &definition, ValidationReport *out, char *err, size_t errlen);
bool validate_trust_claim(const TrustClaim &claim, ValidationReport *out, char *err, size_t errlen);

bool range_valid(const AddressRange &range);
bool ranges_overlap(const AddressRange &a, const AddressRange &b);

const char *operation_name(OperationType type);
const char *address_space_name(AddressSpace space);
const char *trust_state_name(TrustState state);

}  // namespace recipe