#include "fm1_ota_preflight.h"

#include <stdio.h>
#include <string.h>

namespace fm1_ota_preflight {
namespace {

void copy_text(char *out, size_t capacity, const char *text) {
    if (out && capacity) snprintf(out, capacity, "%s", text ? text : "");
}

void digest_hex(const fm1pkg::Digest &digest, char out[65]) {
    for (size_t i = 0; i < sizeof digest.bytes; ++i) {
        snprintf(out + i * 2, 65 - i * 2, "%02x", digest.bytes[i]);
    }
}

bool same_ascii_case_insensitive(const char *a, const char *b) {
    if (!a || !b) return false;
    while (*a && *b) {
        char ca = *a >= 'A' && *a <= 'Z' ? *a - 'A' + 'a' : *a;
        char cb = *b >= 'A' && *b <= 'Z' ? *b - 'A' + 'a' : *b;
        if (ca != cb) return false;
        ++a;
        ++b;
    }
    return *a == *b;
}

}  // namespace

bool prepare_package(fw::Stream &source, const char *filename,
                     PackageReport *report, Workspace *workspace,
                     const fm1_fwsc_package::Options &options,
                     fm1_fwsc_package::Package *prepared_package) {
    if (report) *report = PackageReport{};
    if (prepared_package) *prepared_package = fm1_fwsc_package::Package{};
    if (!report || !workspace) return false;
    copy_text(report->filename, sizeof report->filename, filename);
    report->file_size = source.size;

    fm1_fwsc_package::Package package;
    char error[160] = {};
    if (!fm1_fwsc_package::prepare(source, &package, &workspace->package,
                                   options, error, sizeof error)) {
        copy_text(report->reason, sizeof report->reason,
                  error[0] ? error : "FWSC package preparation failed");
        return true;
    }
    if (prepared_package) *prepared_package = package;
    report->logical_size = package.logical_size;
    copy_text(report->format_identity, sizeof report->format_identity, package.product);
    copy_text(report->package_class, sizeof report->package_class,
              fm1_fwsc_package::package_class_name(package.package_class));
    report->component_count = package.component_count;
    for (uint8_t i = 0; i < report->component_count; ++i) {
        const fm1_fwsc_package::Component &source_component = package.components[i];
        ComponentSummary &component = report->components[i];
        copy_text(component.name, sizeof component.name, source_component.name);
        component.type = source_component.type;
        component.index = source_component.index;
        component.size = source_component.size;
        component.crc_verified = source_component.crc_verified;
        component.encrypted = source_component.encrypted_size != 0;
        component.opaque_preserved = source_component.opaque;
        if (source_component.type == 101) report->has_opaque_type_101 = true;
        if (source_component.opaque && source_component.type != 101)
            report->has_other_opaque_components = true;
        if (source_component.trimmed_padding) report->has_trimmed_padding = true;
    }
    report->application_size = package.application_size;
    report->loader_size = package.loader_size;
    digest_hex(package.physical_sha256, report->package_sha256);
    digest_hex(package.loader_sha256, report->loader_sha256);

    // Diagnostic only: does not participate in the existing selection decision.
    report->loader_evidence = fm1_loader_classifier::classify(package);
    report->status = PACKAGE_PREPARED_CANDIDATE;
    copy_text(report->reason, sizeof report->reason,
              report->has_opaque_type_101 || report->has_other_opaque_components
                  ? "Prepared package; opaque components are preserved as logical data"
                  : "Prepared package; target compatibility remains a separate decision");
    return true;
}

TargetReport assess_target(uint16_t vid, uint16_t pid, const char *identity,
                           CapabilityStatus capability,
                           const ota_capability::Capability *capability_data,
                           const ota_capability::BootloaderInfo *bootloader_data) {
    TargetReport report;
    report.vid = vid;
    report.pid = pid;
    report.capability = capability;
    if (capability_data) report.capability_data = *capability_data;
    if (bootloader_data) report.bootloader_data = *bootloader_data;
    copy_text(report.identity, sizeof report.identity, identity);
    if (identity && identity[0] && strlen(identity) < sizeof report.identity) {
        report.identity_valid = true;
        for (const char *p = identity; *p; ++p) {
            if ((uint8_t)*p < 0x20 || (uint8_t)*p > 0x7e) report.identity_valid = false;
        }
    }
    if (!report.identity_valid) {
        copy_text(report.reason, sizeof report.reason, "No valid FM-1 protocol identity was received");
        return report;
    }
    if (capability == CAPABILITY_TIMED_OUT) {
        report.status = TARGET_TIMEOUT_OBSERVED;
        copy_text(report.method, sizeof report.method, "Reference timeout selection");
        copy_text(report.reason, sizeof report.reason,
                  "Clean 0x31 timeout; package-specific migration or legacy selection requires confirmation");
    } else if (capability == CAPABILITY_VALID) {
        report.status = TARGET_TAGGED_OBSERVED;
        copy_text(report.method, sizeof report.method, "Reference tagged selection");
        copy_text(report.reason, sizeof report.reason,
                  "Valid 0x31 response; package-specific tagged compatibility remains separate");
    } else if (capability == CAPABILITY_RESCUE_LOADER &&
               strcmp(report.identity, "ota-FM-1_900") == 0 && bootloader_data &&
               bootloader_data->protocol_version == 1 && bootloader_data->kind == 1 &&
               bootloader_data->flags == 1 && bootloader_data->chip_key == 0x980F &&
               bootloader_data->flash_size == 1048576 &&
               (bootloader_data->jedec_id == 0x856014 ||
                bootloader_data->jedec_id == 0xB36014) &&
               same_ascii_case_insensitive(bootloader_data->version, "2.3-6bc8f45")) {
        report.status = TARGET_RESCUE_LOADER_OBSERVED;
        copy_text(report.method, sizeof report.method, "Verified rescue bootloader");
        copy_text(report.reason, sizeof report.reason,
                  "m-bootloader 2.3 rescue MIDI mode verified by read-only command 0x12");
    } else {
        copy_text(report.reason, sizeof report.reason,
                  "OTA capability result is not suitable for installation preparation");
    }
    return report;
}

bool select_installation(const fm1_fwsc_package::Package &package,
                         const TargetReport &target, bool force_confirmed,
                         official_legacy_ota::SessionConfig *config,
                         official_legacy_ota::Selection *selection) {
    if (config) *config = official_legacy_ota::SessionConfig{};
    if (selection) *selection = official_legacy_ota::Selection{};
    if (!config || !selection || package.package_class == fm1_fwsc_package::PACKAGE_CLASS_STOCK) {
        if (selection && package.package_class == fm1_fwsc_package::PACKAGE_CLASS_STOCK)
            copy_text(selection->reason, sizeof selection->reason,
                      "stock restoration is not implemented by this installer");
        return false;
    }
    if (package.package_class == fm1_fwsc_package::PACKAGE_CLASS_OPEN && !config->has_build_hash) {
        copy_text(selection->reason, sizeof selection->reason,
                  "open firmware installation requires an unavailable package build identifier");
        return false;
    }

    official_legacy_ota::TargetObservation observation;
    observation.identity = target.identity;
    observation.force_confirmed = force_confirmed;
    observation.capability = target.capability_data;
    observation.rescue_loader = target.status == TARGET_RESCUE_LOADER_OBSERVED;
    switch (target.capability) {
        case CAPABILITY_VALID:
            observation.capability_status = official_legacy_ota::CAPABILITY_VALID;
            break;
        case CAPABILITY_TIMED_OUT:
            observation.capability_status = official_legacy_ota::CAPABILITY_TIMED_OUT;
            break;
        case CAPABILITY_MALFORMED:
            observation.capability_status = official_legacy_ota::CAPABILITY_MALFORMED;
            break;
        case CAPABILITY_UNSUPPORTED:
            observation.capability_status = official_legacy_ota::CAPABILITY_UNSUPPORTED;
            break;
        case CAPABILITY_TRANSPORT_FAILED:
            observation.capability_status = official_legacy_ota::CAPABILITY_TRANSPORT_FAILED;
            break;
        case CAPABILITY_RESCUE_LOADER:
            observation.capability_status = official_legacy_ota::CAPABILITY_RESCUE_LOADER;
            break;
        default:
            observation.capability_status = official_legacy_ota::CAPABILITY_NOT_OBSERVED;
            break;
    }
    return official_legacy_ota::select_mode(package, *config, observation, selection);
}

bool preparation_ready(const PackageReport &package, const TargetReport &target) {
    return package.status == PACKAGE_PREPARED_CANDIDATE &&
           (target.status == TARGET_TIMEOUT_OBSERVED ||
            target.status == TARGET_TAGGED_OBSERVED ||
            target.status == TARGET_RESCUE_LOADER_OBSERVED);
}

ConfirmationState confirm_transition(ConfirmationState state, ConfirmationInput input,
                                     bool preparation_is_ready) {
    if (input == CONFIRM_INPUT_CANCEL) return CONFIRM_CANCELLED;
    if (!preparation_is_ready) return CONFIRM_REVIEW;
    if (state == CONFIRM_REVIEW && input == CONFIRM_INPUT_ENTER) return CONFIRM_ARMED;
    if (state == CONFIRM_ARMED && input == CONFIRM_INPUT_LOCK_KEY) return CONFIRM_LOCKED;
    return state;
}

const char *package_status_name(PackageStatus status) {
    return status == PACKAGE_PREPARED_CANDIDATE ? "PREPARED CANDIDATE" : "BLOCKED";
}

const char *target_status_name(TargetStatus status) {
    switch (status) {
        case TARGET_TIMEOUT_OBSERVED: return "TIMEOUT OBSERVED";
        case TARGET_TAGGED_OBSERVED: return "TAGGED OBSERVED";
        case TARGET_RESCUE_LOADER_OBSERVED: return "RESCUE LOADER VERIFIED";
        default: return "BLOCKED";
    }
}

const char *capability_status_name(CapabilityStatus status) {
    switch (status) {
        case CAPABILITY_VALID: return "VALID 0x31 RESPONSE";
        case CAPABILITY_TIMED_OUT: return "NO 0x31 RESPONSE";
        case CAPABILITY_MALFORMED: return "MALFORMED 0x31 RESPONSE";
        case CAPABILITY_UNSUPPORTED: return "UNSUPPORTED 0x31 VALUES";
        case CAPABILITY_TRANSPORT_FAILED: return "0x31 TRANSPORT FAILED";
        case CAPABILITY_RESCUE_LOADER: return "RESCUE LOADER VERIFIED";
        default: return "NOT QUERIED";
    }
}

}  // namespace fm1_ota_preflight