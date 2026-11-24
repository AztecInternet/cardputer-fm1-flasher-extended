#include "recognition.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

namespace recognition {
namespace {

static void set_text(char *dst, size_t dst_len, const char *src) {
    snprintf(dst, dst_len, "%s", src ? src : "");
}

static bool same_text(const char *a, const char *b) {
    return strcmp(a ? a : "", b ? b : "") == 0;
}

static int lower_char(char c) {
    return tolower((unsigned char)c);
}

static bool starts_with_ci(const char *text, const char *pattern) {
    if (!text || !pattern) return false;
    while (*pattern) {
        if (!*text || lower_char(*text) != lower_char(*pattern)) return false;
        text++;
        pattern++;
    }
    return true;
}

static bool contains_ci(const char *text, const char *pattern) {
    if (!text || !pattern || !*pattern) return false;
    for (; *text; text++) {
        if (starts_with_ci(text, pattern)) return true;
    }
    return false;
}

static bool text_matches(const char *actual, const char *expected, TextMatch match, bool case_insensitive) {
    if (match == MATCH_NONE) return true;
    if (!actual || !expected || !*expected) return false;
    if (case_insensitive) {
        if (match == MATCH_PREFIX) return starts_with_ci(actual, expected);
        if (match == MATCH_CONTAINS) return contains_ci(actual, expected);
        return strlen(actual) == strlen(expected) && starts_with_ci(actual, expected);
    }
    if (match == MATCH_EXACT) return strcmp(actual, expected) == 0;
    if (match == MATCH_PREFIX) return strncmp(actual, expected, strlen(expected)) == 0;
    return strstr(actual, expected) != nullptr;
}

static Confidence confidence_for(EvidenceLevel level) {
    switch (level) {
        case E0_WEAK_HINT: return CONFIDENCE_WEAK;
        case E1_STRUCTURAL: return CONFIDENCE_STRUCTURAL;
        case E2_FIRMWARE_MARKER: return CONFIDENCE_LIMITED;
        case E3_EXACT_HASH: return CONFIDENCE_STRONG;
        case E4_AUTHENTICATED_METADATA: return CONFIDENCE_AUTHENTICATED;
        default: return CONFIDENCE_NONE;
    }
}

static void add_warning(Report &report, WarningCode code, uint16_t node, const char *text) {
    for (uint8_t i = 0; i < report.warning_count; i++) {
        if (report.warnings[i].code == code && report.warnings[i].node == node) return;
    }
    if (report.warning_count >= MAX_WARNINGS) return;
    Warning &warning = report.warnings[report.warning_count++];
    warning.code = code;
    warning.node = node;
    set_text(warning.text, sizeof(warning.text), text);
}

static bool add_evidence(Report &report, EvidenceLevel level, EvidenceKind kind,
                         uint8_t candidate, uint16_t node, const char *text) {
    if (report.evidence_count >= MAX_EVIDENCE) {
        add_warning(report, WARNING_EVIDENCE_LIMIT, node,
                    "recognition evidence capacity reached; additional records were omitted");
        return false;
    }
    Evidence &evidence = report.evidence[report.evidence_count++];
    evidence.level = level;
    evidence.kind = kind;
    evidence.candidate = candidate;
    evidence.node = node;
    set_text(evidence.text, sizeof(evidence.text), text);
    if (candidate != NO_CANDIDATE && candidate < report.candidate_count) {
        report.candidates[candidate].evidence_count++;
    }
    return true;
}

static void add_role(Report &report, uint16_t node, ArtifactRole role,
                     EvidenceLevel evidence, bool ambiguous, const char *text) {
    if (report.role_count >= MAX_ROLE_CLAIMS) {
        add_warning(report, WARNING_ROLE_LIMIT, node,
                    "recognition role capacity reached; additional roles were omitted");
        return;
    }
    RoleClaim &claim = report.roles[report.role_count++];
    claim.node = node;
    claim.role = role;
    claim.evidence = evidence;
    claim.ambiguous = ambiguous;
    set_text(claim.text, sizeof(claim.text), text);
}

static void add_conflict(Report &report, ConflictKind kind, uint8_t first,
                         uint8_t second, const char *text) {
    if (report.conflict_count >= MAX_CONFLICTS) {
        add_warning(report, WARNING_CONFLICT_LIMIT, artifact::NO_NODE,
                    "recognition conflict capacity reached; additional conflicts were omitted");
        return;
    }
    Conflict &conflict = report.conflicts[report.conflict_count++];
    conflict.kind = kind;
    conflict.first_candidate = first;
    conflict.second_candidate = second;
    set_text(conflict.text, sizeof(conflict.text), text);
}

static bool component_matches(const artifact::Report &artifact_report, uint16_t parent,
                              const ComponentPredicate &predicate, uint16_t *node_out) {
    for (uint16_t i = 0; i < artifact_report.node_count; i++) {
        const artifact::Node &node = artifact_report.nodes[i];
        if (node.parent != parent) continue;
        if (predicate.require_type && node.component_type != predicate.type) continue;
        if (!text_matches(node.name, predicate.name, predicate.name_match, false)) continue;
        if (node_out) *node_out = i;
        return true;
    }
    return false;
}

static bool rule_matches(const artifact::Report &artifact_report, const artifact::Node &root,
                         const Rule &rule, const Hints &hints, uint16_t component_nodes[MAX_COMPONENT_PREDICATES]) {
    if (rule.level >= E2_FIRMWARE_MARKER &&
        (root.structure != artifact::STRUCTURE_VALID || root.integrity != artifact::INTEGRITY_VERIFIED)) return false;
    if (rule.required_format != artifact::FORMAT_UNKNOWN && root.format != rule.required_format) return false;
    if (!text_matches(root.identity, rule.identity, rule.identity_match, false)) return false;
    if (!text_matches(hints.filename, rule.filename, rule.filename_match, true)) return false;
    if (!text_matches(hints.catalog_label, rule.catalog_label, rule.catalog_label_match, true)) return false;
    if (!text_matches(hints.user_description, rule.user_description, rule.user_description_match, true)) return false;
    for (uint8_t i = 0; i < rule.component_count; i++) {
        component_nodes[i] = artifact::NO_NODE;
        if (!component_matches(artifact_report, artifact_report.root, rule.components[i], &component_nodes[i])) return false;
    }
    return true;
}

static int find_candidate(const Report &report, const Rule &rule) {
    for (uint8_t i = 0; i < report.candidate_count; i++) {
        const Candidate &candidate = report.candidates[i];
        if (candidate.family == rule.family && same_text(candidate.variant, rule.variant) &&
            same_text(candidate.version, rule.version) && same_text(candidate.hardware_target, rule.hardware_target) &&
            candidate.role == rule.role) {
            return i;
        }
    }
    return -1;
}

static uint8_t add_candidate(Report &report, const Rule &rule) {
    int existing = find_candidate(report, rule);
    if (existing >= 0) {
        Candidate &candidate = report.candidates[existing];
        if (rule.level > candidate.highest_evidence) candidate.highest_evidence = rule.level;
        return (uint8_t)existing;
    }
    if (report.candidate_count >= MAX_CANDIDATES) {
        add_warning(report, WARNING_CANDIDATE_LIMIT, artifact::NO_NODE,
                    "recognition candidate capacity reached; additional candidates were omitted");
        return NO_CANDIDATE;
    }
    uint8_t index = report.candidate_count++;
    Candidate &candidate = report.candidates[index];
    candidate.family = rule.family;
    set_text(candidate.variant, sizeof(candidate.variant), rule.variant);
    set_text(candidate.version, sizeof(candidate.version), rule.version);
    set_text(candidate.hardware_target, sizeof(candidate.hardware_target), rule.hardware_target);
    candidate.role = rule.role;
    candidate.highest_evidence = rule.level;
    return index;
}

static void add_rule_evidence(Report &report, const Rule &rule, uint8_t candidate,
                              const Hints &hints, const uint16_t component_nodes[MAX_COMPONENT_PREDICATES],
                              uint16_t root_node) {
    char text[96];
    if (rule.filename_match != MATCH_NONE) {
        snprintf(text, sizeof(text), "filename hint matched '%s'", rule.filename);
        add_evidence(report, E0_WEAK_HINT, EVIDENCE_FILENAME, candidate, root_node, text);
    }
    if (rule.catalog_label_match != MATCH_NONE) {
        snprintf(text, sizeof(text), "catalog label hint matched '%s'", rule.catalog_label);
        add_evidence(report, E0_WEAK_HINT, EVIDENCE_CATALOG_LABEL, candidate, root_node, text);
    }
    if (rule.user_description_match != MATCH_NONE) {
        snprintf(text, sizeof(text), "user description hint matched '%s'", rule.user_description);
        add_evidence(report, E0_WEAK_HINT, EVIDENCE_USER_DESCRIPTION, candidate, root_node, text);
    }
    if (rule.identity_match != MATCH_NONE) {
        snprintf(text, sizeof(text), "verified package identity marker matched '%s'", rule.identity);
        add_evidence(report, rule.level, EVIDENCE_PACKAGE_IDENTITY, candidate, root_node, text);
    }
    for (uint8_t i = 0; i < rule.component_count; i++) {
        const ComponentPredicate &component = rule.components[i];
        snprintf(text, sizeof(text), "verified component marker matched '%s'%s",
                 component.name[0] ? component.name : "<type-only>", component.require_type ? " and declared type" : "");
        add_evidence(report, rule.level, EVIDENCE_COMPONENT_MARKER, candidate, component_nodes[i], text);
    }
    (void)hints;
}

static void add_structural_claims(const artifact::Report &artifact_report, Report &report) {
    if (artifact_report.root == artifact::NO_NODE || artifact_report.root >= artifact_report.node_count) return;
    const artifact::Node &root = artifact_report.nodes[artifact_report.root];
    char text[96];
    snprintf(text, sizeof(text), "artifact format: %s", artifact::format_name(root.format));
    add_evidence(report, E1_STRUCTURAL, EVIDENCE_ARTIFACT_FORMAT, NO_CANDIDATE, artifact_report.root, text);

    if (root.format == artifact::FORMAT_FWSC) {
        add_role(report, artifact_report.root, ROLE_FIRMWARE_PACKAGE, E1_STRUCTURAL,
                 root.structure != artifact::STRUCTURE_VALID,
                 "FWSC container shape; family and installation semantics are separate");
        if (root.structure == artifact::STRUCTURE_VALID) {
            add_evidence(report, E1_STRUCTURAL, EVIDENCE_STRUCTURE_VALID, NO_CANDIDATE,
                         artifact_report.root, "FWSC structure is valid");
        }
        if (root.integrity == artifact::INTEGRITY_VERIFIED) {
            add_evidence(report, E1_STRUCTURAL, EVIDENCE_INTEGRITY_VERIFIED, NO_CANDIDATE,
                         artifact_report.root, "declared FWSC CRC checks passed");
        }
    } else if (root.format == artifact::FORMAT_RAW_FLASH_IMAGE) {
        add_role(report, artifact_report.root, ROLE_FULL_FLASH_IMAGE, E1_STRUCTURAL, true,
                 "1 MiB raw image shape; provenance and device-backup status are unknown");
        add_warning(report, WARNING_RAW_IMAGE_NOT_BACKUP, artifact_report.root,
                    "a raw 1 MiB image is not evidence of a verified device backup");
    }

    for (uint16_t i = 0; i < artifact_report.node_count; i++) {
        if (i == artifact_report.root) continue;
        const artifact::Node &node = artifact_report.nodes[i];
        if (node.parent == artifact::NO_NODE) continue;
        if (node.format == artifact::FORMAT_FWSC) {
            add_role(report, i, ROLE_FIRMWARE_PACKAGE, E1_STRUCTURAL,
                     node.structure != artifact::STRUCTURE_VALID,
                     "nested FWSC container; no destination or installation authority inferred");
        } else {
            add_role(report, i, ROLE_UNKNOWN_COMPONENT, E1_STRUCTURAL, true,
                     "package component role is not established by its table name or type");
        }
        if ((strcmp(node.name, "ota.bin") == 0 || node.component_type == 100)) {
            add_warning(report, WARNING_OTA_ROLE_UNVERIFIED, i,
                        "OTA-like component metadata does not establish OTA-loader or application-image role");
        }
    }
}

static bool top_candidates_conflict(const Candidate &a, const Candidate &b, ConflictKind *kind) {
    if (a.family != b.family) {
        *kind = CONFLICT_FAMILY;
        return true;
    }
    if (!same_text(a.variant, b.variant)) {
        *kind = CONFLICT_VARIANT;
        return true;
    }
    if (!same_text(a.version, b.version)) {
        *kind = CONFLICT_VERSION;
        return true;
    }
    if (!same_text(a.hardware_target, b.hardware_target)) {
        *kind = CONFLICT_HARDWARE_TARGET;
        return true;
    }
    return false;
}

static const char *conflict_text(ConflictKind kind) {
    switch (kind) {
        case CONFLICT_FAMILY: return "competing rules identify different firmware families";
        case CONFLICT_VARIANT: return "competing rules identify different firmware variants";
        case CONFLICT_VERSION: return "competing rules identify conflicting versions";
        case CONFLICT_HARDWARE_TARGET: return "competing rules identify conflicting hardware targets";
        default: return "competing recognition claims conflict";
    }
}

static void resolve(Report &report) {
    EvidenceLevel highest = E0_WEAK_HINT;
    bool have_candidate = false;
    for (uint8_t i = 0; i < report.candidate_count; i++) {
        if (!have_candidate || report.candidates[i].highest_evidence > highest) {
            highest = report.candidates[i].highest_evidence;
            have_candidate = true;
        }
    }
    if (!have_candidate) return;
    report.confidence = confidence_for(highest);
    if (highest < E2_FIRMWARE_MARKER) return;

    uint8_t first = NO_CANDIDATE;
    bool ambiguous = false;
    for (uint8_t i = 0; i < report.candidate_count; i++) {
        if (report.candidates[i].highest_evidence != highest) continue;
        if (first == NO_CANDIDATE) {
            first = i;
            continue;
        }
        ConflictKind kind;
        if (top_candidates_conflict(report.candidates[first], report.candidates[i], &kind)) {
            ambiguous = true;
            add_conflict(report, kind, first, i, conflict_text(kind));
        }
    }
    if (ambiguous || first == NO_CANDIDATE) {
        report.status = STATUS_AMBIGUOUS;
        return;
    }

    const Candidate &winner = report.candidates[first];
    report.identity.known = true;
    report.identity.family = winner.family;
    set_text(report.identity.variant, sizeof(report.identity.variant), winner.variant);
    set_text(report.identity.version, sizeof(report.identity.version), winner.version);
    set_text(report.identity.hardware_target, sizeof(report.identity.hardware_target), winner.hardware_target);
    report.status = highest >= E3_EXACT_HASH ? STATUS_RECOGNISED_STRONG : STATUS_RECOGNISED_LIMITED;
}

}  // namespace

void clear_registry(Registry *registry) {
    if (registry) *registry = Registry{};
}

bool add_rule(Registry *registry, const Rule &rule, char *err, size_t errlen) {
    if (!registry) {
        if (err && errlen) snprintf(err, errlen, "No recognition registry destination");
        return false;
    }
    if (registry->count >= MAX_REGISTRY_ENTRIES) {
        if (err && errlen) snprintf(err, errlen, "Recognition registry capacity reached");
        return false;
    }
    if (rule.family == FAMILY_UNKNOWN) {
        if (err && errlen) snprintf(err, errlen, "Recognition rule has no firmware family");
        return false;
    }
    if (rule.component_count > MAX_COMPONENT_PREDICATES) {
        if (err && errlen) snprintf(err, errlen, "Recognition rule has too many component predicates");
        return false;
    }
    if (rule.level >= E3_EXACT_HASH) {
        if (err && errlen) snprintf(err, errlen, "E3/E4 rules require an implemented hash or authentication verifier");
        return false;
    }
    bool has_weak_hint = rule.filename_match != MATCH_NONE || rule.catalog_label_match != MATCH_NONE ||
                         rule.user_description_match != MATCH_NONE;
    bool has_marker = rule.identity_match != MATCH_NONE || rule.component_count > 0;
    if ((rule.filename_match != MATCH_NONE && !rule.filename[0]) ||
        (rule.catalog_label_match != MATCH_NONE && !rule.catalog_label[0]) ||
        (rule.user_description_match != MATCH_NONE && !rule.user_description[0]) ||
        (rule.identity_match != MATCH_NONE && !rule.identity[0])) {
        if (err && errlen) snprintf(err, errlen, "Recognition rule has an empty text predicate");
        return false;
    }
    for (uint8_t i = 0; i < rule.component_count; i++) {
        const ComponentPredicate &component = rule.components[i];
        if (component.name_match == MATCH_NONE && !component.require_type) {
            if (err && errlen) snprintf(err, errlen, "Recognition component predicate has no marker");
            return false;
        }
        if (component.name_match != MATCH_NONE && !component.name[0]) {
            if (err && errlen) snprintf(err, errlen, "Recognition component predicate has an empty name");
            return false;
        }
    }
    if (rule.level == E0_WEAK_HINT && !has_weak_hint) {
        if (err && errlen) snprintf(err, errlen, "E0 rule has no weak hint predicate");
        return false;
    }
    if (rule.level == E1_STRUCTURAL && rule.required_format == artifact::FORMAT_UNKNOWN && !has_marker) {
        if (err && errlen) snprintf(err, errlen, "E1 rule has no structural predicate");
        return false;
    }
    if (rule.level == E2_FIRMWARE_MARKER && !has_marker) {
        if (err && errlen) snprintf(err, errlen, "E2 rule has no firmware-specific marker");
        return false;
    }
    registry->entries[registry->count++] = rule;
    if (err && errlen) err[0] = 0;
    return true;
}

const Registry &production_registry() {
    static const Registry registry = {};
    return registry;
}

bool recognise(const artifact::Report &artifact_report, const Registry &registry,
               const Hints &hints, Report *out, char *err, size_t errlen) {
    if (!out) {
        if (err && errlen) snprintf(err, errlen, "No recognition report destination");
        return false;
    }
    *out = Report{};
    if (artifact_report.root == artifact::NO_NODE || artifact_report.root >= artifact_report.node_count) {
        if (err && errlen) snprintf(err, errlen, "Artifact report has no valid root");
        return false;
    }
    const artifact::Node &root = artifact_report.nodes[artifact_report.root];
    add_structural_claims(artifact_report, *out);

    if (root.integrity == artifact::INTEGRITY_FAILED) {
        out->status = STATUS_CORRUPTED;
        out->confidence = CONFIDENCE_STRUCTURAL;
    } else if (root.structure == artifact::STRUCTURE_MALFORMED) {
        out->status = STATUS_MALFORMED;
        out->confidence = CONFIDENCE_STRUCTURAL;
    }

    uint8_t count = registry.count;
    if (count > MAX_REGISTRY_ENTRIES) {
        count = MAX_REGISTRY_ENTRIES;
        add_warning(*out, WARNING_REGISTRY_TRUNCATED, artifact_report.root,
                    "registry count exceeded its fixed capacity and was truncated");
    }
    for (uint8_t i = 0; i < count; i++) {
        const Rule &rule = registry.entries[i];
        uint16_t component_nodes[MAX_COMPONENT_PREDICATES] = {};
        if (!rule_matches(artifact_report, root, rule, hints, component_nodes)) continue;
        uint8_t candidate = add_candidate(*out, rule);
        if (candidate == NO_CANDIDATE) continue;
        add_rule_evidence(*out, rule, candidate, hints, component_nodes, artifact_report.root);
        if (rule.role != ROLE_UNKNOWN) {
            add_role(*out, artifact_report.root, rule.role, rule.level, rule.level < E2_FIRMWARE_MARKER,
                     "role supplied by a matching recognition registry rule");
        }
    }

    Status structural_status = out->status;
    resolve(*out);
    if (structural_status == STATUS_CORRUPTED || structural_status == STATUS_MALFORMED) {
        // Preserve damage as the primary outcome even if outer markers match.
        out->status = structural_status;
        out->identity = Identity{};
    }
    if (out->status == STATUS_UNKNOWN && root.format == artifact::FORMAT_FWSC &&
        root.structure == artifact::STRUCTURE_VALID) {
        add_warning(*out, WARNING_UNRECOGNISED_VALID_PACKAGE, artifact_report.root,
                    "valid FWSC package has no sufficiently strong firmware-family evidence");
        if (out->confidence < CONFIDENCE_STRUCTURAL) out->confidence = CONFIDENCE_STRUCTURAL;
    }
    if (err && errlen) err[0] = 0;
    return true;
}

bool recognise(const artifact::Report &artifact_report, const Hints &hints,
               Report *out, char *err, size_t errlen) {
    return recognise(artifact_report, production_registry(), hints, out, err, errlen);
}

const char *family_name(Family family) {
    switch (family) {
        case FAMILY_OFFICIAL_MVAVE: return "Official M-VAVE";
        case FAMILY_FELUCCA: return "Felucca";
        case FAMILY_JIANT: return "JIANT";
        case FAMILY_SKIFF: return "Skiff";
        case FAMILY_SLOOP: return "SLOOP";
        case FAMILY_BAUD_GIRL_FM1_VA: return "Baud Girl FM-1 + VA";
        case FAMILY_SMK37_SNOOP37: return "SMK-37 / Snoop37";
        case FAMILY_OTHER_DERIVATIVE: return "Other derivative";
        default: return "Unknown firmware";
    }
}

const char *role_name(ArtifactRole role) {
    switch (role) {
        case ROLE_FIRMWARE_PACKAGE: return "firmware package";
        case ROLE_APPLICATION_IMAGE: return "application image";
        case ROLE_OTA_LOADER: return "OTA loader";
        case ROLE_FULL_FLASH_IMAGE: return "full flash image";
        case ROLE_DEVICE_BACKUP: return "device backup";
        case ROLE_CONFIGURATION_DATA: return "configuration data";
        case ROLE_CALIBRATION_DATA: return "calibration data";
        case ROLE_UNKNOWN_COMPONENT: return "unknown component";
        default: return "unknown";
    }
}

const char *evidence_level_name(EvidenceLevel level) {
    switch (level) {
        case E0_WEAK_HINT: return "E0 weak hint";
        case E1_STRUCTURAL: return "E1 structural";
        case E2_FIRMWARE_MARKER: return "E2 firmware marker";
        case E3_EXACT_HASH: return "E3 exact known hash";
        case E4_AUTHENTICATED_METADATA: return "E4 authenticated metadata";
        default: return "unknown";
    }
}

const char *confidence_name(Confidence confidence) {
    switch (confidence) {
        case CONFIDENCE_WEAK: return "weak";
        case CONFIDENCE_STRUCTURAL: return "structural only";
        case CONFIDENCE_LIMITED: return "limited";
        case CONFIDENCE_STRONG: return "strong";
        case CONFIDENCE_AUTHENTICATED: return "authenticated";
        default: return "none";
    }
}

const char *status_name(Status status) {
    switch (status) {
        case STATUS_RECOGNISED_LIMITED: return "recognised with limited evidence";
        case STATUS_RECOGNISED_STRONG: return "recognised with strong evidence";
        case STATUS_AMBIGUOUS: return "ambiguous";
        case STATUS_CORRUPTED: return "corrupted";
        case STATUS_MALFORMED: return "malformed";
        case STATUS_UNSUPPORTED: return "unsupported";
        case STATUS_INCOMPATIBLE: return "incompatible";
        default: return "unknown";
    }
}

}  // namespace recognition