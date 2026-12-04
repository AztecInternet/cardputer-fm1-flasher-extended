#include "inspection_service.h"

#include <stdio.h>
#include <string.h>

#include "artifact.h"

namespace inspection {
namespace {

static constexpr uint8_t FM1PKG_MAGIC[8] = {'F', 'M', '1', 'P', 'K', 'G', '\r', '\n'};

void set_text(char *destination, size_t capacity, const char *text) {
    if (destination && capacity) snprintf(destination, capacity, "%s", text ? text : "");
}

void set_diagnostic(Result *result, DiagnosticCategory category, const char *detail = nullptr) {
    result->diagnostic = Diagnostic{};
    result->diagnostic.category = category;
    set_text(result->diagnostic.detail, sizeof(result->diagnostic.detail), detail);
}

void publish_stage(const Options &options, Stage stage) {
    if (options.stage) options.stage(options.stage_context, stage);
}

class MonitoredStream final : public fw::Stream {
public:
    MonitoredStream(fw::Stream &source, const Options &options)
        : source_(source), options_(options), expected_size_(source.size) {
        size = source.size;
    }

    bool read_at(uint32_t offset, uint8_t *buffer, size_t length) override {
        if (failure_ != ERROR_NONE) return false;
        if (poll_cancel()) return false;
        if (!probe_size()) return false;
        if (offset > size || length > static_cast<size_t>(size - offset)) {
            failure_ = ERROR_READ_FAILED;
            failure_offset_ = offset;
            return false;
        }
        if (!source_.read_at(offset, buffer, length)) {
            failure_offset_ = offset;
            if (!poll_cancel() && failure_ != ERROR_CANCELLED) {
                const ErrorCategory source_error = options_.error_probe
                                                       ? options_.error_probe(options_.error_probe_context)
                                                       : ERROR_READ_FAILED;
                const uint32_t before = observed_size_;
                if (!probe_size()) return false;
                if (observed_size_ != expected_size_ || before != observed_size_) {
                    failure_ = ERROR_FILE_SIZE_CHANGED;
                } else {
                    failure_ = source_error == ERROR_NONE ? ERROR_READ_FAILED : source_error;
                }
            }
            return false;
        }
        return probe_size();
    }

    bool checkpoint() {
        if (failure_ != ERROR_NONE) return false;
        if (poll_cancel()) return false;
        return probe_size();
    }

    ErrorCategory failure() const { return failure_; }
    uint32_t failure_offset() const { return failure_offset_; }
    uint32_t observed_size() const { return observed_size_; }

private:
    bool poll_cancel() {
        if (options_.cancel && options_.cancel(options_.cancel_context)) {
            failure_ = ERROR_CANCELLED;
            return true;
        }
        return false;
    }

    bool probe_size() {
        if (!options_.size_probe) {
            observed_size_ = expected_size_;
            return true;
        }
        uint32_t current = 0;
        if (!options_.size_probe(options_.size_probe_context, &current)) {
            failure_ = ERROR_READ_FAILED;
            return false;
        }
        observed_size_ = current;
        if (current != expected_size_) {
            failure_ = ERROR_FILE_SIZE_CHANGED;
            return false;
        }
        return true;
    }

    fw::Stream &source_;
    const Options &options_;
    uint32_t expected_size_ = 0;
    uint32_t observed_size_ = 0;
    ErrorCategory failure_ = ERROR_NONE;
    uint32_t failure_offset_ = NO_ERROR_OFFSET;
};

class CloseGuard {
public:
    explicit CloseGuard(const Options &options) : options_(options) {}
    ~CloseGuard() {
        if (options_.close) options_.close(options_.close_context);
    }

private:
    const Options &options_;
};

void apply_monitor_failure(const MonitoredStream &source, Result *result) {
    result->error = source.failure() == ERROR_NONE ? ERROR_READ_FAILED : source.failure();
    result->error_offset = source.failure_offset();
    if (result->error == ERROR_FILE_SIZE_CHANGED) result->file_size = source.observed_size();
    result->status = result->error == ERROR_CANCELLED ? STATUS_CANCELLED : STATUS_FAILED;
    result->outcome = result->error == ERROR_CANCELLED ? OUTCOME_CANCELLED : OUTCOME_UNKNOWN;
    result->cancelled = result->error == ERROR_CANCELLED;
    set_diagnostic(result,
                   result->error == ERROR_CANCELLED ? DIAGNOSTIC_CANCELLED_INSPECTION
                                                    : DIAGNOSTIC_IO_FAILURE,
                   error_name(result->error));
    result->family_id[0] = 0;
    result->profile_id[0] = 0;
    result->release_id[0] = 0;
    set_text(result->detail, sizeof(result->detail), error_name(result->error));
}

bool has_code(const fm1pkg::portable::CodeList &codes, fm1pkg::portable::ReportCode wanted) {
    for (uint8_t i = 0; i < codes.count; ++i) {
        if (codes.items[i] == wanted) return true;
    }
    return false;
}

bool find_unsupported_component_semantics(const fw::PackageContents &contents,
                                          uint16_t *first_ordinal, uint16_t *first_type,
                                          uint16_t *affected_count) {
    uint16_t count = 0;
    for (uint16_t i = 0; i < contents.component_count; ++i) {
        const uint16_t type = contents.components[i].type;
        if (type != 101 && type != 102) continue;
        if (count == 0) {
            if (first_ordinal) *first_ordinal = i;
            if (first_type) *first_type = type;
        }
        ++count;
    }
    if (affected_count) *affected_count = count;
    return count != 0;
}

void publish_component_records(const fw::PackageContents &contents, Result *result) {
    result->component_count = 0;
    result->component_records_valid = false;
    if (contents.component_count > fw::MAX_COMPONENTS) return;
    for (uint16_t i = 0; i < contents.component_count; ++i) {
        const fw::ComponentInfo &source = contents.components[i];
        ComponentRecord &record = result->components[i];
        record = ComponentRecord{};
        record.logical_offset = source.logical_offset;
        record.payload_length = source.size;
        record.declared_index = source.index;
        record.declared_type = source.type;
        record.declared_crc16 = source.declared_crc;
        record.calculated_crc16 = source.calculated_crc;
        set_text(record.name, sizeof(record.name), source.name);
        record.table_ordinal = static_cast<uint8_t>(i);
        record.crc_verified = source.crc_valid;
    }
    result->component_count = contents.component_count;
    result->component_records_valid = true;
}

void classify_fwsc_error(const fw::ParserIssue &issue, const char *text, Result *result) {
    result->structure = STRUCTURE_INVALID;
    result->confidence = CONFIDENCE_STRUCTURAL;
    if (issue.issue_class == fw::PARSER_ISSUE_INTEGRITY_FAILURE) {
        result->outcome = OUTCOME_CORRUPTED;
        result->integrity = INTEGRITY_FAILED;
        result->error = ERROR_INTEGRITY_FAILED;
        set_diagnostic(result, DIAGNOSTIC_INTEGRITY_FAILURE, text);
    } else {
        result->outcome = OUTCOME_MALFORMED;
        result->integrity = INTEGRITY_NOT_AVAILABLE;
        result->error = ERROR_MALFORMED_HEADER;
        set_diagnostic(result, DIAGNOSTIC_MALFORMED_STRUCTURE, text);
    }
    result->status = STATUS_FAILED;
    set_text(result->detail, sizeof(result->detail), text);
}

void publish_fwsc_recognition(const fm1pkg::portable::RecognitionReport &recognition,
                              Result *result) {
    publish_component_records(recognition.contents, result);
    set_text(result->format_identity, sizeof(result->format_identity), recognition.contents.identity);
    result->structure = STRUCTURE_VALID;
    result->integrity = INTEGRITY_VERIFIED;
    result->status = STATUS_COMPLETE;
    result->error = ERROR_NONE;

    uint16_t first_ordinal = 0;
    uint16_t first_type = 0;
    uint16_t affected_count = 0;
    if (find_unsupported_component_semantics(recognition.contents, &first_ordinal,
                                             &first_type, &affected_count)) {
        result->outcome = OUTCOME_UNSUPPORTED;
        result->status = STATUS_FAILED;
        result->confidence = CONFIDENCE_STRUCTURAL;
        result->error = ERROR_UNSUPPORTED_VARIANT;
        set_diagnostic(result, DIAGNOSTIC_UNSUPPORTED_COMPONENT_SEMANTICS);
        result->diagnostic.has_component_ordinal = true;
        result->diagnostic.component_ordinal = first_ordinal;
        result->diagnostic.has_declared_component_type = true;
        result->diagnostic.declared_component_type = first_type;
        result->diagnostic.affected_component_count = affected_count;
        snprintf(result->diagnostic.detail, sizeof(result->diagnostic.detail),
                 "Table ordinal %u, type %u: interpretation not implemented; %u affected component%s",
                 static_cast<unsigned>(first_ordinal), static_cast<unsigned>(first_type),
                 static_cast<unsigned>(affected_count), affected_count == 1 ? "" : "s");
        set_text(result->detail, sizeof(result->detail), result->diagnostic.detail);
        return;
    }

    switch (recognition.level) {
        case fm1pkg::portable::RECOGNITION_EXACT_MATCH:
            result->outcome = OUTCOME_EXACT_REGISTERED_RELEASE;
            result->confidence = CONFIDENCE_EXACT_HASH;
            if (recognition.selected_profile) {
                set_text(result->family_id, sizeof(result->family_id), recognition.selected_profile->family_id);
                set_text(result->profile_id, sizeof(result->profile_id),
                         recognition.selected_profile->source.profile_id);
                set_text(result->release_id, sizeof(result->release_id), recognition.selected_profile->release_id);
            }
            set_text(result->detail, sizeof(result->detail),
                     "Complete SHA-256, size and registered FWSC structure match");
            break;
        case fm1pkg::portable::RECOGNITION_EXACT_LAYOUT_CANDIDATE:
            result->outcome = OUTCOME_LAYOUT_CANDIDATE;
            result->confidence = CONFIDENCE_LAYOUT;
            if (recognition.selected_profile) {
                set_text(result->family_id, sizeof(result->family_id), recognition.selected_profile->family_id);
            }
            set_text(result->detail, sizeof(result->detail),
                     "Registered layout matches, but complete source identity is not exact");
            break;
        case fm1pkg::portable::RECOGNITION_SHARED_ARCHITECTURE_EVIDENCE:
            result->outcome = OUTCOME_SHARED_ARCHITECTURE;
            result->confidence = CONFIDENCE_STRUCTURAL;
            set_text(result->detail, sizeof(result->detail),
                     "Component architecture is shared; firmware identity is not established");
            break;
        default:
            result->outcome = OUTCOME_UNKNOWN;
            result->confidence = CONFIDENCE_STRUCTURAL;
            if (has_code(recognition.discrepancies,
                         fm1pkg::portable::REPORT_AMBIGUOUS_EXACT_PROFILES) ||
                has_code(recognition.discrepancies,
                         fm1pkg::portable::REPORT_AMBIGUOUS_STRUCTURAL_FAMILIES) ||
                has_code(recognition.discrepancies,
                         fm1pkg::portable::REPORT_AMBIGUOUS_ARCHITECTURE_FAMILIES)) {
                result->error = ERROR_CONFLICTING_EVIDENCE;
                set_text(result->detail, sizeof(result->detail),
                         "Conflicting registered evidence prevents identity selection");
            } else {
                set_diagnostic(result, DIAGNOSTIC_UNKNOWN_RELEASE,
                               "Structurally valid FWSC has no exact registered identity");
                set_text(result->detail, sizeof(result->detail),
                         "Structurally valid FWSC has no exact registered identity");
            }
            break;
    }
}

}  // namespace

bool inspect(fw::Stream &source, Result *result, Workspace *workspace,
             const Options &options) {
    return inspect(source, fm1pkg::portable::profile_registry(), result, workspace, options);
}

bool inspect(fw::Stream &source, fm1pkg::portable::RegistryView registry,
             Result *result, Workspace *workspace, const Options &options) {
    CloseGuard close_guard(options);
    publish_stage(options, STAGE_PREPARING);
    if (!result || !workspace || options.maximum_size > MAX_INPUT_SIZE) {
        if (result) {
            *result = Result{};
            result->error = ERROR_INVALID_ARGUMENT;
            set_text(result->detail, sizeof(result->detail), error_name(result->error));
        }
        return false;
    }
    *result = Result{};
    result->file_size = source.size;
    if (source.size == 0) {
        result->status = STATUS_FAILED;
        result->outcome = OUTCOME_UNKNOWN;
        result->structure = STRUCTURE_NOT_APPLICABLE;
        result->error = ERROR_EMPTY_FILE;
        set_text(result->detail, sizeof(result->detail), error_name(result->error));
        return true;
    }
    if (source.size > options.maximum_size) {
        result->status = STATUS_FAILED;
        result->outcome = OUTCOME_UNSUPPORTED;
        result->error = ERROR_FILE_TOO_LARGE;
        set_text(result->detail, sizeof(result->detail), error_name(result->error));
        return true;
    }

    MonitoredStream monitored(source, options);
    if (!monitored.checkpoint()) {
        apply_monitor_failure(monitored, result);
        return true;
    }

    publish_stage(options, STAGE_DETECTING_FORMAT);
    uint8_t signature[sizeof(FM1PKG_MAGIC)] = {};
    const size_t signature_length = source.size < sizeof(signature) ? source.size : sizeof(signature);
    if (!monitored.read_at(0, signature, signature_length)) {
        apply_monitor_failure(monitored, result);
        return true;
    }
    if (signature_length == sizeof(signature) &&
        memcmp(signature, FM1PKG_MAGIC, sizeof(signature)) == 0) {
        result->detection = DETECTION_FM1PKG;
        result->status = STATUS_CANDIDATE_ONLY;
        result->outcome = OUTCOME_UNSUPPORTED;
        result->structure = STRUCTURE_UNKNOWN;
        result->error = ERROR_UNSUPPORTED_VARIANT;
        set_diagnostic(result, DIAGNOSTIC_UNSUPPORTED_CONTAINER_HANDLING,
                       "FM1PKG candidate; full streaming package inspection is not implemented");
        set_text(result->detail, sizeof(result->detail),
                 "FM1PKG candidate; full streaming package inspection is not implemented");
        return true;
    }
    if (signature_length < sizeof(signature) &&
        memcmp(signature, FM1PKG_MAGIC, signature_length) == 0) {
        result->status = STATUS_COMPLETE;
        result->outcome = OUTCOME_UNKNOWN;
        result->structure = STRUCTURE_NOT_APPLICABLE;
        result->error = ERROR_TRUNCATED_SIGNATURE;
        set_text(result->detail, sizeof(result->detail),
                 "Truncated FM1PKG signature is insufficient for format detection");
        return true;
    }

    if (!monitored.checkpoint()) {
        apply_monitor_failure(monitored, result);
        return true;
    }
    if (fw::looks_like_fwsc(monitored)) {
        publish_stage(options, STAGE_INSPECTING_FWSC);
        result->detection = DETECTION_FWSC;
        uint32_t woven_blocks = 0;
        char identity_error[96] = {};
        if (!fw::read_fwsc_identity(monitored, result->format_identity,
                                    sizeof(result->format_identity), &woven_blocks,
                                    identity_error, sizeof(identity_error)) &&
            monitored.failure() != ERROR_NONE) {
            apply_monitor_failure(monitored, result);
            return true;
        }
        char error[fm1pkg::portable::MAX_INSPECTION_ERROR] = {};
        if (!fm1pkg::portable::recognise_firmware(monitored, registry,
                                                  &workspace->recognition,
                                                  &workspace->stream,
                                                  error, sizeof(error))) {
            if (monitored.failure() != ERROR_NONE) {
                apply_monitor_failure(monitored, result);
                return true;
            }
            result->status = STATUS_FAILED;
            result->outcome = OUTCOME_MALFORMED;
            result->structure = STRUCTURE_INVALID;
            result->error = ERROR_INTERNAL;
            set_diagnostic(result, DIAGNOSTIC_MALFORMED_STRUCTURE, error);
            set_text(result->detail, sizeof(result->detail), error);
            return false;
        }
        if (!monitored.checkpoint()) {
            apply_monitor_failure(monitored, result);
            return true;
        }
        const fm1pkg::portable::RecognitionReport &recognition = workspace->recognition;
        if (recognition.inspection == fm1pkg::portable::INSPECTION_CORRUPTED_OR_MALFORMED) {
            classify_fwsc_error(recognition.inspection_issue, recognition.inspection_error, result);
            return true;
        }
        if (recognition.inspection != fm1pkg::portable::INSPECTION_VALID_FWSC) {
            result->status = STATUS_FAILED;
            result->outcome = OUTCOME_UNSUPPORTED;
            result->structure = STRUCTURE_UNKNOWN;
            result->error = ERROR_UNSUPPORTED_VARIANT;
            set_diagnostic(result, DIAGNOSTIC_UNSUPPORTED_CONTAINER_HANDLING,
                           recognition.inspection_error);
            set_text(result->detail, sizeof(result->detail), recognition.inspection_error);
            return true;
        }
        publish_fwsc_recognition(recognition, result);
        publish_stage(options, STAGE_FINALISING);
        return true;
    }
    if (monitored.failure() != ERROR_NONE) {
        apply_monitor_failure(monitored, result);
        return true;
    }

    publish_stage(options, STAGE_CLASSIFYING_RAW);
    const artifact::Format raw = artifact::classify_unstructured_size(source.size);
    result->status = STATUS_COMPLETE;
    result->outcome = OUTCOME_UNKNOWN;
    result->structure = STRUCTURE_NOT_APPLICABLE;
    result->integrity = INTEGRITY_NOT_AVAILABLE;
    result->confidence = raw == artifact::FORMAT_UNKNOWN_BINARY ? CONFIDENCE_NONE : CONFIDENCE_STRUCTURAL;
    if (raw == artifact::FORMAT_RAW_FLASH_IMAGE) result->detection = DETECTION_RAW_FLASH_IMAGE;
    else if (raw == artifact::FORMAT_RAW_BINARY) result->detection = DETECTION_RAW_BINARY;
    set_text(result->detail, sizeof(result->detail),
             raw == artifact::FORMAT_RAW_FLASH_IMAGE
                 ? "Raw 1 MiB image shape; provenance and backup status are unverified"
                 : raw == artifact::FORMAT_RAW_BINARY
                       ? "Sector-aligned raw data; purpose and destination are unverified"
                       : "Content does not match a supported format");
    if (!monitored.checkpoint()) apply_monitor_failure(monitored, result);
    publish_stage(options, STAGE_FINALISING);
    return true;
}

const char *detection_name(DetectionCategory category) {
    switch (category) {
        case DETECTION_FWSC: return "FWSC";
        case DETECTION_RAW_FLASH_IMAGE: return "RAW 1 MiB";
        case DETECTION_RAW_BINARY: return "RAW ALIGNED";
        case DETECTION_FM1PKG: return "FM1PKG CANDIDATE";
        default: return "UNKNOWN";
    }
}

const char *outcome_name(Outcome outcome) {
    switch (outcome) {
        case OUTCOME_EXACT_REGISTERED_RELEASE: return "EXACT REGISTERED RELEASE";
        case OUTCOME_LAYOUT_CANDIDATE: return "LAYOUT CANDIDATE";
        case OUTCOME_SHARED_ARCHITECTURE: return "SHARED ARCHITECTURE";
        case OUTCOME_MALFORMED: return "MALFORMED";
        case OUTCOME_CORRUPTED: return "CORRUPTED";
        case OUTCOME_UNSUPPORTED: return "UNSUPPORTED";
        case OUTCOME_CANCELLED: return "CANCELLED";
        default: return "UNKNOWN";
    }
}

const char *error_name(ErrorCategory error) {
    switch (error) {
        case ERROR_INVALID_ARGUMENT: return "invalid inspection request";
        case ERROR_OPEN_FAILED: return "file open failed";
        case ERROR_EMPTY_FILE: return "empty file";
        case ERROR_FILE_TOO_LARGE: return "file exceeds 16 MiB inspection limit";
        case ERROR_READ_FAILED: return "input read failed";
        case ERROR_SEEK_FAILED: return "input seek failed";
        case ERROR_SHORT_READ: return "input short read";
        case ERROR_FILE_SIZE_CHANGED: return "file size changed during inspection";
        case ERROR_MALFORMED_HEADER: return "malformed container or header";
        case ERROR_INTEGRITY_FAILED: return "declared integrity check failed";
        case ERROR_UNSUPPORTED_VARIANT: return "recognised format is not fully supported";
        case ERROR_TRUNCATED_SIGNATURE: return "truncated format signature";
        case ERROR_CONFLICTING_EVIDENCE: return "conflicting recognition evidence";
        case ERROR_CANCELLED: return "inspection cancelled";
        case ERROR_INTERNAL: return "inspection engine failed closed";
        default: return "none";
    }
}

const char *stage_name(Stage stage) {
    switch (stage) {
        case STAGE_PREPARING: return "Preparing read-only inspection";
        case STAGE_DETECTING_FORMAT: return "Detecting content format";
        case STAGE_INSPECTING_FWSC: return "Validating FWSC and recognition";
        case STAGE_CLASSIFYING_RAW: return "Classifying unstructured content";
        case STAGE_FINALISING: return "Finalising inspection result";
        default: return "Inspecting file";
    }
}

}  // namespace inspection