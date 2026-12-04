#include "fm1pkg_profile_recognition.h"

#include <stdio.h>
#include <string.h>

namespace fm1pkg {
namespace portable {
namespace {

void set_error(char *error, size_t error_length, const char *text) {
    if (error && error_length > 0) snprintf(error, error_length, "%s", text);
}

void add_code(CodeList *list, ReportCode code) {
    if (!list) return;
    if (list->count < MAX_REPORT_EVIDENCE) {
        list->items[list->count++] = code;
    } else {
        list->truncated = true;
    }
}

bool same_family(const Profile *left, const Profile &right) {
    return left && left->family_id && right.family_id &&
           strcmp(left->family_id, right.family_id) == 0;
}

bool same_text(const char *left, const char *right) {
    return left && right && strcmp(left, right) == 0;
}

bool components_match(const SourceProfile &profile, const fw::PackageContents &contents) {
    if (contents.component_count != profile.components.count) return false;
    for (size_t i = 0; i < profile.components.count; i++) {
        const ComponentExpectation &expected = profile.components[i];
        const fw::ComponentInfo &actual = contents.components[i];
        if (!expected.name || strcmp(actual.name, expected.name) != 0 ||
            actual.type != expected.type || actual.index != expected.index ||
            actual.logical_offset != expected.logical_offset || actual.size != expected.size ||
            !actual.crc_valid || actual.declared_crc != expected.expected_crc16 ||
            actual.calculated_crc != expected.expected_crc16) return false;
    }
    return true;
}

void add_structure_evidence(RecognitionReport *report) {
    add_code(&report->evidence, REPORT_FWSC_IDENTITY_MATCH);
    add_code(&report->evidence, REPORT_LOGICAL_LAYOUT_MATCH);
    add_code(&report->evidence, REPORT_WOVEN_COUNT_MATCH);
    add_code(&report->evidence, REPORT_COMPONENT_LAYOUT_CRC_MATCH);
}

}  // namespace

bool source_identity_matches(const SourceProfile &profile, uint32_t size,
                             const Digest &digest) {
    return size == profile.expected_size &&
           memcmp(digest.bytes, profile.expected_sha256.bytes, sizeof(digest.bytes)) == 0;
}

bool structure_matches(const SourceProfile &profile, const fw::PackageContents &contents) {
    if (!profile.expected_identity || strcmp(contents.identity, profile.expected_identity) != 0 ||
        contents.logical_size != profile.expected_logical_size ||
        contents.declared_size != profile.expected_logical_size ||
        contents.ufw_woven_blocks != profile.expected_woven_blocks ||
        !components_match(profile, contents)) return false;
    return true;
}

bool architecture_matches(const SourceProfile &profile, const fw::PackageContents &contents) {
    if (contents.ufw_woven_blocks != profile.expected_woven_blocks ||
        contents.component_count != profile.components.count) return false;
    for (size_t i = 0; i < profile.components.count; i++) {
        const ComponentExpectation &expected = profile.components[i];
        const fw::ComponentInfo &actual = contents.components[i];
        if (!expected.name || strcmp(actual.name, expected.name) != 0 ||
            actual.type != expected.type || actual.index != expected.index ||
            actual.logical_offset != expected.logical_offset || actual.size != expected.size ||
            !actual.crc_valid) return false;
    }
    return true;
}

bool recognise_firmware(fw::Stream &source, RegistryView registry,
                        RecognitionReport *report, StreamWorkspace *workspace,
                        char *error, size_t error_length) {
    if (!report || !workspace) {
        set_error(error, error_length, "no recognition report destination or workspace");
        return false;
    }
    *report = RecognitionReport{};
    report->source_size = source.size;
    if (registry.count > PROFILE_REGISTRY_CAPACITY || (registry.count != 0 && !registry.profiles)) {
        add_code(&report->discrepancies, REPORT_CAPACITY_EXCEEDED);
        set_error(error, error_length, "profile registry exceeds bounded capacity");
        return false;
    }
    if (!hash_stream(source, &report->sha256, workspace, error, error_length)) return false;

    if (!fw::inspect_components(source, &report->contents, report->inspection_error,
                                sizeof(report->inspection_error), &report->inspection_issue)) {
        report->inspection = fw::looks_like_fwsc(source)
                                 ? INSPECTION_CORRUPTED_OR_MALFORMED
                                 : INSPECTION_UNSUPPORTED;
        add_code(&report->discrepancies, REPORT_INSPECTION_ERROR);
        return true;
    }
    report->inspection = INSPECTION_VALID_FWSC;
    add_code(&report->evidence, REPORT_FWSC_INTEGRITY_VALID);

    const Profile *exact = nullptr;
    for (size_t i = 0; i < registry.count; i++) {
        const Profile &profile = registry.profiles[i];
        if (!source_identity_matches(profile.source, source.size, report->sha256)) continue;
        if (exact && (!same_text(exact->source.profile_id, profile.source.profile_id) ||
                      !same_family(exact, profile))) {
            add_code(&report->discrepancies, REPORT_AMBIGUOUS_EXACT_PROFILES);
            return true;
        }
        exact = &profile;
    }
    if (exact) {
        if (!exact->offline_packaging_available || !structure_matches(exact->source, report->contents)) {
            if (!same_text(report->contents.identity, exact->source.expected_identity))
                add_code(&report->discrepancies, REPORT_IDENTITY_MISMATCH);
            if (report->contents.logical_size != exact->source.expected_logical_size ||
                report->contents.declared_size != exact->source.expected_logical_size)
                add_code(&report->discrepancies, REPORT_LOGICAL_SIZE_MISMATCH);
            if (report->contents.ufw_woven_blocks != exact->source.expected_woven_blocks)
                add_code(&report->discrepancies, REPORT_WOVEN_COUNT_MISMATCH);
            if (!components_match(exact->source, report->contents))
                add_code(&report->discrepancies, REPORT_COMPONENT_LAYOUT_MISMATCH);
            set_error(error, error_length,
                      "registered exact hash failed its required structural profile");
            return false;
        }
        report->level = RECOGNITION_EXACT_MATCH;
        report->selected_profile = exact;
        add_code(&report->evidence, REPORT_EXACT_SOURCE_IDENTITY);
        add_structure_evidence(report);
        add_code(&report->evidence, REPORT_EXACT_PROFILE_AVAILABLE);
        return true;
    }

    const Profile *candidate = nullptr;
    for (size_t i = 0; i < registry.count; i++) {
        const Profile &profile = registry.profiles[i];
        if (!structure_matches(profile.source, report->contents)) continue;
        if (candidate && !same_family(candidate, profile)) {
            add_code(&report->discrepancies, REPORT_AMBIGUOUS_STRUCTURAL_FAMILIES);
            return true;
        }
        candidate = &profile;
    }
    if (candidate) {
        report->level = RECOGNITION_EXACT_LAYOUT_CANDIDATE;
        report->selected_profile = candidate;
        add_structure_evidence(report);
        add_code(&report->discrepancies, REPORT_SOURCE_NOT_EXACT);
        add_code(&report->discrepancies, REPORT_PACKAGING_NOT_AUTHORISED);
        return true;
    }

    const Profile *architecture = nullptr;
    for (size_t i = 0; i < registry.count; i++) {
        const Profile &profile = registry.profiles[i];
        if (!architecture_matches(profile.source, report->contents)) continue;
        if (architecture && !same_family(architecture, profile)) {
            add_code(&report->discrepancies, REPORT_AMBIGUOUS_ARCHITECTURE_FAMILIES);
            return true;
        }
        architecture = &profile;
    }
    if (architecture) {
        report->level = RECOGNITION_SHARED_ARCHITECTURE_EVIDENCE;
        add_code(&report->evidence, REPORT_ARCHITECTURE_LAYOUT_MATCH);
        add_code(&report->discrepancies, REPORT_ARCHITECTURE_DETAILS_DIFFER);
        add_code(&report->discrepancies, REPORT_SHARED_ARCHITECTURE_NOT_AUTHORITY);
    } else {
        add_code(&report->discrepancies, REPORT_NO_SUPPORTED_FINGERPRINT);
    }
    return true;
}

bool recognise_firmware(fw::Stream &source, RecognitionReport *report,
                        StreamWorkspace *workspace, char *error, size_t error_length) {
    return recognise_firmware(source, profile_registry(), report, workspace, error, error_length);
}

const char *report_code_text(ReportCode code) {
    switch (code) {
        case REPORT_FWSC_INTEGRITY_VALID: return "FWSC/UFW structure and every declared component CRC validate";
        case REPORT_EXACT_SOURCE_IDENTITY: return "complete SHA-256 and byte length match a registered release";
        case REPORT_FWSC_IDENTITY_MATCH: return "reviewed FWSC identity matches";
        case REPORT_LOGICAL_LAYOUT_MATCH: return "logical and declared UFW sizes match";
        case REPORT_WOVEN_COUNT_MATCH: return "woven identity-block count matches";
        case REPORT_COMPONENT_LAYOUT_CRC_MATCH: return "ordered CRC-valid component layout matches";
        case REPORT_EXACT_PROFILE_AVAILABLE: return "an exact reviewed offline packaging profile is available";
        case REPORT_ARCHITECTURE_LAYOUT_MATCH: return "component names, types, indexes, offsets and lengths match reviewed architecture evidence";
        case REPORT_INSPECTION_ERROR: return "firmware inspection failed";
        case REPORT_SOURCE_NOT_EXACT: return "complete SHA-256 and/or byte length is not a registered exact release";
        case REPORT_PACKAGING_NOT_AUTHORISED: return "no exact packaging profile is authorised for these bytes";
        case REPORT_IDENTITY_MISMATCH: return "FWSC identity differs from the registered family fingerprint";
        case REPORT_LOGICAL_SIZE_MISMATCH: return "logical or declared UFW size differs";
        case REPORT_WOVEN_COUNT_MISMATCH: return "woven identity-block count differs";
        case REPORT_COMPONENT_LAYOUT_MISMATCH: return "ordered component layout differs";
        case REPORT_ARCHITECTURE_DETAILS_DIFFER: return "identity, logical size and/or exact component CRC fingerprint differs";
        case REPORT_SHARED_ARCHITECTURE_NOT_AUTHORITY: return "shared architecture evidence does not identify a family or authorise packaging";
        case REPORT_NO_SUPPORTED_FINGERPRINT: return "no registered family fingerprint is sufficiently supported";
        case REPORT_AMBIGUOUS_STRUCTURAL_FAMILIES: return "multiple registered families share the observed structural fingerprint";
        case REPORT_AMBIGUOUS_ARCHITECTURE_FAMILIES: return "multiple registered families share the observed installation-architecture layout";
        case REPORT_AMBIGUOUS_EXACT_PROFILES: return "multiple conflicting profiles claim the exact source bytes";
        case REPORT_CAPACITY_EXCEEDED: return "bounded profile registry or report capacity exceeded";
        default: return "unknown recognition report code";
    }
}

const char *recognition_level_name(RecognitionLevel level) {
    switch (level) {
        case RECOGNITION_EXACT_MATCH: return "EXACT MATCH";
        case RECOGNITION_EXACT_LAYOUT_CANDIDATE: return "EXACT-LAYOUT CANDIDATE";
        case RECOGNITION_SHARED_ARCHITECTURE_EVIDENCE: return "SHARED ARCHITECTURE EVIDENCE";
        default: return "UNKNOWN";
    }
}

const char *inspection_status_name(InspectionStatus status) {
    switch (status) {
        case INSPECTION_VALID_FWSC: return "valid FWSC/UFW";
        case INSPECTION_CORRUPTED_OR_MALFORMED: return "corrupted or malformed FWSC";
        default: return "unsupported or unknown format";
    }
}

}  // namespace portable
}  // namespace fm1pkg