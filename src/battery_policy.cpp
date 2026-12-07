#include "battery_policy.h"

namespace battery_policy {

Reading from_percentage(int percent, bool charging_known, bool charging) {
    Reading reading;
    if (percent < 0 || percent > 100) return reading;
    reading.known = true;
    reading.percent = static_cast<uint8_t>(percent);
    reading.charging_known = charging_known;
    reading.charging = charging_known && charging;
    return reading;
}

Level level(const Reading &reading, const Thresholds &thresholds) {
    if (!reading.known) return LEVEL_UNKNOWN;
    if (reading.percent <= thresholds.block_max_percent) return LEVEL_CRITICAL;
    if (reading.percent <= thresholds.warning_max_percent) return LEVEL_LOW;
    return LEVEL_NORMAL;
}

StartDecision start_decision(const Reading &reading, bool warning_acknowledged,
                             const Thresholds &thresholds) {
    switch (level(reading, thresholds)) {
        case LEVEL_CRITICAL: return START_BLOCKED;
        case LEVEL_LOW:
            return warning_acknowledged ? START_ALLOWED : START_ACKNOWLEDGEMENT_REQUIRED;
        case LEVEL_UNKNOWN:
            return warning_acknowledged ? START_ALLOWED : START_ACKNOWLEDGEMENT_REQUIRED;
        case LEVEL_NORMAL:
        default:
            return START_ALLOWED;
    }
}

bool installation_eligible(const Reading &reading, const Thresholds &thresholds) {
    return start_decision(reading, true, thresholds) != START_BLOCKED;
}

}  // namespace battery_policy