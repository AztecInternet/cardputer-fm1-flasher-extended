#include "inspection_presenter.h"

#include <stdio.h>
#include <string.h>

namespace inspection_presenter {
namespace {

bool copy_text(char *output, size_t output_size, const char *input) {
    if (!output || output_size == 0) return false;
    output[0] = 0;
    if (!input) input = "";
    const size_t length = strlen(input);
    if (length < output_size) {
        memcpy(output, input, length + 1);
        return false;
    }
    if (output_size <= 4) {
        const size_t dots = output_size - 1;
        for (size_t i = 0; i < dots; ++i) output[i] = '.';
        output[dots] = 0;
        return true;
    }
    const size_t prefix = output_size - 4;
    memcpy(output, input, prefix);
    memcpy(output + prefix, "...", 4);
    return true;
}

void set_row(Row *row, const char *label, const char *value, Emphasis emphasis = EMPHASIS_NORMAL) {
    *row = Row{};
    row->truncated = copy_text(row->label, sizeof(row->label), label);
    row->truncated = copy_text(row->value, sizeof(row->value), value) || row->truncated;
    row->emphasis = emphasis;
}

const char *structure_name(inspection::StructuralValidity structure) {
    switch (structure) {
        case inspection::STRUCTURE_VALID: return "VALID CONTAINER STRUCTURE";
        case inspection::STRUCTURE_INVALID: return "INVALID CONTAINER STRUCTURE";
        case inspection::STRUCTURE_NOT_APPLICABLE: return "NOT APPLICABLE";
        default: return "NOT ESTABLISHED";
    }
}

const char *integrity_name(inspection::IntegrityStatus integrity) {
    switch (integrity) {
        case inspection::INTEGRITY_VERIFIED: return "VERIFIED DECLARED CHECKS";
        case inspection::INTEGRITY_FAILED: return "DECLARED CHECK FAILED";
        default: return "NOT VERIFIED";
    }
}

const char *status_name(inspection::InspectionStatus status) {
    switch (status) {
        case inspection::STATUS_COMPLETE: return "COMPLETE";
        case inspection::STATUS_CANDIDATE_ONLY: return "CANDIDATE ONLY";
        case inspection::STATUS_CANCELLED: return "CANCELLED";
        default: return "FAILED";
    }
}

const char *confidence_name(inspection::RecognitionConfidence confidence) {
    switch (confidence) {
        case inspection::CONFIDENCE_EXACT_HASH: return "COMPLETE REGISTERED SOURCE MATCH";
        case inspection::CONFIDENCE_LAYOUT: return "REGISTERED LAYOUT EVIDENCE";
        case inspection::CONFIDENCE_STRUCTURAL: return "STRUCTURAL EVIDENCE ONLY";
        default: return "NO IDENTITY EVIDENCE";
    }
}

const char *recognition_name(inspection::Outcome outcome) {
    return outcome == inspection::OUTCOME_UNKNOWN ? "UNKNOWN IDENTITY" : inspection::outcome_name(outcome);
}

Emphasis outcome_emphasis(inspection::Outcome outcome) {
    switch (outcome) {
        case inspection::OUTCOME_EXACT_REGISTERED_RELEASE: return EMPHASIS_VERIFIED;
        case inspection::OUTCOME_MALFORMED:
        case inspection::OUTCOME_CORRUPTED: return EMPHASIS_ERROR;
        case inspection::OUTCOME_LAYOUT_CANDIDATE:
        case inspection::OUTCOME_SHARED_ARCHITECTURE:
        case inspection::OUTCOME_UNKNOWN:
        case inspection::OUTCOME_UNSUPPORTED:
        case inspection::OUTCOME_CANCELLED: return EMPHASIS_WARNING;
        default: return EMPHASIS_NORMAL;
    }
}

Emphasis error_emphasis(inspection::ErrorCategory error) {
    if (error == inspection::ERROR_NONE) return EMPHASIS_MUTED;
    if (error == inspection::ERROR_CANCELLED) return EMPHASIS_WARNING;
    return EMPHASIS_ERROR;
}

bool unsupported_component_summary(const inspection::Diagnostic &diagnostic,
                                   char *output, size_t output_size) {
    if (diagnostic.category != inspection::DIAGNOSTIC_UNSUPPORTED_COMPONENT_SEMANTICS ||
        !diagnostic.has_declared_component_type) {
        return false;
    }
    snprintf(output, output_size, "Component type %u: interpretation not implemented",
             static_cast<unsigned>(diagnostic.declared_component_type));
    return true;
}

bool unsupported_component_detail(const inspection::Diagnostic &diagnostic,
                                  char *output, size_t output_size) {
    if (!unsupported_component_summary(diagnostic, output, output_size)) return false;
    if (diagnostic.has_component_ordinal) {
        snprintf(output, output_size,
                 "Table ordinal %u declares component type %u. Interpretation is not implemented.%s",
                 static_cast<unsigned>(diagnostic.component_ordinal),
                 static_cast<unsigned>(diagnostic.declared_component_type),
                 diagnostic.affected_component_count > 1
                     ? " Additional components also require unsupported semantic interpretation."
                     : "");
    }
    return true;
}

const char *error_explanation(inspection::ErrorCategory error) {
    switch (error) {
        case inspection::ERROR_NONE: return "No inspection error reported.";
        case inspection::ERROR_INVALID_ARGUMENT: return "The inspection request was invalid; no identity claim is available.";
        case inspection::ERROR_OPEN_FAILED: return "The selected file could not be opened. It may be missing or unavailable.";
        case inspection::ERROR_EMPTY_FILE: return "The selected file is empty and contains no inspectable content.";
        case inspection::ERROR_FILE_TOO_LARGE: return "The file exceeds the 16 MiB read-only inspection limit.";
        case inspection::ERROR_READ_FAILED: return "A generic input read failed. This is an I/O failure, not proof of corruption.";
        case inspection::ERROR_SEEK_FAILED: return "The input could not seek to a required offset. Firmware integrity was not established.";
        case inspection::ERROR_SHORT_READ: return "The input returned fewer bytes than requested. Firmware corruption was not established.";
        case inspection::ERROR_FILE_SIZE_CHANGED: return "The file size changed after catalog selection. Rescan before inspecting it again.";
        case inspection::ERROR_MALFORMED_HEADER: return "The supported-looking container failed header, table or bounds validation.";
        case inspection::ERROR_INTEGRITY_FAILED: return "A declared CRC or other supported integrity check failed.";
        case inspection::ERROR_UNSUPPORTED_VARIANT: return "The format or component variant is recognised but not fully supported.";
        case inspection::ERROR_TRUNCATED_SIGNATURE: return "Only a truncated format signature was present; format identity is not established.";
        case inspection::ERROR_CONFLICTING_EVIDENCE: return "Conflicting registered evidence prevents identity selection.";
        case inspection::ERROR_CANCELLED: return "Inspection was cancelled. No corruption or malformed-content claim is implied.";
        case inspection::ERROR_INTERNAL: return "The inspection engine failed closed; no identity claim is available.";
        default: return "An unspecified inspection error occurred.";
    }
}

const char *identity_explanation(const inspection::Result &result) {
    switch (result.outcome) {
        case inspection::OUTCOME_EXACT_REGISTERED_RELEASE:
            return "Complete SHA-256, size and required FWSC structure match one registered release. Compatibility is not evaluated.";
        case inspection::OUTCOME_LAYOUT_CANDIDATE:
            return "Registered layout evidence matches, but the complete source identity is not exact. This is not the registered release.";
        case inspection::OUTCOME_SHARED_ARCHITECTURE:
            return "Component architecture is shared. Firmware family and release are not established.";
        case inspection::OUTCOME_MALFORMED:
            return "Container structure is malformed. Embedded strings cannot establish firmware identity.";
        case inspection::OUTCOME_CORRUPTED:
            return "A declared integrity check failed. No firmware identity is published.";
        case inspection::OUTCOME_UNSUPPORTED:
            return result.diagnostic.category == inspection::DIAGNOSTIC_UNSUPPORTED_COMPONENT_SEMANTICS
                       ? "FWSC structure and declared CRCs were verified under implemented rules. Component semantics are not interpreted, release identity is not established, and compatibility is not evaluated."
                   : result.detection == inspection::DETECTION_FM1PKG
                       ? "FM1PKG container signature recognised; full package inspection is not supported yet."
                       : "Recognised content requires unsupported parser handling; no release identity is published.";
        case inspection::OUTCOME_CANCELLED:
            return "Inspection was cancelled. Identity, integrity and compatibility remain unevaluated.";
        default:
            return "Available evidence does not establish a registered firmware identity.";
    }
}

uint8_t file_rows(const Model &model) {
    uint8_t count = 7;
    if (model.source.filename && model.source.filename[0]) ++count;
    if (model.source.path && model.source.path[0]) ++count;
    if (model.result && model.result->detection == inspection::DETECTION_FM1PKG) ++count;
    if (model.result && model.result->error_offset != inspection::NO_ERROR_OFFSET) ++count;
    if (model.result && model.result->detail[0]) ++count;
    return count;
}

bool file_row(const Model &model, uint8_t index, Row *out) {
    const inspection::Result &result = *model.result;
    uint8_t current = 0;
    if (model.source.filename && model.source.filename[0]) {
        if (index == current) {
            set_row(out, "File", model.source.filename);
            return true;
        }
        ++current;
    }
    if (model.source.path && model.source.path[0]) {
        if (index == current) {
            set_row(out, "Path", model.source.path, EMPHASIS_MUTED);
            return true;
        }
        ++current;
    }
    char formatted[48];
    if (index == current++) {
        format_size(result.file_size, formatted, sizeof(formatted));
        set_row(out, "Size", formatted);
        return true;
    }
    if (index == current++) {
        set_row(out, "Format", inspection::detection_name(result.detection));
        return true;
    }
    if (index == current++) {
        set_row(out, "Structure", structure_name(result.structure),
                result.structure == inspection::STRUCTURE_INVALID ? EMPHASIS_ERROR : EMPHASIS_NORMAL);
        return true;
    }
    if (index == current++) {
        const Emphasis emphasis = result.integrity == inspection::INTEGRITY_FAILED
                                      ? EMPHASIS_ERROR
                                      : result.integrity == inspection::INTEGRITY_VERIFIED
                                            ? EMPHASIS_VERIFIED : EMPHASIS_WARNING;
        set_row(out, "Integrity", integrity_name(result.integrity), emphasis);
        return true;
    }
    if (index == current++) {
        set_row(out, "Inspection", status_name(result.status),
                result.status == inspection::STATUS_COMPLETE ? EMPHASIS_NORMAL : outcome_emphasis(result.outcome));
        return true;
    }
    if (result.detection == inspection::DETECTION_FM1PKG && index == current++) {
        set_row(out, "Package inspection", "NOT SUPPORTED YET", EMPHASIS_WARNING);
        return true;
    }
    if (index == current++) {
        char diagnostic[MAX_VALUE_LENGTH];
        const char *value = unsupported_component_summary(result.diagnostic, diagnostic, sizeof(diagnostic))
                                ? diagnostic : inspection::error_name(result.error);
        set_row(out, "Error", value, error_emphasis(result.error));
        return true;
    }
    if (result.error_offset != inspection::NO_ERROR_OFFSET && index == current++) {
        snprintf(formatted, sizeof(formatted), "0x%08lX (%lu)",
                 static_cast<unsigned long>(result.error_offset), static_cast<unsigned long>(result.error_offset));
        set_row(out, "Error offset", formatted, error_emphasis(result.error));
        return true;
    }
    if (result.detail[0] && index == current++) {
        set_row(out, "Service detail", result.detail,
                result.error == inspection::ERROR_NONE ? EMPHASIS_MUTED : error_emphasis(result.error));
        return true;
    }
    if (index == current) {
        set_row(out, "Explanation", error_explanation(result.error), error_emphasis(result.error));
        return true;
    }
    return false;
}

uint8_t identity_rows(const inspection::Result &result) {
    uint8_t count = 3;  // recognition, evidence, explanation
    if (result.outcome == inspection::OUTCOME_EXACT_REGISTERED_RELEASE && result.family_id[0]) ++count;
    if (result.outcome == inspection::OUTCOME_LAYOUT_CANDIDATE && result.family_id[0]) ++count;
    if (result.outcome == inspection::OUTCOME_EXACT_REGISTERED_RELEASE && result.release_id[0]) ++count;
    if (result.outcome == inspection::OUTCOME_EXACT_REGISTERED_RELEASE && result.profile_id[0]) ++count;
    if (result.format_identity[0]) ++count;
    if (result.diagnostic.category == inspection::DIAGNOSTIC_UNSUPPORTED_COMPONENT_SEMANTICS) ++count;
    return count;
}

bool identity_row(const inspection::Result &result, uint8_t index, Row *out) {
    uint8_t current = 0;
    if (index == current++) {
        set_row(out, "Recognition", recognition_name(result.outcome), outcome_emphasis(result.outcome));
        return true;
    }
    if (index == current++) {
        set_row(out, "Evidence", confidence_name(result.confidence), outcome_emphasis(result.outcome));
        return true;
    }
    if (result.outcome == inspection::OUTCOME_EXACT_REGISTERED_RELEASE && result.family_id[0]) {
        if (index == current++) {
            set_row(out, "Verified family", result.family_id, EMPHASIS_VERIFIED);
            return true;
        }
    } else if (result.outcome == inspection::OUTCOME_LAYOUT_CANDIDATE && result.family_id[0]) {
        if (index == current++) {
            set_row(out, "Candidate family", result.family_id, EMPHASIS_WARNING);
            return true;
        }
    }
    if (result.outcome == inspection::OUTCOME_EXACT_REGISTERED_RELEASE && result.release_id[0] && index == current++) {
        set_row(out, "Verified release", result.release_id, EMPHASIS_VERIFIED);
        return true;
    }
    if (result.outcome == inspection::OUTCOME_EXACT_REGISTERED_RELEASE && result.profile_id[0] && index == current++) {
        set_row(out, "Profile", result.profile_id, EMPHASIS_VERIFIED);
        return true;
    }
    if (result.format_identity[0] && index == current++) {
        set_row(out, "Container identity", result.format_identity, EMPHASIS_MUTED);
        return true;
    }
    if (result.diagnostic.category == inspection::DIAGNOSTIC_UNSUPPORTED_COMPONENT_SEMANTICS &&
        index == current++) {
        char detail[MAX_VALUE_LENGTH];
        if (!unsupported_component_detail(result.diagnostic, detail, sizeof(detail))) return false;
        set_row(out, "Limitation", detail, EMPHASIS_WARNING);
        return true;
    }
    if (index == current) {
        set_row(out, "Meaning", identity_explanation(result), outcome_emphasis(result.outcome));
        return true;
    }
    return false;
}

bool component_records_available(const Model &model) {
    return model.result && model.result->component_records_valid &&
           model.result->component_count <= fw::MAX_COMPONENTS;
}

bool parts_row(const Model &model, uint8_t index, Row *out) {
    const inspection::Result &result = *model.result;
    const uint16_t verified_count = component_records_available(model) ? result.component_count : 0;
    if (index == 0) {
        char count[32];
        snprintf(count, sizeof(count), "%u verified component%s",
                 static_cast<unsigned>(verified_count), verified_count == 1 ? "" : "s");
        set_row(out, "Count", count, verified_count ? EMPHASIS_VERIFIED : EMPHASIS_MUTED);
        return true;
    }
    if (index == 1) {
        set_row(out, "Details",
                verified_count
                    ? "Component details not available in the inspection result. No component list is inferred."
                    : "No verified component details are available.",
                EMPHASIS_MUTED);
        return true;
    }
    return false;
}

bool safety_row(uint8_t index, Row *out) {
    static const char *const LABELS[] = {
        "Install authority", "Compatibility", "Connected device", "Backup", "Preflight", "Writes",
    };
    static const char *const VALUES[] = {
        "NONE", "NOT EVALUATED", "NOT CHECKED", "NOT PERFORMED", "NOT PERFORMED", "NO FIRMWARE WRITES PERFORMED",
    };
    if (index >= sizeof(LABELS) / sizeof(LABELS[0])) return false;
    set_row(out, LABELS[index], VALUES[index], index == 0 ? EMPHASIS_ERROR : EMPHASIS_WARNING);
    return true;
}

ComponentAccessStatus component_at(const Model &model, uint8_t component_index,
                                   const inspection::ComponentRecord **component) {
    if (!component) return COMPONENT_ACCESS_INVALID_ARGUMENT;
    *component = nullptr;
    if (!component_records_available(model)) return COMPONENT_ACCESS_RECORDS_UNAVAILABLE;
    if (component_index >= model.result->component_count) return COMPONENT_ACCESS_OUT_OF_RANGE;
    *component = &model.result->components[component_index];
    return COMPONENT_ACCESS_OK;
}

void copy_component_name(const inspection::ComponentRecord &component, char *output, size_t output_size) {
    if (!output || output_size == 0) return;
    output[0] = 0;
    if (!component.name[0]) {
        copy_text(output, output_size, "(unnamed)");
        return;
    }
    size_t length = 0;
    while (length < sizeof(component.name) && component.name[length]) ++length;
    if (length >= output_size) length = output_size - 1;
    memcpy(output, component.name, length);
    output[length] = 0;
}

const char *installation_meaning(const inspection::ComponentRecord &component) {
    return component.declared_type == 101 || component.declared_type == 102
               ? "NOT IMPLEMENTED OR ESTABLISHED"
               : "NOT ESTABLISHED";
}

}  // namespace

bool make_model(const inspection::Result &result, const SourceInfo &source, Model *out) {
    if (!out) return false;
    out->result = &result;
    out->source = source;
    return true;
}

bool make_model(const inspection::Result &result, Model *out) {
    return make_model(result, SourceInfo{}, out);
}

const char *section_name(Section section) {
    static const char *const NAMES[SECTION_COUNT] = {"FILE", "IDENTITY", "PARTS", "SAFETY"};
    return static_cast<uint8_t>(section) < SECTION_COUNT ? NAMES[static_cast<uint8_t>(section)] : "";
}

uint8_t row_count(const Model &model, Section section) {
    if (!model.result) return 0;
    switch (section) {
        case SECTION_FILE: return file_rows(model);
        case SECTION_IDENTITY: return identity_rows(*model.result);
        case SECTION_PARTS: return 2;
        case SECTION_SAFETY: return 6;
        default: return 0;
    }
}

bool row_at(const Model &model, Section section, uint8_t index, Row *out) {
    if (!out) return false;
    *out = Row{};
    if (!model.result || index >= row_count(model, section)) return false;
    switch (section) {
        case SECTION_FILE: return file_row(model, index, out);
        case SECTION_IDENTITY: return identity_row(*model.result, index, out);
        case SECTION_PARTS: return parts_row(model, index, out);
        case SECTION_SAFETY: return safety_row(index, out);
        default: return false;
    }
}

uint8_t component_list_count(const Model &model) {
    return component_records_available(model) ? static_cast<uint8_t>(model.result->component_count) : 0;
}

ComponentAccessStatus component_list_row_at(const Model &model, uint8_t component_index, Row *out) {
    if (!out) return COMPONENT_ACCESS_INVALID_ARGUMENT;
    *out = Row{};
    const inspection::ComponentRecord *component = nullptr;
    const ComponentAccessStatus status = component_at(model, component_index, &component);
    if (status != COMPONENT_ACCESS_OK) return status;

    char label[MAX_LABEL_LENGTH];
    char value[64];
    char name[sizeof(component->name) + 1];
    copy_component_name(*component, name, sizeof(name));
    snprintf(label, sizeof(label), "Component %u", static_cast<unsigned>(component_index) + 1u);
    snprintf(value, sizeof(value), "%s | type %u | table %u",
             name, static_cast<unsigned>(component->declared_type),
             static_cast<unsigned>(component->table_ordinal));
    set_row(out, label, value, component->crc_verified ? EMPHASIS_VERIFIED : EMPHASIS_WARNING);
    return COMPONENT_ACCESS_OK;
}

uint8_t component_detail_row_count(const Model &model, uint8_t component_index) {
    const inspection::ComponentRecord *component = nullptr;
    return component_at(model, component_index, &component) == COMPONENT_ACCESS_OK
               ? COMPONENT_DETAIL_ROWS : 0;
}

ComponentAccessStatus component_detail_row_at(const Model &model, uint8_t component_index,
                                              uint8_t row_index, Row *out) {
    if (!out) return COMPONENT_ACCESS_INVALID_ARGUMENT;
    *out = Row{};
    const inspection::ComponentRecord *component = nullptr;
    const ComponentAccessStatus status = component_at(model, component_index, &component);
    if (status != COMPONENT_ACCESS_OK) return status;
    if (row_index >= COMPONENT_DETAIL_ROWS) return COMPONENT_ACCESS_OUT_OF_RANGE;

    char value[48];
    switch (row_index) {
        case 0:
            snprintf(value, sizeof(value), "%u of %u", static_cast<unsigned>(component_index) + 1u,
                     static_cast<unsigned>(model.result->component_count));
            set_row(out, "Component", value);
            break;
        case 1:
            snprintf(value, sizeof(value), "%u (zero-based)",
                     static_cast<unsigned>(component->table_ordinal));
            set_row(out, "Table ordinal", value);
            break;
        case 2:
            snprintf(value, sizeof(value), "%u", static_cast<unsigned>(component->declared_index));
            set_row(out, "Declared index", value);
            break;
        case 3:
            snprintf(value, sizeof(value), "%u", static_cast<unsigned>(component->declared_type));
            set_row(out, "Declared type", value);
            break;
        case 4:
            {
                char name[sizeof(component->name) + 1];
                copy_component_name(*component, name, sizeof(name));
                set_row(out, "Declared name", name);
            }
            break;
        case 5:
            snprintf(value, sizeof(value), "0x%08lX (%lu)",
                     static_cast<unsigned long>(component->logical_offset),
                     static_cast<unsigned long>(component->logical_offset));
            set_row(out, "Logical UFW offset", value);
            break;
        case 6:
            snprintf(value, sizeof(value), "0x%08lX (%lu B)",
                     static_cast<unsigned long>(component->payload_length),
                     static_cast<unsigned long>(component->payload_length));
            set_row(out, "Payload length", value);
            break;
        case 7:
            snprintf(value, sizeof(value), "0x%04X",
                     static_cast<unsigned>(component->declared_crc16));
            set_row(out, "Declared CRC16", value);
            break;
        case 8:
            snprintf(value, sizeof(value), "0x%04X",
                     static_cast<unsigned>(component->calculated_crc16));
            set_row(out, "Calculated CRC16", value);
            break;
        case 9:
            set_row(out, "CRC verification",
                    component->crc_verified ? "VERIFIED" : "NOT VERIFIED",
                    component->crc_verified ? EMPHASIS_VERIFIED : EMPHASIS_WARNING);
            break;
        case 10:
            set_row(out, "Installation meaning", installation_meaning(*component), EMPHASIS_WARNING);
            break;
        default:
            return COMPONENT_ACCESS_OUT_OF_RANGE;
    }
    return COMPONENT_ACCESS_OK;
}

bool format_size(uint32_t bytes, char *output, size_t output_size) {
    if (!output || output_size == 0) return false;
    if (bytes < 1024u) {
        snprintf(output, output_size, "%lu B", static_cast<unsigned long>(bytes));
    } else if (bytes < 1024u * 1024u) {
        const uint32_t tenths = (bytes * 10u + 512u) / 1024u;
        snprintf(output, output_size, "%lu.%lu KiB", static_cast<unsigned long>(tenths / 10u),
                 static_cast<unsigned long>(tenths % 10u));
    } else {
        const uint32_t whole_kib = bytes / 1024u;
        const uint32_t tenths = (whole_kib * 10u + 512u) / 1024u;
        snprintf(output, output_size, "%lu.%lu MiB", static_cast<unsigned long>(tenths / 10u),
                 static_cast<unsigned long>(tenths % 10u));
    }
    return true;
}

bool truncate_text(const char *input, char *output, size_t output_size) {
    return copy_text(output, output_size, input);
}

}  // namespace inspection_presenter