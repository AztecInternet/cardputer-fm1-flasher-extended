// Bounded, content-first, read-only firmware inspection dispatch.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "fm1pkg_profile_recognition.h"

namespace inspection {

static constexpr uint32_t MAX_INPUT_SIZE = 16u * 1024u * 1024u;
static constexpr uint32_t NO_ERROR_OFFSET = UINT32_MAX;

using CancelCallback = bool (*)(void *context);
using SizeProbeCallback = bool (*)(void *context, uint32_t *size);
using CloseCallback = void (*)(void *context);

enum Stage : uint8_t {
    STAGE_PREPARING = 0,
    STAGE_DETECTING_FORMAT,
    STAGE_INSPECTING_FWSC,
    STAGE_CLASSIFYING_RAW,
    STAGE_FINALISING,
};

using StageCallback = void (*)(void *context, Stage stage);

enum DetectionCategory : uint8_t {
    DETECTION_UNKNOWN = 0,
    DETECTION_FWSC,
    DETECTION_RAW_FLASH_IMAGE,
    DETECTION_RAW_BINARY,
    DETECTION_FM1PKG,
};

enum InspectionStatus : uint8_t {
    STATUS_COMPLETE = 0,
    STATUS_CANDIDATE_ONLY,
    STATUS_FAILED,
    STATUS_CANCELLED,
};

enum Outcome : uint8_t {
    OUTCOME_EXACT_REGISTERED_RELEASE = 0,
    OUTCOME_LAYOUT_CANDIDATE,
    OUTCOME_SHARED_ARCHITECTURE,
    OUTCOME_UNKNOWN,
    OUTCOME_MALFORMED,
    OUTCOME_CORRUPTED,
    OUTCOME_UNSUPPORTED,
    OUTCOME_CANCELLED,
};

enum StructuralValidity : uint8_t {
    STRUCTURE_NOT_APPLICABLE = 0,
    STRUCTURE_VALID,
    STRUCTURE_INVALID,
    STRUCTURE_UNKNOWN,
};

enum IntegrityStatus : uint8_t {
    INTEGRITY_NOT_AVAILABLE = 0,
    INTEGRITY_VERIFIED,
    INTEGRITY_FAILED,
};

enum RecognitionConfidence : uint8_t {
    CONFIDENCE_NONE = 0,
    CONFIDENCE_STRUCTURAL,
    CONFIDENCE_LAYOUT,
    CONFIDENCE_EXACT_HASH,
};

enum ErrorCategory : uint8_t {
    ERROR_NONE = 0,
    ERROR_INVALID_ARGUMENT,
    ERROR_OPEN_FAILED,
    ERROR_EMPTY_FILE,
    ERROR_FILE_TOO_LARGE,
    ERROR_READ_FAILED,
    ERROR_SEEK_FAILED,
    ERROR_SHORT_READ,
    ERROR_FILE_SIZE_CHANGED,
    ERROR_MALFORMED_HEADER,
    ERROR_INTEGRITY_FAILED,
    ERROR_UNSUPPORTED_VARIANT,
    ERROR_TRUNCATED_SIGNATURE,
    ERROR_CONFLICTING_EVIDENCE,
    ERROR_CANCELLED,
    ERROR_INTERNAL,
};

using ErrorProbeCallback = ErrorCategory (*)(void *context);

enum InstallationAuthority : uint8_t {
    INSTALLATION_AUTHORITY_NONE = 0,
};

enum DiagnosticCategory : uint8_t {
    DIAGNOSTIC_NONE = 0,
    DIAGNOSTIC_OPAQUE_COMPONENTS,
    DIAGNOSTIC_UNKNOWN_RELEASE,
    DIAGNOSTIC_MALFORMED_STRUCTURE,
    DIAGNOSTIC_INTEGRITY_FAILURE,
    DIAGNOSTIC_UNSUPPORTED_CONTAINER_HANDLING,
    DIAGNOSTIC_CANCELLED_INSPECTION,
    DIAGNOSTIC_IO_FAILURE,
};

struct Diagnostic {
    DiagnosticCategory category = DIAGNOSTIC_NONE;
    bool has_component_ordinal = false;
    uint16_t component_ordinal = 0;
    bool has_declared_component_type = false;
    uint16_t declared_component_type = 0;
    uint16_t affected_component_count = 0;
    char detail[96] = {};
};

// Verified, parser-derived facts copied from one FWSC component-table entry.
// logical_offset is relative to the de-woven UFW container, not a flash
// destination. No field grants installation authority or assigns semantics.
struct ComponentRecord {
    uint32_t logical_offset = 0;
    uint32_t payload_length = 0;
    uint16_t declared_index = 0;
    uint16_t declared_type = 0;
    uint16_t declared_crc16 = 0;
    uint16_t calculated_crc16 = 0;
    char name[17] = {};
    uint8_t table_ordinal = 0;
    bool crc_verified = false;
    bool direct_flash_supported = false;
};

struct Options {
    uint32_t maximum_size = MAX_INPUT_SIZE;
    CancelCallback cancel = nullptr;
    void *cancel_context = nullptr;
    SizeProbeCallback size_probe = nullptr;
    void *size_probe_context = nullptr;
    ErrorProbeCallback error_probe = nullptr;
    void *error_probe_context = nullptr;
    CloseCallback close = nullptr;
    void *close_context = nullptr;
    StageCallback stage = nullptr;
    void *stage_context = nullptr;
};

struct Result {
    DetectionCategory detection = DETECTION_UNKNOWN;
    InspectionStatus status = STATUS_FAILED;
    Outcome outcome = OUTCOME_UNKNOWN;
    StructuralValidity structure = STRUCTURE_UNKNOWN;
    IntegrityStatus integrity = INTEGRITY_NOT_AVAILABLE;
    RecognitionConfidence confidence = CONFIDENCE_NONE;
    InstallationAuthority installation_authority = INSTALLATION_AUTHORITY_NONE;
    ErrorCategory error = ERROR_NONE;
    Diagnostic diagnostic;
    uint32_t error_offset = NO_ERROR_OFFSET;
    uint32_t file_size = 0;
    uint16_t component_count = 0;
    bool cancelled = false;
    bool component_records_valid = false;
    char family_id[32] = {};
    char profile_id[48] = {};
    char release_id[24] = {};
    char format_identity[64] = {};
    char detail[160] = {};
    ComponentRecord components[fw::MAX_COMPONENTS] = {};
};

// Caller-owned to keep the hash buffer and recognition report off shallow task
// stacks. No field grows with input size.
struct Workspace {
    fm1pkg::StreamWorkspace stream;
    fm1pkg::portable::RecognitionReport recognition;
};

bool inspect(fw::Stream &source, Result *result, Workspace *workspace,
             const Options &options = Options{});
bool inspect(fw::Stream &source, fm1pkg::portable::RegistryView registry,
             Result *result, Workspace *workspace,
             const Options &options = Options{});

const char *detection_name(DetectionCategory category);
const char *outcome_name(Outcome outcome);
const char *error_name(ErrorCategory error);
const char *stage_name(Stage stage);

}  // namespace inspection