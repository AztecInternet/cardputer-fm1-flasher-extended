#include "recipe.h"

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
struct has_executable : std::false_type {};
template <typename T>
struct has_executable<T, std::void_t<decltype(&T::executable)>> : std::true_type {};

template <typename T, typename = void>
struct has_execute : std::false_type {};
template <typename T>
struct has_execute<T, std::void_t<decltype(&T::execute)>> : std::true_type {};

template <typename T, typename = void>
struct has_install_allowed : std::false_type {};
template <typename T>
struct has_install_allowed<T, std::void_t<decltype(&T::install_allowed)>> : std::true_type {};

template <typename T, typename = void>
struct has_bound_device : std::false_type {};
template <typename T>
struct has_bound_device<T, std::void_t<decltype(&T::bound_device)>> : std::true_type {};

static_assert(!has_executable<recipe::Definition>::value, "recipe definitions are not executable plans");
static_assert(!has_execute<recipe::Definition>::value, "recipe definitions do not execute operations");
static_assert(!has_install_allowed<recipe::Definition>::value, "recipe definitions do not grant install permission");
static_assert(!has_bound_device<recipe::Definition>::value, "recipe definitions are not bound to devices");
static_assert(!has_executable<recipe::ValidationReport>::value, "validation does not create an executable plan");

recipe::Definition make_valid_recipe(recognition::Family family = recognition::FAMILY_OTHER_DERIVATIVE) {
    recipe::Definition definition;
    snprintf(definition.recipe_id, sizeof(definition.recipe_id), "TEST.recipe.direct-write");
    definition.revision = 1;
    snprintf(definition.display_name, sizeof(definition.display_name), "Synthetic direct-write recipe");
    definition.provenance.kind = recipe::PROVENANCE_EXTERNAL;
    snprintf(definition.provenance.issuer, sizeof(definition.provenance.issuer), "TEST issuer");
    snprintf(definition.provenance.source_reference, sizeof(definition.provenance.source_reference),
             "TEST-only fixture provenance");

    definition.artifact_requirement_count = 1;
    recipe::ArtifactRequirement &artifact_requirement = definition.artifact_requirements[0];
    snprintf(artifact_requirement.id, sizeof(artifact_requirement.id), "package");
    artifact_requirement.format = artifact::FORMAT_FWSC;
    artifact_requirement.structure = artifact::STRUCTURE_VALID;
    artifact_requirement.integrity = artifact::INTEGRITY_VERIFIED;
    artifact_requirement.role = recognition::ROLE_FIRMWARE_PACKAGE;
    artifact_requirement.minimum_evidence = recognition::E2_FIRMWARE_MARKER;
    artifact_requirement.recognition_status = recognition::STATUS_RECOGNISED_LIMITED;
    artifact_requirement.family = family;
    snprintf(artifact_requirement.variant, sizeof(artifact_requirement.variant), "TEST variant");
    snprintf(artifact_requirement.version, sizeof(artifact_requirement.version), "TEST version");
    snprintf(artifact_requirement.hardware_target, sizeof(artifact_requirement.hardware_target), "TEST target");
    artifact_requirement.minimum_size = 0x1000;
    artifact_requirement.maximum_size = 0x20000;
    artifact_requirement.require_recognised_identity = true;
    artifact_requirement.require_unambiguous = true;

    definition.component_requirement_count = 1;
    recipe::ComponentRequirement &component = definition.component_requirements[0];
    snprintf(component.id, sizeof(component.id), "payload");
    component.artifact_requirement = 0;
    snprintf(component.name, sizeof(component.name), "test-payload.bin");
    component.require_name = true;
    component.component_type = 0x7001;
    component.require_type = true;
    component.integrity = artifact::INTEGRITY_VERIFIED;
    component.role = recognition::ROLE_APPLICATION_IMAGE;
    component.minimum_size = 0x1000;
    component.maximum_size = 0x1000;

    definition.hardware_requirement_count = 1;
    recipe::HardwareRequirement &hardware = definition.hardware_requirements[0];
    snprintf(hardware.namespace_id, sizeof(hardware.namespace_id), "TEST.device");
    snprintf(hardware.key, sizeof(hardware.key), "model");
    hardware.match = recipe::HARDWARE_MATCH_EXACT;
    snprintf(hardware.expected, sizeof(hardware.expected), "TEST-BOARD-A");
    hardware.minimum_evidence = recognition::E2_FIRMWARE_MARKER;
    hardware.require_verified_compatibility = true;

    definition.protected_region_count = 1;
    recipe::ProtectedRegion &protected_region = definition.protected_regions[0];
    snprintf(protected_region.id, sizeof(protected_region.id), "protected-prefix");
    protected_region.range.space = recipe::ADDRESS_DEVICE_FLASH;
    protected_region.range.start = 0;
    protected_region.range.length = 0x4000;

    definition.operation_count = 2;
    recipe::Operation &write = definition.operations[0];
    write.type = recipe::OPERATION_DIRECT_WRITE;
    write.sequence = 0;
    snprintf(write.id, sizeof(write.id), "write-app");
    write.source_artifact = 0;
    write.source_range.space = recipe::ADDRESS_ARTIFACT_BYTES;
    write.source_range.start = 0x1000;
    write.source_range.length = 0x1000;
    write.destination_range.space = recipe::ADDRESS_DEVICE_FLASH;
    write.destination_range.start = 0x4000;
    write.destination_range.length = 0x1000;
    write.verification_required = true;

    recipe::Operation &verify = definition.operations[1];
    verify.type = recipe::OPERATION_VERIFY;
    verify.sequence = 1;
    snprintf(verify.id, sizeof(verify.id), "verify-app");
    verify.target_operation = 0;
    verify.verification = recipe::VERIFY_READBACK_COMPARE;

    definition.backup.policy = recipe::BACKUP_REQUIRED;
    definition.backup.scope = recipe::BACKUP_SCOPE_AFFECTED_REGIONS;
    definition.backup.require_versioned_manifest = true;
    definition.backup.require_integrity = true;
    definition.backup.require_same_device = true;

    definition.recovery.policy = recipe::RECOVERY_REQUIRED;
    definition.recovery.require_prevalidated_restore = true;
    snprintf(definition.recovery.recovery_profile, sizeof(definition.recovery.recovery_profile),
             "TEST restore profile");
    return definition;
}

bool validate_ok(const recipe::Definition &definition, recipe::ValidationReport *report) {
    char err[128] = {};
    bool ok = recipe::validate(definition, report, err, sizeof(err));
    if (!ok) fprintf(stderr, "recipe::validate: %s\n", err);
    return ok;
}

bool validate_claim_ok(const recipe::TrustClaim &claim, recipe::ValidationReport *report) {
    char err[128] = {};
    bool ok = recipe::validate_trust_claim(claim, report, err, sizeof(err));
    if (!ok) fprintf(stderr, "recipe::validate_trust_claim: %s\n", err);
    return ok;
}

bool has_issue(const recipe::ValidationReport &report, recipe::ValidationCode code) {
    for (uint8_t i = 0; i < report.issue_count; i++) {
        if (report.issues[i].code == code) return true;
    }
    return false;
}

bool valid_synthetic_recipe() {
    recipe::ValidationReport report;
    CHECK(validate_ok(make_valid_recipe(), &report));
    CHECK(report.structurally_valid);
    CHECK(report.issue_count == 0);
    return true;
}

bool unsupported_schema_version() {
    recipe::Definition definition = make_valid_recipe();
    definition.schema_version = recipe::SCHEMA_VERSION + 1;
    recipe::ValidationReport report;
    CHECK(validate_ok(definition, &report));
    CHECK(!report.structurally_valid);
    CHECK(has_issue(report, recipe::VALIDATION_UNSUPPORTED_SCHEMA));
    return true;
}

bool missing_recipe_identity() {
    recipe::Definition definition = make_valid_recipe();
    definition.recipe_id[0] = 0;
    definition.revision = 0;
    recipe::ValidationReport report;
    CHECK(validate_ok(definition, &report));
    CHECK(has_issue(report, recipe::VALIDATION_MISSING_IDENTITY));
    return true;
}

bool missing_provenance() {
    recipe::Definition definition = make_valid_recipe();
    definition.provenance = recipe::Provenance{};
    recipe::ValidationReport report;
    CHECK(validate_ok(definition, &report));
    CHECK(has_issue(report, recipe::VALIDATION_MISSING_PROVENANCE));
    return true;
}

bool untrusted_recipe_representation() {
    recipe::Definition definition = make_valid_recipe();
    recipe::ValidationReport definition_report;
    CHECK(validate_ok(definition, &definition_report));
    CHECK(definition_report.structurally_valid);

    recipe::TrustClaim claim;
    snprintf(claim.recipe_id, sizeof(claim.recipe_id), "%s", definition.recipe_id);
    claim.recipe_revision = definition.revision;
    claim.state = recipe::TRUST_UNTRUSTED;
    recipe::ValidationReport trust_report;
    CHECK(validate_claim_ok(claim, &trust_report));
    CHECK(trust_report.structurally_valid);
    CHECK(claim.state == recipe::TRUST_UNTRUSTED);
    return true;
}

bool unknown_operation() {
    recipe::Definition definition = make_valid_recipe();
    definition.operations[0].type = (recipe::OperationType)99;
    recipe::ValidationReport report;
    CHECK(validate_ok(definition, &report));
    CHECK(has_issue(report, recipe::VALIDATION_UNKNOWN_OPERATION));
    return true;
}

bool invalid_operation_ordering() {
    recipe::Definition definition = make_valid_recipe();
    definition.operations[0] = definition.operations[1];
    definition.operations[0].sequence = 0;
    definition.operations[0].target_operation = 1;
    definition.operations[1] = recipe::Operation{};
    definition.operations[1].type = recipe::OPERATION_DIRECT_WRITE;
    definition.operations[1].sequence = 1;
    snprintf(definition.operations[1].id, sizeof(definition.operations[1].id), "late-write");
    recipe::ValidationReport report;
    CHECK(validate_ok(definition, &report));
    CHECK(has_issue(report, recipe::VALIDATION_INVALID_OPERATION_ORDER));
    return true;
}

bool destination_overflow() {
    recipe::Definition definition = make_valid_recipe();
    definition.operations[0].destination_range.start = UINT32_MAX - 7;
    definition.operations[0].destination_range.length = 16;
    recipe::ValidationReport report;
    CHECK(validate_ok(definition, &report));
    CHECK(has_issue(report, recipe::VALIDATION_DESTINATION_OVERFLOW));
    return true;
}

bool protected_region_overlap() {
    recipe::Definition definition = make_valid_recipe();
    definition.operations[0].destination_range.start = 0x3000;
    recipe::ValidationReport report;
    CHECK(validate_ok(definition, &report));
    CHECK(has_issue(report, recipe::VALIDATION_PROTECTED_OVERLAP));
    return true;
}

bool missing_artifact_requirements() {
    recipe::Definition definition = make_valid_recipe();
    definition.artifact_requirement_count = 0;
    recipe::ValidationReport report;
    CHECK(validate_ok(definition, &report));
    CHECK(has_issue(report, recipe::VALIDATION_MISSING_ARTIFACT_REQUIREMENT));
    return true;
}

bool ambiguous_hardware_constraints() {
    recipe::Definition definition = make_valid_recipe();
    definition.hardware_requirement_count = 0;
    recipe::ValidationReport report;
    CHECK(validate_ok(definition, &report));
    CHECK(has_issue(report, recipe::VALIDATION_AMBIGUOUS_HARDWARE));
    return true;
}

bool capacity_limits() {
    recipe::Definition definition = make_valid_recipe();
    definition.operation_count = recipe::MAX_OPERATIONS + 1;
    recipe::ValidationReport report;
    CHECK(validate_ok(definition, &report));
    CHECK(has_issue(report, recipe::VALIDATION_CAPACITY_EXCEEDED));
    return true;
}

bool conflicting_requirements() {
    recipe::Definition definition = make_valid_recipe();
    definition.artifact_requirement_count = 2;
    definition.artifact_requirements[1] = definition.artifact_requirements[0];
    definition.artifact_requirements[1].format = artifact::FORMAT_RAW_BINARY;
    recipe::ValidationReport report;
    CHECK(validate_ok(definition, &report));
    CHECK(has_issue(report, recipe::VALIDATION_CONFLICTING_REQUIREMENT));
    return true;
}

bool firmware_family_neutrality() {
    recipe::ValidationReport first;
    recipe::ValidationReport second;
    CHECK(validate_ok(make_valid_recipe(recognition::FAMILY_JIANT), &first));
    CHECK(validate_ok(make_valid_recipe(recognition::FAMILY_SKIFF), &second));
    CHECK(first.structurally_valid);
    CHECK(second.structurally_valid);
    return true;
}

bool no_execution_authority() {
    recipe::Definition definition = make_valid_recipe();
    recipe::ValidationReport report;
    CHECK(validate_ok(definition, &report));
    CHECK(report.structurally_valid);
    // Compile-time checks above ensure neither the definition nor validation
    // report has executable, execute, install_allowed or bound_device members.
    return true;
}

bool missing_backup_policy() {
    recipe::Definition definition = make_valid_recipe();
    definition.backup = recipe::BackupRequirement{};
    recipe::ValidationReport report;
    CHECK(validate_ok(definition, &report));
    CHECK(has_issue(report, recipe::VALIDATION_MISSING_BACKUP_POLICY));
    return true;
}

bool missing_recovery_policy() {
    recipe::Definition definition = make_valid_recipe();
    definition.recovery = recipe::RecoveryRequirement{};
    recipe::ValidationReport report;
    CHECK(validate_ok(definition, &report));
    CHECK(has_issue(report, recipe::VALIDATION_MISSING_RECOVERY_POLICY));
    return true;
}

bool missing_verification_stage() {
    recipe::Definition definition = make_valid_recipe();
    definition.operation_count = 1;
    recipe::ValidationReport report;
    CHECK(validate_ok(definition, &report));
    CHECK(has_issue(report, recipe::VALIDATION_MISSING_VERIFICATION));
    return true;
}

bool invalid_claimed_trust() {
    recipe::TrustClaim claim;
    snprintf(claim.recipe_id, sizeof(claim.recipe_id), "TEST.recipe.direct-write");
    claim.recipe_revision = 1;
    claim.state = recipe::TRUST_CLAIMED;
    recipe::ValidationReport report;
    CHECK(validate_claim_ok(claim, &report));
    CHECK(!report.structurally_valid);
    CHECK(has_issue(report, recipe::VALIDATION_INVALID_TRUST_CLAIM));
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
    run("valid synthetic recipe structure", valid_synthetic_recipe);
    run("unsupported schema version", unsupported_schema_version);
    run("missing recipe identity", missing_recipe_identity);
    run("missing provenance", missing_provenance);
    run("untrusted recipe representation", untrusted_recipe_representation);
    run("unknown operation", unknown_operation);
    run("invalid operation ordering", invalid_operation_ordering);
    run("destination overflow", destination_overflow);
    run("protected-region overlap", protected_region_overlap);
    run("missing artifact requirements", missing_artifact_requirements);
    run("ambiguous hardware constraints", ambiguous_hardware_constraints);
    run("capacity limits", capacity_limits);
    run("conflicting requirements", conflicting_requirements);
    run("firmware-family neutrality", firmware_family_neutrality);
    run("no execution authority", no_execution_authority);
    run("missing backup policy", missing_backup_policy);
    run("missing recovery policy", missing_recovery_policy);
    run("missing verification stage", missing_verification_stage);
    run("invalid claimed trust", invalid_claimed_trust);
    printf("%d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}