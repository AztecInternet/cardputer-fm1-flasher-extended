// Universal read-only preflight planning.
//
// This module validates and binds already-inspected inputs into a descriptive
// future-executor plan. It performs no hashing, authentication, hardware probe,
// backup, recovery, transport, erase, write or other execution operation.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "artifact.h"
#include "recognition.h"
#include "recipe.h"

namespace preflight {

static constexpr uint8_t MAX_CONTENT_ID_BYTES = 32;
static constexpr uint8_t MAX_TARGET_ATTRIBUTES = 8;
static constexpr uint8_t MAX_MEMORY_REGIONS = 6;
static constexpr uint8_t MAX_TARGET_PROTECTED_REGIONS = 16;
static constexpr uint8_t MAX_CAPABILITIES = 16;
static constexpr uint8_t MAX_SOURCE_BINDINGS = recipe::MAX_OPERATIONS;
static constexpr uint8_t MAX_PLAN_STEPS = recipe::MAX_OPERATIONS;
static constexpr uint8_t MAX_DIAGNOSTICS = 32;
static constexpr uint8_t NO_INDEX = 0xFF;

enum ContentIdentityKind : uint8_t {
    CONTENT_ID_UNKNOWN = 0,
    CONTENT_ID_SHA256,
    CONTENT_ID_EXTERNAL_OPAQUE_256,
};

enum VerificationOrigin : uint8_t {
    VERIFICATION_ORIGIN_UNKNOWN = 0,
    VERIFICATION_ORIGIN_EXTERNAL,
    VERIFICATION_ORIGIN_TEST_ONLY,
};

enum Outcome : uint8_t {
    OUTCOME_READY_FOR_FUTURE_EXECUTOR = 0,
    OUTCOME_BLOCKED_INVALID_INPUT,
    OUTCOME_BLOCKED_UNBOUND_ARTIFACT,
    OUTCOME_BLOCKED_UNTRUSTED_RECIPE,
    OUTCOME_BLOCKED_INCOMPATIBLE_TARGET,
    OUTCOME_BLOCKED_UNSAFE_MEMORY,
    OUTCOME_BLOCKED_MISSING_BACKEND,
    OUTCOME_BLOCKED_BACKUP_REQUIRED,
    OUTCOME_BLOCKED_RECOVERY_REQUIRED,
};

enum DiagnosticCode : uint8_t {
    DIAGNOSTIC_INVALID_API = 1,
    DIAGNOSTIC_INVALID_INPUT,
    DIAGNOSTIC_INVALID_ARTIFACT_REPORT,
    DIAGNOSTIC_INVALID_RECOGNITION_REPORT,
    DIAGNOSTIC_INVALID_RECIPE,
    DIAGNOSTIC_PLAN_CAPACITY,
    DIAGNOSTIC_MISSING_ARTIFACT_BINDING,
    DIAGNOSTIC_MISMATCHED_ARTIFACT_BINDING,
    DIAGNOSTIC_MISSING_RECIPE_TRUST,
    DIAGNOSTIC_CLAIMED_TRUST_INSUFFICIENT,
    DIAGNOSTIC_RECIPE_IDENTITY_MISMATCH,
    DIAGNOSTIC_RECIPE_REVISION_MISMATCH,
    DIAGNOSTIC_RECIPE_CONTENT_MISMATCH,
    DIAGNOSTIC_ARTIFACT_REQUIREMENT,
    DIAGNOSTIC_COMPONENT_REQUIREMENT,
    DIAGNOSTIC_RECOGNITION_UNKNOWN,
    DIAGNOSTIC_RECOGNITION_AMBIGUOUS,
    DIAGNOSTIC_RECOGNITION_CONFLICT,
    DIAGNOSTIC_RECOGNITION_EVIDENCE,
    DIAGNOSTIC_ARTIFACT_CORRUPTED,
    DIAGNOSTIC_HARDWARE_IDENTITY,
    DIAGNOSTIC_HARDWARE_REQUIREMENT,
    DIAGNOSTIC_PROTECTION_MAP_MISSING,
    DIAGNOSTIC_MEMORY_GEOMETRY,
    DIAGNOSTIC_DESTINATION_OUTSIDE_MEMORY,
    DIAGNOSTIC_DESTINATION_ALIGNMENT,
    DIAGNOSTIC_PROTECTED_REGION_OVERLAP,
    DIAGNOSTIC_WRITE_DESTINATION_OVERLAP,
    DIAGNOSTIC_SOURCE_BINDING,
    DIAGNOSTIC_SOURCE_OUTSIDE_COMPONENT,
    DIAGNOSTIC_SOURCE_DESTINATION_LENGTH,
    DIAGNOSTIC_BACKEND_MISSING,
    DIAGNOSTIC_BACKUP_MISSING,
    DIAGNOSTIC_BACKUP_UNVERIFIED,
    DIAGNOSTIC_BACKUP_DEVICE_MISMATCH,
    DIAGNOSTIC_RECOVERY_MISSING,
    DIAGNOSTIC_RECOVERY_UNVERIFIED,
    DIAGNOSTIC_UNSUPPORTED_OPERATION,
};

enum CapabilityKind : uint8_t {
    CAPABILITY_UNKNOWN = 0,
    CAPABILITY_DIRECT_WRITE,
    CAPABILITY_OTA_TRANSFER,
    CAPABILITY_VERIFICATION,
    CAPABILITY_POST_INSTALL,
};

struct ContentIdentity {
    ContentIdentityKind kind = CONTENT_ID_UNKNOWN;
    uint8_t length = 0;
    uint8_t bytes[MAX_CONTENT_ID_BYTES] = {};
};

// Produced by a verifier outside this module. The planner checks completeness
// and equality only; it does not authenticate authority or recompute identities.
struct ArtifactBindingDecision {
    bool verified = false;
    VerificationOrigin origin = VERIFICATION_ORIGIN_UNKNOWN;
    ContentIdentity artifact_content = {};
    ContentIdentity inspected_content = {};
    ContentIdentity recognised_content = {};
    char authority[48] = {};
    char verification_reference[96] = {};
};

struct RecipeTrustDecision {
    bool independently_verified = false;
    VerificationOrigin origin = VERIFICATION_ORIGIN_UNKNOWN;
    char recipe_id[48] = {};
    uint32_t recipe_revision = 0;
    ContentIdentity supplied_recipe_content = {};
    ContentIdentity verified_recipe_content = {};
    char authority[48] = {};
    char verification_reference[96] = {};
};

struct TargetAttribute {
    char namespace_id[24] = {};
    char key[32] = {};
    char value[48] = {};
    recognition::EvidenceLevel evidence = recognition::E0_WEAK_HINT;
    bool verified = false;
};

struct MemoryRegion {
    recipe::AddressSpace space = recipe::ADDRESS_UNKNOWN;
    uint32_t start = 0;
    uint32_t length = 0;
    uint32_t write_alignment = 0;
    bool writable = false;
    bool authoritative = false;
};

struct TargetDescriptor {
    char device_id[64] = {};
    char hardware_variant[48] = {};
    bool identity_verified = false;
    VerificationOrigin verification_origin = VERIFICATION_ORIGIN_UNKNOWN;
    char authority[48] = {};
    char verification_reference[96] = {};

    uint8_t attribute_count = 0;
    uint8_t memory_region_count = 0;
    uint8_t protected_region_count = 0;
    bool protection_map_complete = false;
    bool protection_map_authoritative = false;

    TargetAttribute attributes[MAX_TARGET_ATTRIBUTES] = {};
    MemoryRegion memory_regions[MAX_MEMORY_REGIONS] = {};
    recipe::ProtectedRegion protected_regions[MAX_TARGET_PROTECTED_REGIONS] = {};
};

struct Capability {
    CapabilityKind kind = CAPABILITY_UNKNOWN;
    char adapter_id[40] = {};
    recipe::VerificationMethod verification = recipe::VERIFY_UNKNOWN;
    bool available = false;
    bool externally_verified = false;
};

struct CapabilitySet {
    uint8_t count = 0;
    Capability entries[MAX_CAPABILITIES] = {};
};

struct BackupEvidence {
    bool available = false;
    bool versioned_manifest = false;
    uint16_t manifest_version = 0;
    bool integrity_verified = false;
    bool same_device_verified = false;
    bool externally_verified = false;
    VerificationOrigin origin = VERIFICATION_ORIGIN_UNKNOWN;
    char target_device_id[64] = {};
    ContentIdentity backup_content = {};
    char authority[48] = {};
    char verification_reference[96] = {};
};

struct RecoveryEvidence {
    bool available = false;
    bool compatibility_verified = false;
    bool method_available = false;
    bool restore_path_prevalidated = false;
    bool externally_verified = false;
    VerificationOrigin origin = VERIFICATION_ORIGIN_UNKNOWN;
    char target_device_id[64] = {};
    char recovery_profile[48] = {};
    char authority[48] = {};
    char verification_reference[96] = {};
};

// Binds a modifying recipe operation to a concrete inspected node. A component
// source must use a physically contiguous package range from artifact::Node;
// logical FWSC offsets are never accepted as physical source offsets.
struct SourceBinding {
    uint8_t operation_index = NO_INDEX;
    uint16_t artifact_node = artifact::NO_NODE;
    uint8_t component_requirement = recipe::NO_INDEX;
};

struct Inputs {
    const artifact::Report &artifact_report;
    const recognition::Report &recognition_report;
    const recipe::Definition &recipe_definition;
    const recipe::TrustClaim *trust_claim = nullptr;  // descriptive only
    const ArtifactBindingDecision &artifact_binding;
    const RecipeTrustDecision &recipe_trust;
    const TargetDescriptor &target;
    const CapabilitySet &capabilities;
    const BackupEvidence &backup;
    const RecoveryEvidence &recovery;
    const SourceBinding *source_bindings = nullptr;
    uint8_t source_binding_count = 0;
};

struct Diagnostic {
    DiagnosticCode code = DIAGNOSTIC_INVALID_API;
    uint8_t requirement_index = NO_INDEX;
    uint8_t operation_index = NO_INDEX;
    uint16_t artifact_node = artifact::NO_NODE;
    char text[128] = {};
};

struct PlannedStep {
    recipe::OperationType type = recipe::OPERATION_UNKNOWN;
    uint8_t sequence = 0;
    char id[24] = {};
    uint8_t artifact_requirement = recipe::NO_INDEX;
    uint8_t component_requirement = recipe::NO_INDEX;
    uint16_t source_node = artifact::NO_NODE;
    recipe::AddressRange source_range = {};
    recipe::AddressRange destination_range = {};
    char backend_or_adapter[40] = {};
    uint8_t target_step = NO_INDEX;
    recipe::VerificationMethod verification = recipe::VERIFY_UNKNOWN;
    bool backup_prerequisite = false;
    bool recovery_prerequisite = false;
    bool verification_required = false;
    char requirement[80] = {};
};

class Plan {
public:
    Plan() = default;

    Outcome outcome() const { return outcome_; }
    bool ready_for_future_executor() const { return outcome_ == OUTCOME_READY_FOR_FUTURE_EXECUTOR; }
    bool test_only_evidence() const { return test_only_evidence_; }
    const char *recipe_id() const { return recipe_id_; }
    uint32_t recipe_revision() const { return recipe_revision_; }
    const ContentIdentity &recipe_content() const { return recipe_content_; }
    const ContentIdentity &artifact_content() const { return artifact_content_; }
    const char *target_device_id() const { return target_device_id_; }
    uint8_t step_count() const { return step_count_; }
    const PlannedStep *step(uint8_t index) const { return index < step_count_ ? &steps_[index] : nullptr; }
    uint8_t diagnostic_count() const { return diagnostic_count_; }
    const Diagnostic *diagnostic(uint8_t index) const {
        return index < diagnostic_count_ ? &diagnostics_[index] : nullptr;
    }

private:
    Outcome outcome_ = OUTCOME_BLOCKED_INVALID_INPUT;
    bool test_only_evidence_ = false;
    char recipe_id_[48] = {};
    uint32_t recipe_revision_ = 0;
    ContentIdentity recipe_content_ = {};
    ContentIdentity artifact_content_ = {};
    char target_device_id_[64] = {};
    uint8_t step_count_ = 0;
    uint8_t diagnostic_count_ = 0;
    PlannedStep steps_[MAX_PLAN_STEPS] = {};
    Diagnostic diagnostics_[MAX_DIAGNOSTICS] = {};

    friend bool plan(const Inputs &, Plan *, char *, size_t);
};

// False is reserved for an invalid API call. Planning refusal is returned as a
// valid Plan with a blocked outcome and bounded diagnostics.
bool plan(const Inputs &inputs, Plan *out, char *err, size_t errlen);

bool content_identity_valid(const ContentIdentity &identity);
bool content_identity_equal(const ContentIdentity &a, const ContentIdentity &b);
const char *outcome_name(Outcome outcome);

}  // namespace preflight