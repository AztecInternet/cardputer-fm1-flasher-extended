#include "preflight.h"

#include <stdio.h>
#include <string.h>

#include <type_traits>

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

template <typename T, typename = void>
struct has_execute : std::false_type {};
template <typename T>
struct has_execute<T, std::void_t<decltype(&T::execute)>> : std::true_type {};

template <typename T, typename = void>
struct has_install_allowed : std::false_type {};
template <typename T>
struct has_install_allowed<T, std::void_t<decltype(&T::install_allowed)>> : std::true_type {};

template <typename T, typename = void>
struct has_mutable_steps : std::false_type {};
template <typename T>
struct has_mutable_steps<T, std::void_t<decltype(&T::steps)>> : std::true_type {};

static_assert(!has_execute<preflight::Plan>::value, "preflight plans cannot execute themselves");
static_assert(!has_install_allowed<preflight::Plan>::value, "preflight plans do not authorise live installation");
static_assert(!has_mutable_steps<preflight::Plan>::value, "preflight plan storage is not publicly mutable");
static_assert(std::is_same<decltype(((const preflight::Plan *)nullptr)->step(0)),
                           const preflight::PlannedStep *>::value,
              "plan steps are exposed only through const pointers");

preflight::ContentIdentity identity(uint8_t seed) {
    preflight::ContentIdentity value;
    value.kind = preflight::CONTENT_ID_EXTERNAL_OPAQUE_256;
    value.length = preflight::MAX_CONTENT_ID_BYTES;
    for (uint8_t i = 0; i < value.length; i++) value.bytes[i] = (uint8_t)(seed + i * 7 + 1);
    return value;
}

struct Fixture {
    artifact::Report artifact_report;
    recognition::Report recognition_report;
    recipe::Definition recipe_definition;
    recipe::TrustClaim trust_claim;
    preflight::ArtifactBindingDecision artifact_binding;
    preflight::RecipeTrustDecision recipe_trust;
    preflight::TargetDescriptor target;
    preflight::CapabilitySet capabilities;
    preflight::BackupEvidence backup;
    preflight::RecoveryEvidence recovery;
    preflight::SourceBinding source_bindings[preflight::MAX_SOURCE_BINDINGS] = {};
    uint8_t source_binding_count = 1;

    Fixture() {
        artifact_report.root = 0;
        artifact_report.node_count = 2;
        artifact::Node &root = artifact_report.nodes[0];
        root.format = artifact::FORMAT_FWSC;
        root.structure = artifact::STRUCTURE_VALID;
        root.integrity = artifact::INTEGRITY_VERIFIED;
        root.size = 0x8000;
        root.first_child = 1;
        root.child_count = 1;
        snprintf(root.identity, sizeof(root.identity), "TEST_PACKAGE_004D");

        artifact::Node &component = artifact_report.nodes[1];
        component.parent = 0;
        component.depth = 1;
        component.format = artifact::FORMAT_RAW_BINARY;
        component.structure = artifact::STRUCTURE_NOT_APPLICABLE;
        component.integrity = artifact::INTEGRITY_VERIFIED;
        component.size = 0x1000;
        component.package_offset = 0x1000;
        component.package_contiguous = true;
        component.component_type = 0x7001;
        snprintf(component.name, sizeof(component.name), "test-payload.bin");

        recognition_report.status = recognition::STATUS_RECOGNISED_LIMITED;
        recognition_report.confidence = recognition::CONFIDENCE_LIMITED;
        recognition_report.identity.known = true;
        recognition_report.identity.family = recognition::FAMILY_OTHER_DERIVATIVE;
        snprintf(recognition_report.identity.variant, sizeof(recognition_report.identity.variant), "TEST variant");
        snprintf(recognition_report.identity.version, sizeof(recognition_report.identity.version), "TEST version");
        snprintf(recognition_report.identity.hardware_target,
                 sizeof(recognition_report.identity.hardware_target), "TEST target");
        recognition_report.candidate_count = 1;
        recognition_report.candidates[0].family = recognition::FAMILY_OTHER_DERIVATIVE;
        snprintf(recognition_report.candidates[0].variant,
                 sizeof(recognition_report.candidates[0].variant), "TEST variant");
        snprintf(recognition_report.candidates[0].version,
                 sizeof(recognition_report.candidates[0].version), "TEST version");
        snprintf(recognition_report.candidates[0].hardware_target,
                 sizeof(recognition_report.candidates[0].hardware_target), "TEST target");
        recognition_report.candidates[0].role = recognition::ROLE_FIRMWARE_PACKAGE;
        recognition_report.candidates[0].highest_evidence = recognition::E2_FIRMWARE_MARKER;
        recognition_report.candidates[0].evidence_count = 1;
        recognition_report.evidence_count = 1;
        recognition_report.evidence[0].level = recognition::E2_FIRMWARE_MARKER;
        recognition_report.evidence[0].kind = recognition::EVIDENCE_PACKAGE_IDENTITY;
        recognition_report.evidence[0].candidate = 0;
        recognition_report.evidence[0].node = 0;
        recognition_report.role_count = 2;
        recognition_report.roles[0].node = 0;
        recognition_report.roles[0].role = recognition::ROLE_FIRMWARE_PACKAGE;
        recognition_report.roles[0].evidence = recognition::E2_FIRMWARE_MARKER;
        recognition_report.roles[1].node = 1;
        recognition_report.roles[1].role = recognition::ROLE_APPLICATION_IMAGE;
        recognition_report.roles[1].evidence = recognition::E2_FIRMWARE_MARKER;

        recipe_definition.schema_version = recipe::SCHEMA_VERSION;
        snprintf(recipe_definition.recipe_id, sizeof(recipe_definition.recipe_id), "TEST.recipe.preflight");
        recipe_definition.revision = 7;
        snprintf(recipe_definition.display_name, sizeof(recipe_definition.display_name),
                 "Synthetic preflight fixture");
        recipe_definition.provenance.kind = recipe::PROVENANCE_EXTERNAL;
        snprintf(recipe_definition.provenance.issuer, sizeof(recipe_definition.provenance.issuer), "TEST issuer");
        snprintf(recipe_definition.provenance.source_reference,
                 sizeof(recipe_definition.provenance.source_reference), "TEST-only source");

        recipe_definition.artifact_requirement_count = 1;
        recipe::ArtifactRequirement &artifact_requirement = recipe_definition.artifact_requirements[0];
        snprintf(artifact_requirement.id, sizeof(artifact_requirement.id), "package");
        artifact_requirement.format = artifact::FORMAT_FWSC;
        artifact_requirement.structure = artifact::STRUCTURE_VALID;
        artifact_requirement.integrity = artifact::INTEGRITY_VERIFIED;
        artifact_requirement.role = recognition::ROLE_FIRMWARE_PACKAGE;
        artifact_requirement.minimum_evidence = recognition::E2_FIRMWARE_MARKER;
        artifact_requirement.recognition_status = recognition::STATUS_RECOGNISED_LIMITED;
        artifact_requirement.family = recognition::FAMILY_OTHER_DERIVATIVE;
        snprintf(artifact_requirement.variant, sizeof(artifact_requirement.variant), "TEST variant");
        snprintf(artifact_requirement.version, sizeof(artifact_requirement.version), "TEST version");
        snprintf(artifact_requirement.hardware_target, sizeof(artifact_requirement.hardware_target), "TEST target");
        artifact_requirement.minimum_size = 0x1000;
        artifact_requirement.maximum_size = 0x10000;
        artifact_requirement.require_recognised_identity = true;
        artifact_requirement.require_unambiguous = true;

        recipe_definition.component_requirement_count = 1;
        recipe::ComponentRequirement &component_requirement = recipe_definition.component_requirements[0];
        snprintf(component_requirement.id, sizeof(component_requirement.id), "payload");
        component_requirement.artifact_requirement = 0;
        snprintf(component_requirement.name, sizeof(component_requirement.name), "test-payload.bin");
        component_requirement.require_name = true;
        component_requirement.component_type = 0x7001;
        component_requirement.require_type = true;
        component_requirement.format = artifact::FORMAT_RAW_BINARY;
        component_requirement.integrity = artifact::INTEGRITY_VERIFIED;
        component_requirement.role = recognition::ROLE_APPLICATION_IMAGE;
        component_requirement.minimum_size = 0x1000;
        component_requirement.maximum_size = 0x1000;

        recipe_definition.hardware_requirement_count = 1;
        recipe::HardwareRequirement &hardware = recipe_definition.hardware_requirements[0];
        snprintf(hardware.namespace_id, sizeof(hardware.namespace_id), "TEST.device");
        snprintf(hardware.key, sizeof(hardware.key), "model");
        hardware.match = recipe::HARDWARE_MATCH_EXACT;
        snprintf(hardware.expected, sizeof(hardware.expected), "TEST-BOARD-A");
        hardware.minimum_evidence = recognition::E2_FIRMWARE_MARKER;
        hardware.require_verified_compatibility = true;

        recipe_definition.protected_region_count = 1;
        snprintf(recipe_definition.protected_regions[0].id,
                 sizeof(recipe_definition.protected_regions[0].id), "recipe-protected-prefix");
        recipe_definition.protected_regions[0].range = {recipe::ADDRESS_DEVICE_FLASH, 0, 0x4000};

        recipe_definition.operation_count = 2;
        recipe::Operation &write = recipe_definition.operations[0];
        write.type = recipe::OPERATION_DIRECT_WRITE;
        write.sequence = 0;
        snprintf(write.id, sizeof(write.id), "write-payload");
        write.source_artifact = 0;
        write.source_range = {recipe::ADDRESS_ARTIFACT_BYTES, 0x1000, 0x1000};
        write.destination_range = {recipe::ADDRESS_DEVICE_FLASH, 0x4000, 0x1000};
        write.verification_required = true;
        recipe::Operation &verify = recipe_definition.operations[1];
        verify.type = recipe::OPERATION_VERIFY;
        verify.sequence = 1;
        snprintf(verify.id, sizeof(verify.id), "verify-payload");
        verify.target_operation = 0;
        verify.verification = recipe::VERIFY_READBACK_COMPARE;

        recipe_definition.backup.policy = recipe::BACKUP_REQUIRED;
        recipe_definition.backup.scope = recipe::BACKUP_SCOPE_AFFECTED_REGIONS;
        recipe_definition.backup.require_versioned_manifest = true;
        recipe_definition.backup.require_integrity = true;
        recipe_definition.backup.require_same_device = true;
        recipe_definition.recovery.policy = recipe::RECOVERY_REQUIRED;
        recipe_definition.recovery.require_prevalidated_restore = true;
        snprintf(recipe_definition.recovery.recovery_profile,
                 sizeof(recipe_definition.recovery.recovery_profile), "TEST recovery profile");

        snprintf(trust_claim.recipe_id, sizeof(trust_claim.recipe_id), "%s", recipe_definition.recipe_id);
        trust_claim.recipe_revision = recipe_definition.revision;
        trust_claim.state = recipe::TRUST_VERIFIED;
        trust_claim.basis = recipe::TRUST_BASIS_LOCAL_REVIEW;
        snprintf(trust_claim.authority, sizeof(trust_claim.authority), "TEST claim authority");
        snprintf(trust_claim.verification_reference, sizeof(trust_claim.verification_reference),
                 "TEST descriptive claim");

        artifact_binding.verified = true;
        artifact_binding.origin = preflight::VERIFICATION_ORIGIN_TEST_ONLY;
        artifact_binding.artifact_content = identity(1);
        artifact_binding.inspected_content = artifact_binding.artifact_content;
        artifact_binding.recognised_content = artifact_binding.artifact_content;
        snprintf(artifact_binding.authority, sizeof(artifact_binding.authority), "TEST binding verifier");
        snprintf(artifact_binding.verification_reference,
                 sizeof(artifact_binding.verification_reference), "TEST-only artifact binding");

        recipe_trust.independently_verified = true;
        recipe_trust.origin = preflight::VERIFICATION_ORIGIN_TEST_ONLY;
        snprintf(recipe_trust.recipe_id, sizeof(recipe_trust.recipe_id), "%s", recipe_definition.recipe_id);
        recipe_trust.recipe_revision = recipe_definition.revision;
        recipe_trust.supplied_recipe_content = identity(41);
        recipe_trust.verified_recipe_content = recipe_trust.supplied_recipe_content;
        snprintf(recipe_trust.authority, sizeof(recipe_trust.authority), "TEST trust verifier");
        snprintf(recipe_trust.verification_reference,
                 sizeof(recipe_trust.verification_reference), "TEST-only exact recipe review");

        snprintf(target.device_id, sizeof(target.device_id), "TEST-DEVICE-0001");
        snprintf(target.hardware_variant, sizeof(target.hardware_variant), "TEST-BOARD-A");
        target.identity_verified = true;
        target.verification_origin = preflight::VERIFICATION_ORIGIN_TEST_ONLY;
        snprintf(target.authority, sizeof(target.authority), "TEST target verifier");
        snprintf(target.verification_reference, sizeof(target.verification_reference),
                 "TEST-only target descriptor");
        target.attribute_count = 1;
        snprintf(target.attributes[0].namespace_id, sizeof(target.attributes[0].namespace_id), "TEST.device");
        snprintf(target.attributes[0].key, sizeof(target.attributes[0].key), "model");
        snprintf(target.attributes[0].value, sizeof(target.attributes[0].value), "TEST-BOARD-A");
        target.attributes[0].evidence = recognition::E2_FIRMWARE_MARKER;
        target.attributes[0].verified = true;
        target.memory_region_count = 1;
        target.memory_regions[0].space = recipe::ADDRESS_DEVICE_FLASH;
        target.memory_regions[0].start = 0;
        target.memory_regions[0].length = 0x10000;
        target.memory_regions[0].write_alignment = 0x100;
        target.memory_regions[0].writable = true;
        target.memory_regions[0].authoritative = true;
        target.protected_region_count = 1;
        snprintf(target.protected_regions[0].id, sizeof(target.protected_regions[0].id),
                 "target-protected-prefix");
        target.protected_regions[0].range = {recipe::ADDRESS_DEVICE_FLASH, 0, 0x4000};
        target.protection_map_complete = true;
        target.protection_map_authoritative = true;

        capabilities.count = 2;
        capabilities.entries[0].kind = preflight::CAPABILITY_DIRECT_WRITE;
        capabilities.entries[0].available = true;
        capabilities.entries[0].externally_verified = true;
        capabilities.entries[1].kind = preflight::CAPABILITY_VERIFICATION;
        capabilities.entries[1].verification = recipe::VERIFY_READBACK_COMPARE;
        capabilities.entries[1].available = true;
        capabilities.entries[1].externally_verified = true;

        backup.available = true;
        backup.versioned_manifest = true;
        backup.manifest_version = 1;
        backup.integrity_verified = true;
        backup.same_device_verified = true;
        backup.externally_verified = true;
        backup.origin = preflight::VERIFICATION_ORIGIN_TEST_ONLY;
        snprintf(backup.target_device_id, sizeof(backup.target_device_id), "%s", target.device_id);
        backup.backup_content = identity(81);
        snprintf(backup.authority, sizeof(backup.authority), "TEST backup verifier");
        snprintf(backup.verification_reference, sizeof(backup.verification_reference),
                 "TEST-only backup fixture");

        recovery.available = true;
        recovery.compatibility_verified = true;
        recovery.method_available = true;
        recovery.restore_path_prevalidated = true;
        recovery.externally_verified = true;
        recovery.origin = preflight::VERIFICATION_ORIGIN_TEST_ONLY;
        snprintf(recovery.target_device_id, sizeof(recovery.target_device_id), "%s", target.device_id);
        snprintf(recovery.recovery_profile, sizeof(recovery.recovery_profile), "%s",
                 recipe_definition.recovery.recovery_profile);
        snprintf(recovery.authority, sizeof(recovery.authority), "TEST recovery verifier");
        snprintf(recovery.verification_reference, sizeof(recovery.verification_reference),
                 "TEST-only recovery fixture");

        source_bindings[0].operation_index = 0;
        source_bindings[0].artifact_node = 1;
        source_bindings[0].component_requirement = 0;
    }

    preflight::Inputs inputs() const {
        return {artifact_report, recognition_report, recipe_definition, &trust_claim,
                artifact_binding, recipe_trust, target, capabilities, backup, recovery,
                source_bindings, source_binding_count};
    }
};

bool run_plan(const Fixture &fixture, preflight::Plan *plan) {
    char err[128] = {};
    bool ok = preflight::plan(fixture.inputs(), plan, err, sizeof(err));
    if (!ok) fprintf(stderr, "preflight::plan: %s\n", err);
    return ok;
}

bool has_diagnostic(const preflight::Plan &plan, preflight::DiagnosticCode code) {
    for (uint8_t i = 0; i < plan.diagnostic_count(); i++) {
        const preflight::Diagnostic *diagnostic = plan.diagnostic(i);
        if (diagnostic && diagnostic->code == code) return true;
    }
    return false;
}

bool valid_synthetic_planning() {
    Fixture fixture;
    preflight::Plan plan;
    CHECK(run_plan(fixture, &plan));
    CHECK(plan.outcome() == preflight::OUTCOME_READY_FOR_FUTURE_EXECUTOR);
    CHECK(plan.ready_for_future_executor());
    CHECK(plan.test_only_evidence());
    CHECK(plan.step_count() == 2);
    CHECK(plan.step(0) && plan.step(0)->source_node == 1);
    CHECK(plan.step(0)->destination_range.start == 0x4000);
    return true;
}

bool missing_artifact_binding() {
    Fixture fixture;
    fixture.artifact_binding = preflight::ArtifactBindingDecision{};
    preflight::Plan plan;
    CHECK(run_plan(fixture, &plan));
    CHECK(plan.outcome() == preflight::OUTCOME_BLOCKED_UNBOUND_ARTIFACT);
    CHECK(has_diagnostic(plan, preflight::DIAGNOSTIC_MISSING_ARTIFACT_BINDING));
    return true;
}

bool mismatched_artifact_binding() {
    Fixture fixture;
    fixture.artifact_binding.recognised_content = identity(2);
    preflight::Plan plan;
    CHECK(run_plan(fixture, &plan));
    CHECK(has_diagnostic(plan, preflight::DIAGNOSTIC_MISMATCHED_ARTIFACT_BINDING));
    return true;
}

bool missing_recipe_trust_verification() {
    Fixture fixture;
    fixture.recipe_trust = preflight::RecipeTrustDecision{};
    preflight::Plan plan;
    CHECK(run_plan(fixture, &plan));
    CHECK(plan.outcome() == preflight::OUTCOME_BLOCKED_UNTRUSTED_RECIPE);
    CHECK(has_diagnostic(plan, preflight::DIAGNOSTIC_MISSING_RECIPE_TRUST));
    return true;
}

bool claimed_only_recipe_trust() {
    Fixture fixture;
    fixture.trust_claim.state = recipe::TRUST_CLAIMED;
    fixture.recipe_trust.independently_verified = false;
    preflight::Plan plan;
    CHECK(run_plan(fixture, &plan));
    CHECK(has_diagnostic(plan, preflight::DIAGNOSTIC_CLAIMED_TRUST_INSUFFICIENT));
    CHECK(plan.outcome() == preflight::OUTCOME_BLOCKED_UNTRUSTED_RECIPE);
    return true;
}

bool mismatched_recipe_revision() {
    Fixture fixture;
    fixture.recipe_trust.recipe_revision++;
    preflight::Plan plan;
    CHECK(run_plan(fixture, &plan));
    CHECK(has_diagnostic(plan, preflight::DIAGNOSTIC_RECIPE_REVISION_MISMATCH));
    return true;
}

bool mismatched_recipe_content_identity() {
    Fixture fixture;
    fixture.recipe_trust.verified_recipe_content = identity(42);
    preflight::Plan plan;
    CHECK(run_plan(fixture, &plan));
    CHECK(has_diagnostic(plan, preflight::DIAGNOSTIC_RECIPE_CONTENT_MISMATCH));
    return true;
}

bool unknown_firmware_identity() {
    Fixture fixture;
    fixture.recognition_report.status = recognition::STATUS_UNKNOWN;
    fixture.recognition_report.identity = recognition::Identity{};
    preflight::Plan plan;
    CHECK(run_plan(fixture, &plan));
    CHECK(has_diagnostic(plan, preflight::DIAGNOSTIC_RECOGNITION_UNKNOWN));
    return true;
}

bool ambiguous_recognition_result() {
    Fixture fixture;
    fixture.recognition_report.status = recognition::STATUS_AMBIGUOUS;
    fixture.recognition_report.identity = recognition::Identity{};
    preflight::Plan plan;
    CHECK(run_plan(fixture, &plan));
    CHECK(has_diagnostic(plan, preflight::DIAGNOSTIC_RECOGNITION_AMBIGUOUS));
    return true;
}

bool corrupted_artifact() {
    Fixture fixture;
    fixture.artifact_report.nodes[0].integrity = artifact::INTEGRITY_FAILED;
    fixture.recognition_report.status = recognition::STATUS_CORRUPTED;
    fixture.recognition_report.identity = recognition::Identity{};
    preflight::Plan plan;
    CHECK(run_plan(fixture, &plan));
    CHECK(has_diagnostic(plan, preflight::DIAGNOSTIC_ARTIFACT_CORRUPTED));
    return true;
}

bool incompatible_hardware() {
    Fixture fixture;
    snprintf(fixture.target.attributes[0].value, sizeof(fixture.target.attributes[0].value), "TEST-BOARD-B");
    preflight::Plan plan;
    CHECK(run_plan(fixture, &plan));
    CHECK(has_diagnostic(plan, preflight::DIAGNOSTIC_HARDWARE_REQUIREMENT));
    return true;
}

bool missing_hardware_protection_map() {
    Fixture fixture;
    fixture.target.protection_map_complete = false;
    preflight::Plan plan;
    CHECK(run_plan(fixture, &plan));
    CHECK(has_diagnostic(plan, preflight::DIAGNOSTIC_PROTECTION_MAP_MISSING));
    return true;
}

bool destination_outside_flash() {
    Fixture fixture;
    fixture.recipe_definition.operations[0].destination_range.start = 0x10000;
    preflight::Plan plan;
    CHECK(run_plan(fixture, &plan));
    CHECK(has_diagnostic(plan, preflight::DIAGNOSTIC_DESTINATION_OUTSIDE_MEMORY));
    return true;
}

bool protected_region_overlap() {
    Fixture fixture;
    fixture.target.protected_regions[0].range = {recipe::ADDRESS_DEVICE_FLASH, 0x4000, 0x1000};
    preflight::Plan plan;
    CHECK(run_plan(fixture, &plan));
    CHECK(has_diagnostic(plan, preflight::DIAGNOSTIC_PROTECTED_REGION_OVERLAP));
    return true;
}

bool overlapping_write_destinations() {
    Fixture fixture;
    fixture.recipe_definition.operation_count = 4;
    fixture.recipe_definition.operations[1] = fixture.recipe_definition.operations[0];
    fixture.recipe_definition.operations[1].sequence = 1;
    snprintf(fixture.recipe_definition.operations[1].id,
             sizeof(fixture.recipe_definition.operations[1].id), "write-overlap");
    fixture.recipe_definition.operations[1].destination_range.start = 0x4800;
    fixture.recipe_definition.operations[2] = recipe::Operation{};
    fixture.recipe_definition.operations[2].type = recipe::OPERATION_VERIFY;
    fixture.recipe_definition.operations[2].sequence = 2;
    snprintf(fixture.recipe_definition.operations[2].id,
             sizeof(fixture.recipe_definition.operations[2].id), "verify-first");
    fixture.recipe_definition.operations[2].target_operation = 0;
    fixture.recipe_definition.operations[2].verification = recipe::VERIFY_READBACK_COMPARE;
    fixture.recipe_definition.operations[3] = fixture.recipe_definition.operations[2];
    fixture.recipe_definition.operations[3].sequence = 3;
    snprintf(fixture.recipe_definition.operations[3].id,
             sizeof(fixture.recipe_definition.operations[3].id), "verify-second");
    fixture.recipe_definition.operations[3].target_operation = 1;
    fixture.source_binding_count = 2;
    fixture.source_bindings[1] = fixture.source_bindings[0];
    fixture.source_bindings[1].operation_index = 1;
    preflight::Plan plan;
    CHECK(run_plan(fixture, &plan));
    CHECK(has_diagnostic(plan, preflight::DIAGNOSTIC_WRITE_DESTINATION_OVERLAP));
    return true;
}

bool source_range_outside_component() {
    Fixture fixture;
    fixture.recipe_definition.operations[0].source_range.start = 0x1800;
    preflight::Plan plan;
    CHECK(run_plan(fixture, &plan));
    CHECK(has_diagnostic(plan, preflight::DIAGNOSTIC_SOURCE_OUTSIDE_COMPONENT));
    return true;
}

bool source_destination_length_mismatch() {
    Fixture fixture;
    fixture.recipe_definition.operations[0].destination_range.length = 0x800;
    preflight::Plan plan;
    CHECK(run_plan(fixture, &plan));
    CHECK(has_diagnostic(plan, preflight::DIAGNOSTIC_SOURCE_DESTINATION_LENGTH));
    return true;
}

bool missing_backend() {
    Fixture fixture;
    fixture.capabilities.entries[0].available = false;
    preflight::Plan plan;
    CHECK(run_plan(fixture, &plan));
    CHECK(plan.outcome() == preflight::OUTCOME_BLOCKED_MISSING_BACKEND);
    CHECK(has_diagnostic(plan, preflight::DIAGNOSTIC_BACKEND_MISSING));
    return true;
}

bool missing_verified_backup() {
    Fixture fixture;
    fixture.backup.integrity_verified = false;
    preflight::Plan plan;
    CHECK(run_plan(fixture, &plan));
    CHECK(plan.outcome() == preflight::OUTCOME_BLOCKED_BACKUP_REQUIRED);
    CHECK(has_diagnostic(plan, preflight::DIAGNOSTIC_BACKUP_UNVERIFIED));
    return true;
}

bool backup_from_another_device() {
    Fixture fixture;
    snprintf(fixture.backup.target_device_id, sizeof(fixture.backup.target_device_id), "TEST-DEVICE-OTHER");
    preflight::Plan plan;
    CHECK(run_plan(fixture, &plan));
    CHECK(has_diagnostic(plan, preflight::DIAGNOSTIC_BACKUP_DEVICE_MISMATCH));
    return true;
}

bool missing_recovery_capability() {
    Fixture fixture;
    fixture.recovery.method_available = false;
    preflight::Plan plan;
    CHECK(run_plan(fixture, &plan));
    CHECK(plan.outcome() == preflight::OUTCOME_BLOCKED_RECOVERY_REQUIRED);
    CHECK(has_diagnostic(plan, preflight::DIAGNOSTIC_RECOVERY_MISSING));
    return true;
}

bool unsupported_operation() {
    Fixture fixture;
    fixture.recipe_definition.operations[0].type = (recipe::OperationType)99;
    preflight::Plan plan;
    CHECK(run_plan(fixture, &plan));
    CHECK(plan.outcome() == preflight::OUTCOME_BLOCKED_INVALID_INPUT);
    CHECK(has_diagnostic(plan, preflight::DIAGNOSTIC_UNSUPPORTED_OPERATION));
    return true;
}

bool plan_capacity_overflow() {
    Fixture fixture;
    fixture.recipe_definition.operation_count = preflight::MAX_PLAN_STEPS + 1;
    preflight::Plan plan;
    CHECK(run_plan(fixture, &plan));
    CHECK(has_diagnostic(plan, preflight::DIAGNOSTIC_PLAN_CAPACITY));
    CHECK(plan.step_count() == 0);
    return true;
}

bool no_execution_authority() {
    Fixture fixture;
    preflight::Plan plan;
    CHECK(run_plan(fixture, &plan));
    CHECK(plan.ready_for_future_executor());
    CHECK(plan.test_only_evidence());
    // Compile-time checks above prove no execute/install_allowed API and only
    // const step access. READY means descriptive planning checks only.
    return true;
}

bool destination_alignment() {
    Fixture fixture;
    fixture.recipe_definition.operations[0].destination_range.start = 0x4080;
    preflight::Plan plan;
    CHECK(run_plan(fixture, &plan));
    CHECK(has_diagnostic(plan, preflight::DIAGNOSTIC_DESTINATION_ALIGNMENT));
    return true;
}

bool missing_source_binding() {
    Fixture fixture;
    fixture.source_binding_count = 0;
    preflight::Plan plan;
    CHECK(run_plan(fixture, &plan));
    CHECK(has_diagnostic(plan, preflight::DIAGNOSTIC_SOURCE_BINDING));
    return true;
}

bool family_neutrality() {
    Fixture first;
    Fixture second;
    first.recognition_report.identity.family = recognition::FAMILY_JIANT;
    first.recognition_report.candidates[0].family = recognition::FAMILY_JIANT;
    first.recipe_definition.artifact_requirements[0].family = recognition::FAMILY_JIANT;
    second.recognition_report.identity.family = recognition::FAMILY_SKIFF;
    second.recognition_report.candidates[0].family = recognition::FAMILY_SKIFF;
    second.recipe_definition.artifact_requirements[0].family = recognition::FAMILY_SKIFF;
    preflight::Plan first_plan;
    preflight::Plan second_plan;
    CHECK(run_plan(first, &first_plan));
    CHECK(run_plan(second, &second_plan));
    CHECK(first_plan.ready_for_future_executor());
    CHECK(second_plan.ready_for_future_executor());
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
    run("valid synthetic planning scenario", valid_synthetic_planning);
    run("missing artifact binding", missing_artifact_binding);
    run("mismatched artifact binding", mismatched_artifact_binding);
    run("missing recipe trust verification", missing_recipe_trust_verification);
    run("claimed-only recipe trust", claimed_only_recipe_trust);
    run("mismatched recipe revision", mismatched_recipe_revision);
    run("mismatched recipe content identity", mismatched_recipe_content_identity);
    run("unknown firmware identity", unknown_firmware_identity);
    run("ambiguous recognition result", ambiguous_recognition_result);
    run("corrupted artifact", corrupted_artifact);
    run("incompatible hardware", incompatible_hardware);
    run("missing hardware protection map", missing_hardware_protection_map);
    run("destination outside flash", destination_outside_flash);
    run("protected-region overlap", protected_region_overlap);
    run("overlapping write destinations", overlapping_write_destinations);
    run("source range outside component", source_range_outside_component);
    run("source/destination length mismatch", source_destination_length_mismatch);
    run("missing backend", missing_backend);
    run("missing verified backup", missing_verified_backup);
    run("backup from another device", backup_from_another_device);
    run("missing recovery capability", missing_recovery_capability);
    run("unsupported operation", unsupported_operation);
    run("plan capacity overflow", plan_capacity_overflow);
    run("no execution authority", no_execution_authority);
    run("destination alignment", destination_alignment);
    run("missing source binding", missing_source_binding);
    run("firmware-family neutrality", family_neutrality);
    printf("%d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}