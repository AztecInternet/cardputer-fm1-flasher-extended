#include "recipe.h"

#include <stdio.h>
#include <string.h>

namespace recipe {
namespace {

static bool text_present(const char *text) {
    return text && text[0] != 0;
}

static bool same_text(const char *a, const char *b) {
    return strcmp(a ? a : "", b ? b : "") == 0;
}

static void add_issue(ValidationReport &report, ValidationCode code, uint8_t index, const char *text) {
    if (report.issue_count >= MAX_VALIDATION_ISSUES) return;
    ValidationIssue &issue = report.issues[report.issue_count++];
    issue.code = code;
    issue.index = index;
    snprintf(issue.text, sizeof(issue.text), "%s", text ? text : "");
}

static bool count_valid(uint8_t count, uint8_t maximum, ValidationReport &report, const char *name) {
    if (count <= maximum) return true;
    char text[112];
    snprintf(text, sizeof(text), "%s count exceeds fixed capacity", name);
    add_issue(report, VALIDATION_CAPACITY_EXCEEDED, NO_INDEX, text);
    return false;
}

static bool is_modifying(OperationType type) {
    return type == OPERATION_DIRECT_WRITE || type == OPERATION_OTA_TRANSFER;
}

static bool range_overflows(const AddressRange &range) {
    return range.length != 0 && range.start > UINT32_MAX - (range.length - 1);
}

static bool valid_format(artifact::Format format) {
    return format <= artifact::FORMAT_UNKNOWN_BINARY;
}

static bool valid_structure(artifact::StructureStatus status) {
    return status <= artifact::STRUCTURE_MALFORMED;
}

static bool valid_integrity(artifact::IntegrityStatus status) {
    return status <= artifact::INTEGRITY_FAILED;
}

static bool valid_role(recognition::ArtifactRole role) {
    return role <= recognition::ROLE_UNKNOWN_COMPONENT;
}

static bool valid_evidence(recognition::EvidenceLevel level) {
    return level <= recognition::E4_AUTHENTICATED_METADATA;
}

static bool valid_recognition_status(recognition::Status status) {
    return status <= recognition::STATUS_INCOMPATIBLE;
}

static bool valid_family(recognition::Family family) {
    return family <= recognition::FAMILY_OTHER_DERIVATIVE;
}

static void validate_identity_and_provenance(const Definition &definition, ValidationReport &report) {
    if (definition.schema_version != SCHEMA_VERSION) {
        add_issue(report, VALIDATION_UNSUPPORTED_SCHEMA, NO_INDEX, "unsupported recipe schema version");
    }
    if (!text_present(definition.recipe_id) || definition.revision == 0 || !text_present(definition.display_name)) {
        add_issue(report, VALIDATION_MISSING_IDENTITY, NO_INDEX,
                  "recipe id, positive revision and display name are required");
    }
    if (definition.provenance.kind == PROVENANCE_UNKNOWN || definition.provenance.kind > PROVENANCE_EXTERNAL ||
        !text_present(definition.provenance.issuer) ||
        !text_present(definition.provenance.source_reference)) {
        add_issue(report, VALIDATION_MISSING_PROVENANCE, NO_INDEX,
                  "recipe provenance kind, issuer and source reference are required");
    }
    if ((definition.provenance.kind == PROVENANCE_BUILTIN ||
         definition.provenance.kind == PROVENANCE_REVIEWED_LOCAL) &&
        !text_present(definition.provenance.review_reference)) {
        add_issue(report, VALIDATION_MISSING_PROVENANCE, NO_INDEX,
                  "built-in or reviewed-local provenance requires a review reference");
    }
}

static void validate_artifacts(const Definition &definition, uint8_t count, ValidationReport &report) {
    if (count == 0) {
        add_issue(report, VALIDATION_MISSING_ARTIFACT_REQUIREMENT, NO_INDEX,
                  "at least one artifact requirement is required");
        return;
    }
    for (uint8_t i = 0; i < count; i++) {
        const ArtifactRequirement &item = definition.artifact_requirements[i];
        if (!text_present(item.id) || !valid_format(item.format) || !valid_structure(item.structure) ||
            !valid_integrity(item.integrity) || !valid_role(item.role) || !valid_evidence(item.minimum_evidence) ||
            !valid_recognition_status(item.recognition_status) || !valid_family(item.family) ||
            (item.maximum_size != 0 && item.minimum_size > item.maximum_size)) {
            add_issue(report, VALIDATION_INVALID_REQUIREMENT, i, "invalid artifact requirement");
        }
        if (item.require_recognised_identity &&
            (item.family == recognition::FAMILY_UNKNOWN ||
             (item.recognition_status != recognition::STATUS_RECOGNISED_LIMITED &&
              item.recognition_status != recognition::STATUS_RECOGNISED_STRONG) ||
             item.minimum_evidence < recognition::E2_FIRMWARE_MARKER ||
             item.structure == artifact::STRUCTURE_MALFORMED ||
             item.integrity == artifact::INTEGRITY_FAILED)) {
            add_issue(report, VALIDATION_INVALID_REQUIREMENT, i,
                      "recognised identity requires a family, recognised outcome, non-failed artifact and E2 or stronger evidence");
        }
        if (!item.require_unambiguous && item.require_recognised_identity) {
            add_issue(report, VALIDATION_CONFLICTING_REQUIREMENT, i,
                      "a recognised identity requirement cannot permit ambiguity");
        }
        for (uint8_t j = 0; j < i; j++) {
            const ArtifactRequirement &other = definition.artifact_requirements[j];
            if (!same_text(item.id, other.id)) continue;
            add_issue(report, VALIDATION_CONFLICTING_REQUIREMENT, i,
                      "artifact requirement ids must be unique");
        }
    }
}

static void validate_components(const Definition &definition, uint8_t count, uint8_t artifact_count,
                                ValidationReport &report) {
    for (uint8_t i = 0; i < count; i++) {
        const ComponentRequirement &item = definition.component_requirements[i];
        if (!text_present(item.id) || item.artifact_requirement >= artifact_count ||
            (!item.require_name && !item.require_type && item.role == recognition::ROLE_UNKNOWN &&
             item.format == artifact::FORMAT_UNKNOWN) ||
            (item.require_name && !text_present(item.name)) || !valid_format(item.format) ||
            !valid_integrity(item.integrity) || !valid_role(item.role) || item.minimum_count == 0 ||
            item.maximum_count < item.minimum_count ||
            (item.maximum_size != 0 && item.minimum_size > item.maximum_size)) {
            add_issue(report, VALIDATION_INVALID_REQUIREMENT, i, "invalid component requirement");
        }
        for (uint8_t j = 0; j < i; j++) {
            if (same_text(item.id, definition.component_requirements[j].id)) {
                add_issue(report, VALIDATION_CONFLICTING_REQUIREMENT, i,
                          "component requirement ids must be unique");
            }
        }
    }
}

static void validate_hardware(const Definition &definition, uint8_t count, ValidationReport &report) {
    if (count == 0) {
        add_issue(report, VALIDATION_AMBIGUOUS_HARDWARE, NO_INDEX,
                  "at least one verified hardware compatibility requirement is required");
        return;
    }
    for (uint8_t i = 0; i < count; i++) {
        const HardwareRequirement &item = definition.hardware_requirements[i];
        if (!text_present(item.namespace_id) || !text_present(item.key) || !text_present(item.expected) ||
            item.match == HARDWARE_MATCH_UNKNOWN || item.match > HARDWARE_MATCH_ONE_OF ||
            (item.match == HARDWARE_MATCH_ONE_OF && !text_present(item.alternative)) ||
            !valid_evidence(item.minimum_evidence) || item.minimum_evidence < recognition::E2_FIRMWARE_MARKER ||
            !item.require_verified_compatibility) {
            add_issue(report, VALIDATION_AMBIGUOUS_HARDWARE, i,
                      "hardware constraints require explicit values, verified compatibility and E2 or stronger evidence");
        }
        for (uint8_t j = 0; j < i; j++) {
            const HardwareRequirement &other = definition.hardware_requirements[j];
            if (!same_text(item.namespace_id, other.namespace_id) || !same_text(item.key, other.key)) continue;
            if (!same_text(item.expected, other.expected) || !same_text(item.alternative, other.alternative) ||
                item.match != other.match) {
                add_issue(report, VALIDATION_AMBIGUOUS_HARDWARE, i,
                          "conflicting hardware requirements share a namespace and key");
            } else {
                add_issue(report, VALIDATION_CONFLICTING_REQUIREMENT, i,
                          "duplicate hardware requirement");
            }
        }
    }
}

static void validate_protected_regions(const Definition &definition, uint8_t count, ValidationReport &report) {
    for (uint8_t i = 0; i < count; i++) {
        const ProtectedRegion &region = definition.protected_regions[i];
        if (!text_present(region.id) || !range_valid(region.range) || region.range.space == ADDRESS_ARTIFACT_BYTES ||
            region.range.space == ADDRESS_OTA_LOGICAL) {
            add_issue(report, VALIDATION_INVALID_RANGE, i, "invalid protected memory region");
        }
        for (uint8_t j = 0; j < i; j++) {
            if (same_text(region.id, definition.protected_regions[j].id)) {
                add_issue(report, VALIDATION_CONFLICTING_REQUIREMENT, i,
                          "protected region ids must be unique");
            }
        }
    }
}

static void validate_backup_and_recovery(const Definition &definition, bool modifies,
                                         ValidationReport &report) {
    if (!modifies) return;
    if (definition.backup.policy > BACKUP_NOT_REQUIRED || definition.backup.scope > BACKUP_SCOPE_AFFECTED_REGIONS) {
        add_issue(report, VALIDATION_MISSING_BACKUP_POLICY, NO_INDEX,
                  "backup policy or scope has an unknown value");
    } else if (definition.backup.policy == BACKUP_UNSPECIFIED) {
        add_issue(report, VALIDATION_MISSING_BACKUP_POLICY, NO_INDEX,
                  "modifying recipes require an explicit backup policy");
    } else if (definition.backup.policy == BACKUP_REQUIRED) {
        if (definition.backup.scope == BACKUP_SCOPE_UNKNOWN || !definition.backup.require_versioned_manifest ||
            !definition.backup.require_integrity || !definition.backup.require_same_device) {
            add_issue(report, VALIDATION_MISSING_BACKUP_POLICY, NO_INDEX,
                      "required backups need scope, versioned manifest, integrity and same-device binding");
        }
    } else if (!text_present(definition.backup.exemption_reason)) {
        add_issue(report, VALIDATION_MISSING_BACKUP_POLICY, NO_INDEX,
                  "a backup exemption requires an explicit reason");
    }

    if (definition.recovery.policy > RECOVERY_NOT_REQUIRED) {
        add_issue(report, VALIDATION_MISSING_RECOVERY_POLICY, NO_INDEX,
                  "recovery policy has an unknown value");
    } else if (definition.recovery.policy == RECOVERY_UNSPECIFIED) {
        add_issue(report, VALIDATION_MISSING_RECOVERY_POLICY, NO_INDEX,
                  "modifying recipes require an explicit recovery policy");
    } else if (definition.recovery.policy == RECOVERY_REQUIRED) {
        if (!definition.recovery.require_prevalidated_restore ||
            !text_present(definition.recovery.recovery_profile)) {
            add_issue(report, VALIDATION_MISSING_RECOVERY_POLICY, NO_INDEX,
                      "required recovery needs a prevalidated restore path and profile");
        }
    } else if (!text_present(definition.recovery.exemption_reason)) {
        add_issue(report, VALIDATION_MISSING_RECOVERY_POLICY, NO_INDEX,
                  "a recovery exemption requires an explicit reason");
    }
}

static void validate_operations(const Definition &definition, uint8_t count, uint8_t artifact_count,
                                uint8_t protected_count, ValidationReport &report) {
    if (count == 0) {
        add_issue(report, VALIDATION_INVALID_OPERATION, NO_INDEX,
                  "at least one installation operation is required");
        return;
    }
    bool modifies = false;
    bool verified[MAX_OPERATIONS] = {};
    for (uint8_t i = 0; i < count; i++) {
        const Operation &operation = definition.operations[i];
        if (operation.sequence != i || !text_present(operation.id)) {
            add_issue(report, VALIDATION_INVALID_OPERATION_ORDER, i,
                      "operation sequence must be contiguous and ids are required");
        }
        for (uint8_t j = 0; j < i; j++) {
            if (same_text(operation.id, definition.operations[j].id)) {
                add_issue(report, VALIDATION_CONFLICTING_REQUIREMENT, i,
                          "operation ids must be unique");
            }
        }
        if (operation.type == OPERATION_UNKNOWN || operation.type > OPERATION_POST_INSTALL_REQUIREMENT) {
            add_issue(report, VALIDATION_UNKNOWN_OPERATION, i, "unknown or unsupported operation type");
            continue;
        }

        if (is_modifying(operation.type)) {
            modifies = true;
            if (range_overflows(operation.destination_range)) {
                add_issue(report, VALIDATION_DESTINATION_OVERFLOW, i,
                          "operation destination range overflows its address space");
            }
            if (operation.source_artifact >= artifact_count || !range_valid(operation.source_range) ||
                operation.source_range.space != ADDRESS_ARTIFACT_BYTES || !range_valid(operation.destination_range)) {
                add_issue(report, VALIDATION_INVALID_OPERATION, i,
                          "modifying operation has an invalid source or destination declaration");
            }
            if (operation.type == OPERATION_DIRECT_WRITE) {
                if ((operation.destination_range.space != ADDRESS_DEVICE_FLASH &&
                     operation.destination_range.space != ADDRESS_DEVICE_MEMORY) ||
                    text_present(operation.adapter_id) ||
                    operation.source_range.length != operation.destination_range.length) {
                    add_issue(report, VALIDATION_INVALID_OPERATION, i,
                              "direct-write requires equal source/destination lengths, a physical destination and no adapter");
                }
                if (protected_count == 0) {
                    add_issue(report, VALIDATION_INVALID_OPERATION, i,
                              "direct-write requires explicit protected-region declarations");
                }
                for (uint8_t p = 0; p < protected_count; p++) {
                    if (ranges_overlap(operation.destination_range, definition.protected_regions[p].range)) {
                        add_issue(report, VALIDATION_PROTECTED_OVERLAP, i,
                                  "direct-write destination overlaps a protected region");
                    }
                }
            } else if (operation.destination_range.space != ADDRESS_OTA_LOGICAL ||
                       !text_present(operation.adapter_id)) {
                add_issue(report, VALIDATION_INVALID_OPERATION, i,
                          "OTA transfer requires an explicit adapter and OTA logical destination");
            }
        } else if (operation.type == OPERATION_VERIFY) {
            if (operation.target_operation >= i || operation.target_operation >= count ||
                !is_modifying(definition.operations[operation.target_operation].type) ||
                operation.verification == VERIFY_UNKNOWN || operation.verification > VERIFY_BACKEND_ATTESTATION) {
                add_issue(report, VALIDATION_INVALID_OPERATION_ORDER, i,
                          "verification must reference an earlier modifying operation and a known method");
            } else {
                verified[operation.target_operation] = true;
            }
        } else {
            if (operation.target_operation >= i || operation.target_operation >= count ||
                !is_modifying(definition.operations[operation.target_operation].type) ||
                !text_present(operation.adapter_id) || !text_present(operation.requirement)) {
                add_issue(report, VALIDATION_INVALID_OPERATION_ORDER, i,
                          "post-install requirement must reference an earlier modifying operation and name an adapter requirement");
            }
        }
    }
    for (uint8_t i = 0; i < count; i++) {
        const Operation &operation = definition.operations[i];
        if (is_modifying(operation.type) && operation.verification_required && !verified[i]) {
            add_issue(report, VALIDATION_MISSING_VERIFICATION, i,
                      "operation requires a later verification stage");
        }
    }
    validate_backup_and_recovery(definition, modifies, report);
}

}  // namespace

bool range_valid(const AddressRange &range) {
    if (range.space == ADDRESS_UNKNOWN || range.space > ADDRESS_OTA_LOGICAL || range.length == 0) return false;
    return range.start <= UINT32_MAX - (range.length - 1);
}

bool ranges_overlap(const AddressRange &a, const AddressRange &b) {
    if (!range_valid(a) || !range_valid(b) || a.space != b.space) return false;
    uint32_t a_end = a.start + a.length - 1;
    uint32_t b_end = b.start + b.length - 1;
    return a.start <= b_end && b.start <= a_end;
}

bool validate(const Definition &definition, ValidationReport *out, char *err, size_t errlen) {
    if (!out) {
        if (err && errlen) snprintf(err, errlen, "No recipe validation report destination");
        return false;
    }
    *out = ValidationReport{};
    validate_identity_and_provenance(definition, *out);

    bool artifacts_ok = count_valid(definition.artifact_requirement_count, MAX_ARTIFACT_REQUIREMENTS,
                                    *out, "artifact requirement");
    bool components_ok = count_valid(definition.component_requirement_count, MAX_COMPONENT_REQUIREMENTS,
                                     *out, "component requirement");
    bool hardware_ok = count_valid(definition.hardware_requirement_count, MAX_HARDWARE_REQUIREMENTS,
                                   *out, "hardware requirement");
    bool protected_ok = count_valid(definition.protected_region_count, MAX_PROTECTED_REGIONS,
                                    *out, "protected region");
    bool operations_ok = count_valid(definition.operation_count, MAX_OPERATIONS, *out, "operation");

    uint8_t artifact_count = artifacts_ok ? definition.artifact_requirement_count : MAX_ARTIFACT_REQUIREMENTS;
    uint8_t component_count = components_ok ? definition.component_requirement_count : MAX_COMPONENT_REQUIREMENTS;
    uint8_t hardware_count = hardware_ok ? definition.hardware_requirement_count : MAX_HARDWARE_REQUIREMENTS;
    uint8_t protected_count = protected_ok ? definition.protected_region_count : MAX_PROTECTED_REGIONS;
    uint8_t operation_count = operations_ok ? definition.operation_count : MAX_OPERATIONS;

    validate_artifacts(definition, artifact_count, *out);
    validate_components(definition, component_count, artifact_count, *out);
    validate_hardware(definition, hardware_count, *out);
    validate_protected_regions(definition, protected_count, *out);
    validate_operations(definition, operation_count, artifact_count, protected_count, *out);

    out->structurally_valid = out->issue_count == 0;
    if (err && errlen) err[0] = 0;
    return true;
}

bool validate_trust_claim(const TrustClaim &claim, ValidationReport *out, char *err, size_t errlen) {
    if (!out) {
        if (err && errlen) snprintf(err, errlen, "No trust validation report destination");
        return false;
    }
    *out = ValidationReport{};
    if (claim.schema_version != SCHEMA_VERSION || !text_present(claim.recipe_id) || claim.recipe_revision == 0 ||
        claim.state > TRUST_VERIFIED || claim.basis > TRUST_BASIS_AUTHENTICATED_METADATA) {
        add_issue(*out, VALIDATION_INVALID_TRUST_CLAIM, NO_INDEX, "invalid trust claim identity or enum value");
    }
    if (claim.state == TRUST_UNTRUSTED) {
        if (claim.basis != TRUST_BASIS_NONE || text_present(claim.authority) ||
            text_present(claim.verification_reference)) {
            add_issue(*out, VALIDATION_INVALID_TRUST_CLAIM, NO_INDEX,
                      "untrusted claims must not carry a trust basis or verifier");
        }
    } else if (claim.basis == TRUST_BASIS_NONE || !text_present(claim.authority) ||
               !text_present(claim.verification_reference)) {
        add_issue(*out, VALIDATION_INVALID_TRUST_CLAIM, NO_INDEX,
                  "claimed or verified trust requires an external basis, authority and reference");
    }
    out->structurally_valid = out->issue_count == 0;
    if (err && errlen) err[0] = 0;
    return true;
}

const char *operation_name(OperationType type) {
    switch (type) {
        case OPERATION_DIRECT_WRITE: return "direct write";
        case OPERATION_OTA_TRANSFER: return "OTA transfer";
        case OPERATION_VERIFY: return "verification";
        case OPERATION_POST_INSTALL_REQUIREMENT: return "post-install requirement";
        default: return "unknown";
    }
}

const char *address_space_name(AddressSpace space) {
    switch (space) {
        case ADDRESS_ARTIFACT_BYTES: return "artifact bytes";
        case ADDRESS_DEVICE_FLASH: return "device flash";
        case ADDRESS_DEVICE_MEMORY: return "device memory";
        case ADDRESS_OTA_LOGICAL: return "OTA logical";
        default: return "unknown";
    }
}

const char *trust_state_name(TrustState state) {
    switch (state) {
        case TRUST_CLAIMED: return "claimed";
        case TRUST_VERIFIED: return "verified by external authority";
        default: return "untrusted";
    }
}

}  // namespace recipe