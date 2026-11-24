#include "preflight.h"

#include <stdio.h>
#include <string.h>

namespace preflight {
namespace {

struct Draft {
    bool test_only_evidence = false;
    ContentIdentity recipe_content = {};
    ContentIdentity artifact_content = {};
    uint8_t step_count = 0;
    uint8_t diagnostic_count = 0;
    PlannedStep steps[MAX_PLAN_STEPS] = {};
    Diagnostic diagnostics[MAX_DIAGNOSTICS] = {};
};

struct State {
    bool invalid = false;
    bool unbound = false;
    bool untrusted = false;
    bool incompatible = false;
    bool unsafe_memory = false;
    bool missing_backend = false;
    bool backup_required = false;
    bool recovery_required = false;
};

static bool text_present(const char *text) { return text && text[0] != 0; }
static bool same_text(const char *a, const char *b) { return strcmp(a ? a : "", b ? b : "") == 0; }

static void copy_text(char *dst, size_t len, const char *src) {
    snprintf(dst, len, "%s", src ? src : "");
}

static void add_diagnostic(Draft &draft, DiagnosticCode code, uint8_t requirement, uint8_t operation,
                           uint16_t node, const char *text) {
    if (draft.diagnostic_count >= MAX_DIAGNOSTICS) return;
    Diagnostic &diagnostic = draft.diagnostics[draft.diagnostic_count++];
    diagnostic.code = code;
    diagnostic.requirement_index = requirement;
    diagnostic.operation_index = operation;
    diagnostic.artifact_node = node;
    copy_text(diagnostic.text, sizeof(diagnostic.text), text);
}

static bool externally_verified(bool verified, VerificationOrigin origin,
                                const char *authority, const char *reference) {
    return verified && origin != VERIFICATION_ORIGIN_UNKNOWN && text_present(authority) && text_present(reference);
}

static bool report_shape_valid(const artifact::Report &report) {
    if (report.node_count == 0 || report.node_count > artifact::MAX_NODES ||
        report.root == artifact::NO_NODE || report.root >= report.node_count ||
        report.warning_count > artifact::MAX_WARNINGS) return false;
    for (uint16_t i = 0; i < report.node_count; i++) {
        const artifact::Node &node = report.nodes[i];
        if ((node.parent != artifact::NO_NODE && node.parent >= report.node_count) ||
            (node.first_child != artifact::NO_NODE && node.first_child >= report.node_count) ||
            (node.next_sibling != artifact::NO_NODE && node.next_sibling >= report.node_count)) return false;
    }
    return report.nodes[report.root].parent == artifact::NO_NODE;
}

static bool recognition_shape_valid(const recognition::Report &report, uint16_t artifact_node_count) {
    if (report.status > recognition::STATUS_INCOMPATIBLE ||
        report.confidence > recognition::CONFIDENCE_AUTHENTICATED ||
        report.candidate_count > recognition::MAX_CANDIDATES ||
        report.evidence_count > recognition::MAX_EVIDENCE ||
        report.conflict_count > recognition::MAX_CONFLICTS ||
        report.warning_count > recognition::MAX_WARNINGS ||
        report.role_count > recognition::MAX_ROLE_CLAIMS) return false;
    bool recognised = report.status == recognition::STATUS_RECOGNISED_LIMITED ||
                      report.status == recognition::STATUS_RECOGNISED_STRONG;
    if (recognised != report.identity.known) return false;
    bool selected_candidate = false;
    for (uint8_t i = 0; i < report.candidate_count; i++) {
        const recognition::Candidate &candidate = report.candidates[i];
        if (candidate.family > recognition::FAMILY_OTHER_DERIVATIVE ||
            candidate.role > recognition::ROLE_UNKNOWN_COMPONENT ||
            candidate.highest_evidence > recognition::E4_AUTHENTICATED_METADATA) return false;
        if (report.identity.known && candidate.family == report.identity.family &&
            same_text(candidate.variant, report.identity.variant) &&
            same_text(candidate.version, report.identity.version) &&
            same_text(candidate.hardware_target, report.identity.hardware_target)) {
            selected_candidate = true;
        }
    }
    if (recognised && !selected_candidate) return false;
    for (uint8_t i = 0; i < report.evidence_count; i++) {
        if (report.evidence[i].level > recognition::E4_AUTHENTICATED_METADATA) return false;
        if (report.evidence[i].node != artifact::NO_NODE && report.evidence[i].node >= artifact_node_count) return false;
        if (report.evidence[i].candidate != recognition::NO_CANDIDATE &&
            report.evidence[i].candidate >= report.candidate_count) return false;
    }
    for (uint8_t i = 0; i < report.role_count; i++) {
        if (report.roles[i].role > recognition::ROLE_UNKNOWN_COMPONENT ||
            report.roles[i].evidence > recognition::E4_AUTHENTICATED_METADATA) return false;
        if (report.roles[i].node != artifact::NO_NODE && report.roles[i].node >= artifact_node_count) return false;
    }
    for (uint8_t i = 0; i < report.conflict_count; i++) {
        if (report.conflicts[i].first_candidate >= report.candidate_count ||
            report.conflicts[i].second_candidate >= report.candidate_count) return false;
    }
    return true;
}

static bool range_contains(uint32_t outer_start, uint32_t outer_length,
                           uint32_t inner_start, uint32_t inner_length) {
    if (outer_length == 0 || inner_length == 0 || inner_start < outer_start) return false;
    uint32_t relative = inner_start - outer_start;
    return relative <= outer_length && inner_length <= outer_length - relative;
}

static bool role_matches(const recognition::Report &report, uint16_t node,
                         recognition::ArtifactRole role, recognition::EvidenceLevel minimum,
                         bool require_unambiguous) {
    if (role == recognition::ROLE_UNKNOWN) return true;
    for (uint8_t i = 0; i < report.role_count; i++) {
        const recognition::RoleClaim &claim = report.roles[i];
        if (claim.node == node && claim.role == role && claim.evidence >= minimum &&
            (!require_unambiguous || !claim.ambiguous)) return true;
    }
    return false;
}

static bool evidence_reaches(const recognition::Report &report, recognition::EvidenceLevel minimum) {
    for (uint8_t i = 0; i < report.evidence_count; i++) {
        if (report.evidence[i].level >= minimum) return true;
    }
    return false;
}

static void validate_bindings(const Inputs &inputs, Draft &draft, State &state) {
    const ArtifactBindingDecision &binding = inputs.artifact_binding;
    if (!externally_verified(binding.verified, binding.origin, binding.authority,
                             binding.verification_reference) ||
        !content_identity_valid(binding.artifact_content) ||
        !content_identity_valid(binding.inspected_content) ||
        !content_identity_valid(binding.recognised_content)) {
        state.unbound = true;
        add_diagnostic(draft, DIAGNOSTIC_MISSING_ARTIFACT_BINDING, NO_INDEX, NO_INDEX,
                       artifact::NO_NODE,
                       "artifact inspection and recognition require an externally verified content binding");
    } else if (!content_identity_equal(binding.artifact_content, binding.inspected_content) ||
               !content_identity_equal(binding.artifact_content, binding.recognised_content)) {
        state.unbound = true;
        add_diagnostic(draft, DIAGNOSTIC_MISMATCHED_ARTIFACT_BINDING, NO_INDEX, NO_INDEX,
                       artifact::NO_NODE,
                       "artifact, inspection and recognition content identities do not match");
    } else {
        draft.artifact_content = binding.artifact_content;
        if (binding.origin == VERIFICATION_ORIGIN_TEST_ONLY) draft.test_only_evidence = true;
    }

    if (inputs.trust_claim) {
        recipe::ValidationReport trust_shape;
        char trust_error[96] = {};
        if (!recipe::validate_trust_claim(*inputs.trust_claim, &trust_shape,
                                          trust_error, sizeof(trust_error)) ||
            !trust_shape.structurally_valid || inputs.trust_claim->state != recipe::TRUST_VERIFIED) {
            add_diagnostic(draft, DIAGNOSTIC_CLAIMED_TRUST_INSUFFICIENT, NO_INDEX, NO_INDEX,
                           artifact::NO_NODE,
                           "recipe TrustClaim is descriptive only and cannot establish independent trust");
        }
    }

    const RecipeTrustDecision &trust = inputs.recipe_trust;
    if (!externally_verified(trust.independently_verified, trust.origin, trust.authority,
                             trust.verification_reference) ||
        !content_identity_valid(trust.supplied_recipe_content) ||
        !content_identity_valid(trust.verified_recipe_content)) {
        state.untrusted = true;
        add_diagnostic(draft, DIAGNOSTIC_MISSING_RECIPE_TRUST, NO_INDEX, NO_INDEX,
                       artifact::NO_NODE,
                       "recipe requires an independent trust decision bound to exact content");
        return;
    }
    if (!same_text(trust.recipe_id, inputs.recipe_definition.recipe_id)) {
        state.untrusted = true;
        add_diagnostic(draft, DIAGNOSTIC_RECIPE_IDENTITY_MISMATCH, NO_INDEX, NO_INDEX,
                       artifact::NO_NODE, "trusted recipe id does not match the supplied definition");
    }
    if (trust.recipe_revision != inputs.recipe_definition.revision) {
        state.untrusted = true;
        add_diagnostic(draft, DIAGNOSTIC_RECIPE_REVISION_MISMATCH, NO_INDEX, NO_INDEX,
                       artifact::NO_NODE, "trusted recipe revision does not match the supplied definition");
    }
    if (!content_identity_equal(trust.supplied_recipe_content, trust.verified_recipe_content)) {
        state.untrusted = true;
        add_diagnostic(draft, DIAGNOSTIC_RECIPE_CONTENT_MISMATCH, NO_INDEX, NO_INDEX,
                       artifact::NO_NODE, "supplied recipe content does not match independently verified content");
    } else {
        draft.recipe_content = trust.verified_recipe_content;
    }
    if (trust.origin == VERIFICATION_ORIGIN_TEST_ONLY) draft.test_only_evidence = true;
}

static void validate_recipe(const Inputs &inputs, Draft &draft, State &state) {
    if (inputs.recipe_definition.operation_count > MAX_PLAN_STEPS) {
        state.invalid = true;
        add_diagnostic(draft, DIAGNOSTIC_PLAN_CAPACITY, NO_INDEX, NO_INDEX, artifact::NO_NODE,
                       "recipe operation count exceeds preflight plan capacity");
    }
    recipe::ValidationReport report;
    char error[128] = {};
    if (!recipe::validate(inputs.recipe_definition, &report, error, sizeof(error))) {
        state.invalid = true;
        add_diagnostic(draft, DIAGNOSTIC_INVALID_RECIPE, NO_INDEX, NO_INDEX, artifact::NO_NODE,
                       error[0] ? error : "recipe validator API failed");
        return;
    }
    if (!report.structurally_valid) {
        state.invalid = true;
        for (uint8_t i = 0; i < report.issue_count && draft.diagnostic_count < MAX_DIAGNOSTICS; i++) {
            add_diagnostic(draft, DIAGNOSTIC_INVALID_RECIPE, report.issues[i].index, NO_INDEX,
                           artifact::NO_NODE, report.issues[i].text);
        }
    }
}

static void validate_recognition(const Inputs &inputs, Draft &draft, State &state) {
    const recognition::Report &report = inputs.recognition_report;
    if (report.status == recognition::STATUS_CORRUPTED ||
        report.status == recognition::STATUS_MALFORMED ||
        report.status == recognition::STATUS_UNSUPPORTED) {
        state.invalid = true;
        add_diagnostic(draft, DIAGNOSTIC_ARTIFACT_CORRUPTED, NO_INDEX, NO_INDEX,
                       inputs.artifact_report.root,
                       "recognition reports corrupted, malformed or unsupported artifact content");
    }
    if (report.status == recognition::STATUS_AMBIGUOUS) {
        state.incompatible = true;
        add_diagnostic(draft, DIAGNOSTIC_RECOGNITION_AMBIGUOUS, NO_INDEX, NO_INDEX,
                       inputs.artifact_report.root, "recognition result is ambiguous");
    }
    if (report.conflict_count > 0) {
        state.incompatible = true;
        add_diagnostic(draft, DIAGNOSTIC_RECOGNITION_CONFLICT, NO_INDEX, NO_INDEX,
                       inputs.artifact_report.root, "recognition report contains conflicting identity claims");
    }
}

static void validate_artifact_requirements(const Inputs &inputs, Draft &draft, State &state) {
    const artifact::Node &root = inputs.artifact_report.nodes[inputs.artifact_report.root];
    uint8_t count = inputs.recipe_definition.artifact_requirement_count;
    if (count > recipe::MAX_ARTIFACT_REQUIREMENTS) count = recipe::MAX_ARTIFACT_REQUIREMENTS;
    for (uint8_t i = 0; i < count; i++) {
        const recipe::ArtifactRequirement &requirement = inputs.recipe_definition.artifact_requirements[i];
        bool ok = true;
        if (requirement.format != artifact::FORMAT_UNKNOWN && root.format != requirement.format) ok = false;
        if (root.structure != requirement.structure || root.integrity != requirement.integrity) ok = false;
        if (root.size < requirement.minimum_size ||
            (requirement.maximum_size != 0 && root.size > requirement.maximum_size)) ok = false;
        if (!role_matches(inputs.recognition_report, inputs.artifact_report.root, requirement.role,
                          requirement.minimum_evidence, requirement.require_unambiguous)) ok = false;
        if (!evidence_reaches(inputs.recognition_report, requirement.minimum_evidence)) ok = false;
        if (inputs.recognition_report.status != requirement.recognition_status) ok = false;
        if (requirement.require_unambiguous &&
            (inputs.recognition_report.status == recognition::STATUS_AMBIGUOUS ||
             inputs.recognition_report.conflict_count != 0)) ok = false;
        if (requirement.require_recognised_identity) {
            const recognition::Identity &identity = inputs.recognition_report.identity;
            if (!identity.known || inputs.recognition_report.status == recognition::STATUS_UNKNOWN) {
                state.incompatible = true;
                add_diagnostic(draft, DIAGNOSTIC_RECOGNITION_UNKNOWN, i, NO_INDEX,
                               inputs.artifact_report.root,
                               "recipe requires a recognised identity but recognition is unknown");
                ok = false;
            } else if (identity.family != requirement.family ||
                       (text_present(requirement.variant) && !same_text(identity.variant, requirement.variant)) ||
                       (text_present(requirement.version) && !same_text(identity.version, requirement.version)) ||
                       (text_present(requirement.hardware_target) &&
                        !same_text(identity.hardware_target, requirement.hardware_target))) {
                ok = false;
            }
        }
        if (!ok) {
            state.incompatible = true;
            add_diagnostic(draft, DIAGNOSTIC_ARTIFACT_REQUIREMENT, i, NO_INDEX,
                           inputs.artifact_report.root,
                           "inspected artifact or recognition result does not satisfy recipe requirement");
        }
    }
}

static bool component_matches(const Inputs &inputs, const recipe::ComponentRequirement &requirement,
                              uint16_t node_index) {
    if (node_index >= inputs.artifact_report.node_count || node_index == inputs.artifact_report.root) return false;
    const artifact::Node &node = inputs.artifact_report.nodes[node_index];
    if (node.parent != inputs.artifact_report.root) return false;
    if (requirement.require_name && !same_text(node.name, requirement.name)) return false;
    if (requirement.require_type && node.component_type != requirement.component_type) return false;
    if (requirement.format != artifact::FORMAT_UNKNOWN && node.format != requirement.format) return false;
    if (node.integrity != requirement.integrity) return false;
    if (node.size < requirement.minimum_size ||
        (requirement.maximum_size != 0 && node.size > requirement.maximum_size)) return false;
    if (!role_matches(inputs.recognition_report, node_index, requirement.role,
                      recognition::E0_WEAK_HINT, true)) return false;
    return true;
}

static void validate_component_requirements(const Inputs &inputs, Draft &draft, State &state) {
    uint8_t requirement_count = inputs.recipe_definition.component_requirement_count;
    if (requirement_count > recipe::MAX_COMPONENT_REQUIREMENTS) requirement_count = recipe::MAX_COMPONENT_REQUIREMENTS;
    for (uint8_t i = 0; i < requirement_count; i++) {
        const recipe::ComponentRequirement &requirement = inputs.recipe_definition.component_requirements[i];
        uint8_t count = 0;
        for (uint16_t node = 0; node < inputs.artifact_report.node_count; node++) {
            if (component_matches(inputs, requirement, node) && count != UINT8_MAX) count++;
        }
        if (count < requirement.minimum_count || count > requirement.maximum_count) {
            state.incompatible = true;
            add_diagnostic(draft, DIAGNOSTIC_COMPONENT_REQUIREMENT, i, NO_INDEX,
                           artifact::NO_NODE,
                           "artifact component count or properties do not satisfy recipe requirement");
        }
    }
}

static void validate_target(const Inputs &inputs, Draft &draft, State &state) {
    const TargetDescriptor &target = inputs.target;
    if (!externally_verified(target.identity_verified, target.verification_origin,
                             target.authority, target.verification_reference) ||
        !text_present(target.device_id) || !text_present(target.hardware_variant)) {
        state.incompatible = true;
        add_diagnostic(draft, DIAGNOSTIC_HARDWARE_IDENTITY, NO_INDEX, NO_INDEX,
                       artifact::NO_NODE, "target identity and hardware variant are not independently verified");
    }
    if (target.verification_origin == VERIFICATION_ORIGIN_TEST_ONLY) draft.test_only_evidence = true;
    if (target.attribute_count > MAX_TARGET_ATTRIBUTES || target.memory_region_count > MAX_MEMORY_REGIONS ||
        target.protected_region_count > MAX_TARGET_PROTECTED_REGIONS) {
        state.invalid = true;
        add_diagnostic(draft, DIAGNOSTIC_INVALID_INPUT, NO_INDEX, NO_INDEX, artifact::NO_NODE,
                       "target descriptor exceeds fixed capacities");
        return;
    }
    uint8_t hardware_count = inputs.recipe_definition.hardware_requirement_count;
    if (hardware_count > recipe::MAX_HARDWARE_REQUIREMENTS) hardware_count = recipe::MAX_HARDWARE_REQUIREMENTS;
    for (uint8_t i = 0; i < hardware_count; i++) {
        const recipe::HardwareRequirement &requirement = inputs.recipe_definition.hardware_requirements[i];
        bool matched = false;
        for (uint8_t a = 0; a < target.attribute_count; a++) {
            const TargetAttribute &attribute = target.attributes[a];
            if (!same_text(attribute.namespace_id, requirement.namespace_id) ||
                !same_text(attribute.key, requirement.key)) continue;
            bool value_ok = same_text(attribute.value, requirement.expected) ||
                            (requirement.match == recipe::HARDWARE_MATCH_ONE_OF &&
                             same_text(attribute.value, requirement.alternative));
            if (value_ok && attribute.verified && attribute.evidence >= requirement.minimum_evidence) matched = true;
        }
        if (!matched) {
            state.incompatible = true;
            add_diagnostic(draft, DIAGNOSTIC_HARDWARE_REQUIREMENT, i, NO_INDEX,
                           artifact::NO_NODE, "target does not satisfy a verified hardware compatibility requirement");
        }
    }
    if (!target.protection_map_complete || !target.protection_map_authoritative) {
        state.unsafe_memory = true;
        add_diagnostic(draft, DIAGNOSTIC_PROTECTION_MAP_MISSING, NO_INDEX, NO_INDEX,
                       artifact::NO_NODE, "authoritative complete target protection map is required");
    }
    for (uint8_t i = 0; i < target.memory_region_count; i++) {
        const MemoryRegion &region = target.memory_regions[i];
        recipe::AddressRange range{region.space, region.start, region.length};
        if (!region.authoritative || !recipe::range_valid(range) || region.write_alignment == 0 ||
            (region.write_alignment & (region.write_alignment - 1)) != 0) {
            state.unsafe_memory = true;
            add_diagnostic(draft, DIAGNOSTIC_MEMORY_GEOMETRY, i, NO_INDEX,
                           artifact::NO_NODE, "target memory geometry is incomplete or invalid");
        }
    }
    for (uint8_t i = 0; i < target.protected_region_count; i++) {
        const recipe::AddressRange &protected_range = target.protected_regions[i].range;
        bool contained = false;
        for (uint8_t m = 0; m < target.memory_region_count; m++) {
            const MemoryRegion &memory = target.memory_regions[m];
            if (memory.authoritative && memory.space == protected_range.space &&
                range_contains(memory.start, memory.length, protected_range.start, protected_range.length)) {
                contained = true;
            }
        }
        if (!recipe::range_valid(protected_range) || !contained) {
            state.unsafe_memory = true;
            add_diagnostic(draft, DIAGNOSTIC_MEMORY_GEOMETRY, i, NO_INDEX,
                           artifact::NO_NODE,
                           "target protected region is invalid or outside authoritative memory geometry");
        }
    }
}

static const SourceBinding *find_source_binding(const Inputs &inputs, uint8_t operation) {
    if (!inputs.source_bindings) return nullptr;
    const SourceBinding *found = nullptr;
    uint8_t count = inputs.source_binding_count;
    if (count > MAX_SOURCE_BINDINGS) count = MAX_SOURCE_BINDINGS;
    for (uint8_t i = 0; i < count; i++) {
        if (inputs.source_bindings[i].operation_index != operation) continue;
        if (found) return nullptr;
        found = &inputs.source_bindings[i];
    }
    return found;
}

static bool capability_available(const CapabilitySet &set, CapabilityKind kind, const char *adapter,
                                 recipe::VerificationMethod verification) {
    if (set.count > MAX_CAPABILITIES) return false;
    for (uint8_t i = 0; i < set.count; i++) {
        const Capability &capability = set.entries[i];
        if (capability.kind == CAPABILITY_UNKNOWN || capability.kind > CAPABILITY_POST_INSTALL) continue;
        if (capability.kind != kind || !capability.available || !capability.externally_verified) continue;
        if (text_present(adapter) && !same_text(capability.adapter_id, adapter)) continue;
        if (verification != recipe::VERIFY_UNKNOWN && capability.verification != verification) continue;
        return true;
    }
    return false;
}

static const MemoryRegion *containing_memory(const TargetDescriptor &target,
                                             const recipe::AddressRange &range) {
    uint8_t count = target.memory_region_count;
    if (count > MAX_MEMORY_REGIONS) count = MAX_MEMORY_REGIONS;
    for (uint8_t i = 0; i < count; i++) {
        const MemoryRegion &memory = target.memory_regions[i];
        if (memory.space == range.space && memory.writable && memory.authoritative &&
            range_contains(memory.start, memory.length, range.start, range.length)) return &memory;
    }
    return nullptr;
}

static void validate_memory_operation(const Inputs &inputs, Draft &draft, State &state,
                                      uint8_t operation_index) {
    const recipe::Operation &operation = inputs.recipe_definition.operations[operation_index];
    if (operation.destination_range.space == recipe::ADDRESS_OTA_LOGICAL) {
        for (uint8_t previous = 0; previous < operation_index; previous++) {
            const recipe::Operation &other = inputs.recipe_definition.operations[previous];
            if (other.type == recipe::OPERATION_OTA_TRANSFER &&
                recipe::ranges_overlap(operation.destination_range, other.destination_range)) {
                state.unsafe_memory = true;
                add_diagnostic(draft, DIAGNOSTIC_WRITE_DESTINATION_OVERLAP, NO_INDEX, operation_index,
                               artifact::NO_NODE, "OTA logical destination ranges overlap");
            }
        }
        return;
    }
    const MemoryRegion *memory = containing_memory(inputs.target, operation.destination_range);
    if (!memory) {
        state.unsafe_memory = true;
        add_diagnostic(draft, DIAGNOSTIC_DESTINATION_OUTSIDE_MEMORY, NO_INDEX, operation_index,
                       artifact::NO_NODE, "operation destination is outside authoritative writable memory geometry");
    } else if (operation.destination_range.start % memory->write_alignment != 0 ||
               operation.destination_range.length % memory->write_alignment != 0) {
        state.unsafe_memory = true;
        add_diagnostic(draft, DIAGNOSTIC_DESTINATION_ALIGNMENT, NO_INDEX, operation_index,
                       artifact::NO_NODE, "operation destination violates target write alignment");
    }
    uint8_t protected_count = inputs.target.protected_region_count;
    if (protected_count > MAX_TARGET_PROTECTED_REGIONS) protected_count = MAX_TARGET_PROTECTED_REGIONS;
    for (uint8_t p = 0; p < protected_count; p++) {
        if (recipe::ranges_overlap(operation.destination_range, inputs.target.protected_regions[p].range)) {
            state.unsafe_memory = true;
            add_diagnostic(draft, DIAGNOSTIC_PROTECTED_REGION_OVERLAP, p, operation_index,
                           artifact::NO_NODE, "operation destination overlaps an authoritative target protected region");
        }
    }
    for (uint8_t previous = 0; previous < operation_index; previous++) {
        const recipe::Operation &other = inputs.recipe_definition.operations[previous];
        if ((other.type == recipe::OPERATION_DIRECT_WRITE || other.type == recipe::OPERATION_OTA_TRANSFER) &&
            recipe::ranges_overlap(operation.destination_range, other.destination_range)) {
            state.unsafe_memory = true;
            add_diagnostic(draft, DIAGNOSTIC_WRITE_DESTINATION_OVERLAP, NO_INDEX, operation_index,
                           artifact::NO_NODE, "modifying operation destinations overlap");
        }
    }
}

static void validate_source(const Inputs &inputs, Draft &draft, State &state,
                            uint8_t operation_index, PlannedStep &step) {
    const recipe::Operation &operation = inputs.recipe_definition.operations[operation_index];
    const SourceBinding *binding = find_source_binding(inputs, operation_index);
    if (!binding || binding->artifact_node >= inputs.artifact_report.node_count ||
        binding->artifact_node >= artifact::MAX_NODES ||
        operation.source_artifact >= inputs.recipe_definition.artifact_requirement_count) {
        state.invalid = true;
        add_diagnostic(draft, DIAGNOSTIC_SOURCE_BINDING, NO_INDEX, operation_index,
                       artifact::NO_NODE, "modifying operation has no valid explicit source binding");
        return;
    }
    step.artifact_requirement = operation.source_artifact;
    step.source_node = binding->artifact_node;
    step.component_requirement = binding->component_requirement;
    const artifact::Node &node = inputs.artifact_report.nodes[binding->artifact_node];
    bool contained = false;
    if (binding->artifact_node == inputs.artifact_report.root) {
        contained = range_contains(0, node.size, operation.source_range.start, operation.source_range.length);
    } else if (node.package_contiguous) {
        contained = range_contains(node.package_offset, node.size,
                                   operation.source_range.start, operation.source_range.length);
    }
    if (!contained) {
        state.unsafe_memory = true;
        add_diagnostic(draft, DIAGNOSTIC_SOURCE_OUTSIDE_COMPONENT, binding->component_requirement,
                       operation_index, binding->artifact_node,
                       "operation source range is not contained in the explicitly bound physical artifact node");
    }
    if (binding->component_requirement != recipe::NO_INDEX) {
        if (binding->component_requirement >= recipe::MAX_COMPONENT_REQUIREMENTS ||
            binding->component_requirement >= inputs.recipe_definition.component_requirement_count ||
            !component_matches(inputs,
                               inputs.recipe_definition.component_requirements[binding->component_requirement],
                               binding->artifact_node)) {
            state.incompatible = true;
            add_diagnostic(draft, DIAGNOSTIC_SOURCE_BINDING, binding->component_requirement,
                           operation_index, binding->artifact_node,
                           "source node does not satisfy the selected component requirement");
        }
    }
    if (operation.source_range.length != operation.destination_range.length) {
        state.unsafe_memory = true;
        add_diagnostic(draft, DIAGNOSTIC_SOURCE_DESTINATION_LENGTH, NO_INDEX, operation_index,
                       binding->artifact_node, "operation source and destination lengths differ");
    }
}

static void validate_operations(const Inputs &inputs, Draft &draft, State &state) {
    if (inputs.source_binding_count > MAX_SOURCE_BINDINGS ||
        (inputs.source_binding_count != 0 && !inputs.source_bindings)) {
        state.invalid = true;
        add_diagnostic(draft, DIAGNOSTIC_SOURCE_BINDING, NO_INDEX, NO_INDEX, artifact::NO_NODE,
                       "source binding input exceeds capacity or is missing storage");
    }
    uint8_t count = inputs.recipe_definition.operation_count;
    if (count > MAX_PLAN_STEPS) count = MAX_PLAN_STEPS;
    for (uint8_t i = 0; i < count; i++) {
        const recipe::Operation &operation = inputs.recipe_definition.operations[i];
        PlannedStep &step = draft.steps[i];
        step.type = operation.type;
        step.sequence = operation.sequence;
        copy_text(step.id, sizeof(step.id), operation.id);
        step.source_range = operation.source_range;
        step.destination_range = operation.destination_range;
        step.target_step = operation.target_operation;
        step.verification = operation.verification;
        step.verification_required = operation.verification_required;
        step.backup_prerequisite = operation.type == recipe::OPERATION_DIRECT_WRITE ||
                                   operation.type == recipe::OPERATION_OTA_TRANSFER;
        step.recovery_prerequisite = step.backup_prerequisite;
        copy_text(step.requirement, sizeof(step.requirement), operation.requirement);

        if (operation.type == recipe::OPERATION_DIRECT_WRITE) {
            copy_text(step.backend_or_adapter, sizeof(step.backend_or_adapter), "direct-write");
            validate_source(inputs, draft, state, i, step);
            validate_memory_operation(inputs, draft, state, i);
            if (!capability_available(inputs.capabilities, CAPABILITY_DIRECT_WRITE, nullptr,
                                      recipe::VERIFY_UNKNOWN)) {
                state.missing_backend = true;
                add_diagnostic(draft, DIAGNOSTIC_BACKEND_MISSING, NO_INDEX, i, artifact::NO_NODE,
                               "verified direct-write backend capability is unavailable");
            }
        } else if (operation.type == recipe::OPERATION_OTA_TRANSFER) {
            copy_text(step.backend_or_adapter, sizeof(step.backend_or_adapter), operation.adapter_id);
            validate_source(inputs, draft, state, i, step);
            validate_memory_operation(inputs, draft, state, i);
            if (!capability_available(inputs.capabilities, CAPABILITY_OTA_TRANSFER,
                                      operation.adapter_id, recipe::VERIFY_UNKNOWN)) {
                state.missing_backend = true;
                add_diagnostic(draft, DIAGNOSTIC_BACKEND_MISSING, NO_INDEX, i, artifact::NO_NODE,
                               "required verified OTA adapter capability is unavailable");
            }
        } else if (operation.type == recipe::OPERATION_VERIFY) {
            copy_text(step.backend_or_adapter, sizeof(step.backend_or_adapter), "verification");
            if (!capability_available(inputs.capabilities, CAPABILITY_VERIFICATION, nullptr,
                                      operation.verification)) {
                state.missing_backend = true;
                add_diagnostic(draft, DIAGNOSTIC_BACKEND_MISSING, NO_INDEX, i, artifact::NO_NODE,
                               "required verified verification capability is unavailable");
            }
        } else if (operation.type == recipe::OPERATION_POST_INSTALL_REQUIREMENT) {
            copy_text(step.backend_or_adapter, sizeof(step.backend_or_adapter), operation.adapter_id);
            if (!capability_available(inputs.capabilities, CAPABILITY_POST_INSTALL,
                                      operation.adapter_id, recipe::VERIFY_UNKNOWN)) {
                state.missing_backend = true;
                add_diagnostic(draft, DIAGNOSTIC_BACKEND_MISSING, NO_INDEX, i, artifact::NO_NODE,
                               "required verified post-install adapter capability is unavailable");
            }
        } else {
            state.invalid = true;
            add_diagnostic(draft, DIAGNOSTIC_UNSUPPORTED_OPERATION, NO_INDEX, i, artifact::NO_NODE,
                           "operation type is unsupported by preflight");
        }
    }
    draft.step_count = count;
}

static void validate_backup_recovery(const Inputs &inputs, Draft &draft, State &state) {
    const BackupEvidence &backup = inputs.backup;
    bool backup_verified = backup.available && backup.versioned_manifest && backup.manifest_version != 0 &&
                           backup.integrity_verified && backup.same_device_verified &&
                           externally_verified(backup.externally_verified, backup.origin,
                                               backup.authority, backup.verification_reference) &&
                           content_identity_valid(backup.backup_content);
    if (!backup.available) {
        state.backup_required = true;
        add_diagnostic(draft, DIAGNOSTIC_BACKUP_MISSING, NO_INDEX, NO_INDEX, artifact::NO_NODE,
                       "versioned verified backup evidence is unavailable");
    } else if (!backup_verified) {
        state.backup_required = true;
        add_diagnostic(draft, DIAGNOSTIC_BACKUP_UNVERIFIED, NO_INDEX, NO_INDEX, artifact::NO_NODE,
                       "backup evidence lacks a verified manifest, integrity, same-device binding or authority");
    }
    if (backup.available && !same_text(backup.target_device_id, inputs.target.device_id)) {
        state.backup_required = true;
        add_diagnostic(draft, DIAGNOSTIC_BACKUP_DEVICE_MISMATCH, NO_INDEX, NO_INDEX, artifact::NO_NODE,
                       "backup evidence belongs to a different target device");
    }
    if (backup.origin == VERIFICATION_ORIGIN_TEST_ONLY) draft.test_only_evidence = true;

    const RecoveryEvidence &recovery = inputs.recovery;
    bool recovery_verified = recovery.available && recovery.compatibility_verified &&
                             recovery.method_available && recovery.restore_path_prevalidated &&
                             externally_verified(recovery.externally_verified, recovery.origin,
                                                 recovery.authority, recovery.verification_reference) &&
                             same_text(recovery.target_device_id, inputs.target.device_id) &&
                             same_text(recovery.recovery_profile,
                                       inputs.recipe_definition.recovery.recovery_profile);
    if (!recovery.available || !recovery.method_available) {
        state.recovery_required = true;
        add_diagnostic(draft, DIAGNOSTIC_RECOVERY_MISSING, NO_INDEX, NO_INDEX, artifact::NO_NODE,
                       "available recovery method evidence is required");
    } else if (!recovery_verified) {
        state.recovery_required = true;
        add_diagnostic(draft, DIAGNOSTIC_RECOVERY_UNVERIFIED, NO_INDEX, NO_INDEX, artifact::NO_NODE,
                       "recovery compatibility, same-device binding or prevalidated restore path is unverified");
    }
    if (recovery.origin == VERIFICATION_ORIGIN_TEST_ONLY) draft.test_only_evidence = true;
}

static Outcome outcome_for(const State &state) {
    if (state.invalid) return OUTCOME_BLOCKED_INVALID_INPUT;
    if (state.unbound) return OUTCOME_BLOCKED_UNBOUND_ARTIFACT;
    if (state.untrusted) return OUTCOME_BLOCKED_UNTRUSTED_RECIPE;
    if (state.incompatible) return OUTCOME_BLOCKED_INCOMPATIBLE_TARGET;
    if (state.unsafe_memory) return OUTCOME_BLOCKED_UNSAFE_MEMORY;
    if (state.missing_backend) return OUTCOME_BLOCKED_MISSING_BACKEND;
    if (state.backup_required) return OUTCOME_BLOCKED_BACKUP_REQUIRED;
    if (state.recovery_required) return OUTCOME_BLOCKED_RECOVERY_REQUIRED;
    return OUTCOME_READY_FOR_FUTURE_EXECUTOR;
}

}  // namespace

bool content_identity_valid(const ContentIdentity &identity) {
    if (identity.kind == CONTENT_ID_UNKNOWN || identity.kind > CONTENT_ID_EXTERNAL_OPAQUE_256) return false;
    if (identity.length != MAX_CONTENT_ID_BYTES) return false;
    uint8_t combined = 0;
    for (uint8_t i = 0; i < identity.length; i++) combined |= identity.bytes[i];
    return combined != 0;
}

bool content_identity_equal(const ContentIdentity &a, const ContentIdentity &b) {
    return content_identity_valid(a) && content_identity_valid(b) && a.kind == b.kind &&
           a.length == b.length && memcmp(a.bytes, b.bytes, a.length) == 0;
}

bool plan(const Inputs &inputs, Plan *out, char *err, size_t errlen) {
    if (!out) {
        if (err && errlen) snprintf(err, errlen, "No preflight plan destination");
        return false;
    }
    *out = Plan{};
    Draft draft;
    State state;
    copy_text(out->recipe_id_, sizeof(out->recipe_id_), inputs.recipe_definition.recipe_id);
    out->recipe_revision_ = inputs.recipe_definition.revision;
    copy_text(out->target_device_id_, sizeof(out->target_device_id_), inputs.target.device_id);

    if (!report_shape_valid(inputs.artifact_report)) {
        state.invalid = true;
        add_diagnostic(draft, DIAGNOSTIC_INVALID_ARTIFACT_REPORT, NO_INDEX, NO_INDEX,
                       artifact::NO_NODE, "artifact report shape is invalid or exceeds capacity");
    }
    uint16_t artifact_node_count = report_shape_valid(inputs.artifact_report)
                                       ? inputs.artifact_report.node_count : 0;
    if (!recognition_shape_valid(inputs.recognition_report, artifact_node_count)) {
        state.invalid = true;
        add_diagnostic(draft, DIAGNOSTIC_INVALID_RECOGNITION_REPORT, NO_INDEX, NO_INDEX,
                       artifact::NO_NODE, "recognition report shape is invalid or exceeds capacity");
    }
    validate_recipe(inputs, draft, state);
    validate_bindings(inputs, draft, state);
    if (report_shape_valid(inputs.artifact_report) &&
        recognition_shape_valid(inputs.recognition_report, inputs.artifact_report.node_count)) {
        validate_recognition(inputs, draft, state);
        validate_artifact_requirements(inputs, draft, state);
        validate_component_requirements(inputs, draft, state);
    }
    validate_target(inputs, draft, state);
    validate_operations(inputs, draft, state);
    validate_backup_recovery(inputs, draft, state);
    out->outcome_ = outcome_for(state);
    out->test_only_evidence_ = draft.test_only_evidence;
    out->recipe_content_ = draft.recipe_content;
    out->artifact_content_ = draft.artifact_content;
    out->diagnostic_count_ = draft.diagnostic_count;
    for (uint8_t i = 0; i < draft.diagnostic_count; i++) out->diagnostics_[i] = draft.diagnostics[i];
    if (out->outcome_ == OUTCOME_READY_FOR_FUTURE_EXECUTOR) {
        out->step_count_ = draft.step_count;
        for (uint8_t i = 0; i < draft.step_count; i++) out->steps_[i] = draft.steps[i];
    }
    if (err && errlen) err[0] = 0;
    return true;
}

const char *outcome_name(Outcome outcome) {
    switch (outcome) {
        case OUTCOME_READY_FOR_FUTURE_EXECUTOR: return "ready for future executor";
        case OUTCOME_BLOCKED_UNBOUND_ARTIFACT: return "blocked: unbound artifact";
        case OUTCOME_BLOCKED_UNTRUSTED_RECIPE: return "blocked: untrusted recipe";
        case OUTCOME_BLOCKED_INCOMPATIBLE_TARGET: return "blocked: incompatible target";
        case OUTCOME_BLOCKED_UNSAFE_MEMORY: return "blocked: unsafe memory";
        case OUTCOME_BLOCKED_MISSING_BACKEND: return "blocked: missing backend";
        case OUTCOME_BLOCKED_BACKUP_REQUIRED: return "blocked: backup required";
        case OUTCOME_BLOCKED_RECOVERY_REQUIRED: return "blocked: recovery required";
        default: return "blocked: invalid input";
    }
}

}  // namespace preflight