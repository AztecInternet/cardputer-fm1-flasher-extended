#pragma once

#include <stddef.h>
#include <stdint.h>

#include "fm1pkg_profile_registry.h"

namespace fm1pkg {
namespace portable {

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

enum ReportCode : uint8_t {
    REPORT_FWSC_INTEGRITY_VALID = 0,
    REPORT_EXACT_SOURCE_IDENTITY,
    REPORT_FWSC_IDENTITY_MATCH,
    REPORT_LOGICAL_LAYOUT_MATCH,
    REPORT_WOVEN_COUNT_MATCH,
    REPORT_COMPONENT_LAYOUT_CRC_MATCH,
    REPORT_EXACT_PROFILE_AVAILABLE,
    REPORT_ARCHITECTURE_LAYOUT_MATCH,
    REPORT_INSPECTION_ERROR,
    REPORT_SOURCE_NOT_EXACT,
    REPORT_PACKAGING_NOT_AUTHORISED,
    REPORT_IDENTITY_MISMATCH,
    REPORT_LOGICAL_SIZE_MISMATCH,
    REPORT_WOVEN_COUNT_MISMATCH,
    REPORT_COMPONENT_LAYOUT_MISMATCH,
    REPORT_ARCHITECTURE_DETAILS_DIFFER,
    REPORT_SHARED_ARCHITECTURE_NOT_AUTHORITY,
    REPORT_NO_SUPPORTED_FINGERPRINT,
    REPORT_AMBIGUOUS_STRUCTURAL_FAMILIES,
    REPORT_AMBIGUOUS_ARCHITECTURE_FAMILIES,
    REPORT_AMBIGUOUS_EXACT_PROFILES,
    REPORT_CAPACITY_EXCEEDED,
};

static constexpr size_t MAX_REPORT_EVIDENCE = 8;
static constexpr size_t MAX_REPORT_DISCREPANCIES = 8;
static constexpr size_t MAX_INSPECTION_ERROR = 160;

struct CodeList {
    ReportCode items[MAX_REPORT_EVIDENCE] = {};
    uint8_t count = 0;
    bool truncated = false;
};

struct RecognitionReport {
    RecognitionLevel level = RECOGNITION_UNKNOWN;
    InspectionStatus inspection = INSPECTION_UNSUPPORTED;
    Digest sha256;
    uint32_t source_size = 0;
    const Profile *selected_profile = nullptr;
    CodeList evidence;
    CodeList discrepancies;
    fw::PackageContents contents;
    fw::ParserIssue inspection_issue;
    char inspection_error[MAX_INSPECTION_ERROR] = {};
};

bool recognise_firmware(fw::Stream &source, RegistryView registry,
                        RecognitionReport *report, StreamWorkspace *workspace,
                        char *error, size_t error_length);
bool recognise_firmware(fw::Stream &source, RecognitionReport *report,
                        StreamWorkspace *workspace, char *error, size_t error_length);

bool source_identity_matches(const SourceProfile &profile, uint32_t size,
                             const Digest &digest);
bool structure_matches(const SourceProfile &profile, const fw::PackageContents &contents);
bool architecture_matches(const SourceProfile &profile, const fw::PackageContents &contents);
const char *report_code_text(ReportCode code);
const char *recognition_level_name(RecognitionLevel level);
const char *inspection_status_name(InspectionStatus status);

}  // namespace portable
}  // namespace fm1pkg