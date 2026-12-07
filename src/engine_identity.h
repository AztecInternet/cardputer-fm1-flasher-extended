#pragma once

#include <stdint.h>

namespace engine {

enum Model { MODEL_UNKNOWN, MODEL_FM1, MODEL_SMK37 };

struct Unit {
    Model model;
    const char *name;
    const char *why;
};

// Classifies already-collected evidence. SMK-37 remains identifiable solely so
// unsupported hardware can be rejected before any destructive FM-1 operation.
Unit classify_unit(uint16_t chip_key, uint32_t flash_id, bool calibration_reads_ok,
                   bool trimdat, bool trimcopy);

inline bool fm1_operation_allowed(Model model) { return model == MODEL_FM1; }

// A full backup scans the complete image and may reveal calibration evidence
// missed by the initial bounded probe. Destructive work remains blocked then.
inline bool backup_identity_safe(Model model, bool smk37_marks) {
    return fm1_operation_allowed(model) && !smk37_marks;
}

}  // namespace engine