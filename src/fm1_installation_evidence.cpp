#include "fm1_installation_evidence.h"

#include "fm1pkg_profile_registry.h"

namespace fm1_installation_evidence {

Assessment assess(const char *profile_id, const Observations &observations) {
    Assessment result;
    const fm1pkg::portable::Profile *profile = fm1pkg::portable::find_profile(profile_id);
    result.profile_id = profile ? profile->source.profile_id : nullptr;
    result.profile_registered = profile != nullptr;

    result.categories[CATEGORY_EXACT_ARTIFACT_IDENTITY] =
        profile && observations.exact_profile_recognised
            ? STATUS_DESCRIPTIVE_EVIDENCE
            : STATUS_UNKNOWN;
    result.categories[CATEGORY_COMPONENT_INTEGRITY] =
        profile && observations.all_component_crcs_valid
            ? STATUS_DESCRIPTIVE_EVIDENCE
            : STATUS_UNKNOWN;
    result.categories[CATEGORY_PACKAGE_BUILDING] =
        profile && profile->offline_packaging_available
            ? STATUS_AVAILABLE_NOT_AUTHORITY
            : STATUS_UNKNOWN;

    result.categories[CATEGORY_HARDWARE_COMPATIBILITY] = STATUS_MISSING_BLOCKER;
    result.categories[CATEGORY_PHYSICAL_FLASH_LAYOUT] = STATUS_MISSING_BLOCKER;
    result.categories[CATEGORY_PROTECTED_STATE] = STATUS_MISSING_BLOCKER;
    result.categories[CATEGORY_BACKUP_AND_RESTORE] = STATUS_MISSING_BLOCKER;
    result.categories[CATEGORY_RECOVERY_AND_POWER_LOSS] = STATUS_MISSING_BLOCKER;
    result.categories[CATEGORY_TRUSTED_RECIPE] = STATUS_MISSING_BLOCKER;
    result.categories[CATEGORY_EXECUTION_BACKEND] = STATUS_MISSING_BLOCKER;
    return result;
}

const char *readiness_name(Readiness readiness) {
    return readiness == READINESS_NOT_READY ? "NOT READY" : "NOT READY";
}

const char *category_name(Category category) {
    switch (category) {
        case CATEGORY_EXACT_ARTIFACT_IDENTITY: return "exact artifact identity";
        case CATEGORY_COMPONENT_INTEGRITY: return "component integrity";
        case CATEGORY_PACKAGE_BUILDING: return "package building";
        case CATEGORY_HARDWARE_COMPATIBILITY: return "hardware compatibility";
        case CATEGORY_PHYSICAL_FLASH_LAYOUT: return "physical flash layout";
        case CATEGORY_PROTECTED_STATE: return "protected state";
        case CATEGORY_BACKUP_AND_RESTORE: return "backup and restore";
        case CATEGORY_RECOVERY_AND_POWER_LOSS: return "recovery and power loss";
        case CATEGORY_TRUSTED_RECIPE: return "trusted recipe";
        case CATEGORY_EXECUTION_BACKEND: return "execution backend";
        default: return "unknown";
    }
}

const char *status_name(Status status) {
    switch (status) {
        case STATUS_DESCRIPTIVE_EVIDENCE: return "DESCRIPTIVE EVIDENCE";
        case STATUS_AVAILABLE_NOT_AUTHORITY: return "AVAILABLE, NOT AUTHORITY";
        case STATUS_MISSING_BLOCKER: return "MISSING BLOCKER";
        default: return "UNKNOWN";
    }
}

}  // namespace fm1_installation_evidence