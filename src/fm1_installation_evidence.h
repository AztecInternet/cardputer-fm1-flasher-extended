// Read-only FM-1 installation-evidence status contract.
//
// This module reports evidence gaps only. It does not inspect files, access a
// device, resolve a recipe, run preflight or expose an installation operation.
#pragma once

#include <stdint.h>

#include "inspection_service.h"

namespace fm1_installation_evidence {

enum Readiness : uint8_t {
    READINESS_NOT_READY = 0,
};

enum Category : uint8_t {
    CATEGORY_EXACT_ARTIFACT_IDENTITY = 0,
    CATEGORY_COMPONENT_INTEGRITY,
    CATEGORY_PACKAGE_BUILDING,
    CATEGORY_HARDWARE_COMPATIBILITY,
    CATEGORY_PHYSICAL_FLASH_LAYOUT,
    CATEGORY_PROTECTED_STATE,
    CATEGORY_BACKUP_AND_RESTORE,
    CATEGORY_RECOVERY_AND_POWER_LOSS,
    CATEGORY_TRUSTED_RECIPE,
    CATEGORY_EXECUTION_BACKEND,
    CATEGORY_COUNT,
};

enum Status : uint8_t {
    STATUS_UNKNOWN = 0,
    STATUS_DESCRIPTIVE_EVIDENCE,
    STATUS_AVAILABLE_NOT_AUTHORITY,
    STATUS_MISSING_BLOCKER,
};

// Caller observations are deliberately descriptive. Even exact recognition and
// valid component CRCs cannot promote installation readiness or authority.
struct Observations {
    bool exact_profile_recognised = false;
    bool all_component_crcs_valid = false;
};

struct Assessment {
    const char *profile_id = nullptr;
    bool profile_registered = false;
    Readiness readiness = READINESS_NOT_READY;
    inspection::InstallationAuthority installation_authority =
        inspection::INSTALLATION_AUTHORITY_NONE;
    Status categories[CATEGORY_COUNT] = {};
};

Assessment assess(const char *profile_id, const Observations &observations = Observations{});
const char *readiness_name(Readiness readiness);
const char *category_name(Category category);
const char *status_name(Status status);

}  // namespace fm1_installation_evidence