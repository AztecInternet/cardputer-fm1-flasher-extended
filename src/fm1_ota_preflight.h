// Portable package preparation, target-observation and existing OTA selector
// handoff for the FM-1 installation UI. Hardware execution remains separate.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "fm1_fwsc_package.h"
#include "fm1_loader_classifier.h"
#include "official_legacy_ota.h"

namespace fm1_ota_preflight {

static constexpr size_t TARGET_IDENTITY_SIZE = 28;
static constexpr uint8_t MAX_COMPONENTS = fm1_fwsc_package::MAX_COMPONENTS;

enum PackageStatus : uint8_t {
    PACKAGE_BLOCKED = 0,
    PACKAGE_PREPARED_CANDIDATE,
};

enum CapabilityStatus : uint8_t {
    CAPABILITY_NOT_QUERIED = 0,
    CAPABILITY_VALID,
    CAPABILITY_TIMED_OUT,
    CAPABILITY_MALFORMED,
    CAPABILITY_UNSUPPORTED,
    CAPABILITY_TRANSPORT_FAILED,
    CAPABILITY_RESCUE_LOADER,
};

enum TargetStatus : uint8_t {
    TARGET_BLOCKED = 0,
    TARGET_TIMEOUT_OBSERVED,
    TARGET_TAGGED_OBSERVED,
    TARGET_RESCUE_LOADER_OBSERVED,
};

struct ComponentSummary {
    char name[17] = {};
    uint16_t type = 0;
    uint16_t index = 0;
    uint32_t size = 0;
    bool crc_verified = false;
    bool encrypted = false;
    bool opaque_preserved = false;
};

struct PackageReport {
    PackageStatus status = PACKAGE_BLOCKED;
    uint32_t file_size = 0;
    uint32_t logical_size = 0;
    uint32_t application_size = 0;
    uint32_t loader_size = 0;
    uint8_t component_count = 0;
    bool has_opaque_type_101 = false;
    bool has_other_opaque_components = false;
    bool has_trimmed_padding = false;
    char filename[96] = {};
    char format_identity[64] = {};
    char package_class[16] = {};
    char package_sha256[65] = {};
    char loader_sha256[65] = {};
    char reason[160] = {};
    ComponentSummary components[MAX_COMPONENTS] = {};
    fm1_loader_classifier::Evidence loader_evidence;
};

struct Workspace {
    fm1_fwsc_package::Workspace package;
};

struct TargetReport {
    TargetStatus status = TARGET_BLOCKED;
    CapabilityStatus capability = CAPABILITY_NOT_QUERIED;
    uint16_t vid = 0;
    uint16_t pid = 0;
    bool identity_valid = false;
    ota_capability::Capability capability_data;
    ota_capability::BootloaderInfo bootloader_data;
    char identity[TARGET_IDENTITY_SIZE] = {};
    char method[40] = {};
    char reason[128] = {};
};

enum ConfirmationState : uint8_t {
    CONFIRM_REVIEW = 0,
    CONFIRM_ARMED,
    CONFIRM_LOCKED,
    CONFIRM_CANCELLED,
};

enum ConfirmationInput : uint8_t {
    CONFIRM_INPUT_NONE = 0,
    CONFIRM_INPUT_ENTER,
    CONFIRM_INPUT_LOCK_KEY,
    CONFIRM_INPUT_CANCEL,
};

bool prepare_package(fw::Stream &source, const char *filename,
                     PackageReport *report, Workspace *workspace,
                     const fm1_fwsc_package::Options &options = fm1_fwsc_package::Options{},
                     fm1_fwsc_package::Package *prepared_package = nullptr);
TargetReport assess_target(uint16_t vid, uint16_t pid, const char *identity,
                           CapabilityStatus capability,
                           const ota_capability::Capability *capability_data = nullptr,
                           const ota_capability::BootloaderInfo *bootloader_data = nullptr);
bool select_installation(const fm1_fwsc_package::Package &package,
                         const TargetReport &target, bool force_confirmed,
                         official_legacy_ota::SessionConfig *config,
                         official_legacy_ota::Selection *selection);
bool preparation_ready(const PackageReport &package, const TargetReport &target);
ConfirmationState confirm_transition(ConfirmationState state, ConfirmationInput input,
                                     bool preparation_is_ready);
const char *package_status_name(PackageStatus status);
const char *target_status_name(TargetStatus status);
const char *capability_status_name(CapabilityStatus status);

}  // namespace fm1_ota_preflight