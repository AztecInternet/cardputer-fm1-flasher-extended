#pragma once

namespace battery_protection {

enum Operation {
    OPERATION_OTA_INSTALL = 0,
    OPERATION_RAW_INSTALL,
    OPERATION_DESTRUCTIVE_RECOVERY,
};

// Applies only before an operation starts. It never cancels or pauses an
// active write. Returns false when the user cancels or the battery is critical.
bool allow_start(Operation operation);

}  // namespace battery_protection