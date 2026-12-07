#pragma once

#include <stdint.h>

namespace battery_policy {

struct Reading {
    bool known = false;
    uint8_t percent = 0;
    bool charging_known = false;
    bool charging = false;
};

struct Thresholds {
    uint8_t warning_max_percent;
    uint8_t block_max_percent;
};

static constexpr Thresholds DEFAULT_THRESHOLDS = {25, 10};

enum Level : uint8_t {
    LEVEL_UNKNOWN = 0,
    LEVEL_NORMAL,
    LEVEL_LOW,
    LEVEL_CRITICAL,
};

enum StartDecision : uint8_t {
    START_ALLOWED = 0,
    START_ACKNOWLEDGEMENT_REQUIRED,
    START_BLOCKED,
};

Reading from_percentage(int percent, bool charging_known = false, bool charging = false);
Level level(const Reading &reading, const Thresholds &thresholds = DEFAULT_THRESHOLDS);
StartDecision start_decision(const Reading &reading, bool warning_acknowledged = false,
                             const Thresholds &thresholds = DEFAULT_THRESHOLDS);
bool installation_eligible(const Reading &reading,
                           const Thresholds &thresholds = DEFAULT_THRESHOLDS);

}  // namespace battery_policy