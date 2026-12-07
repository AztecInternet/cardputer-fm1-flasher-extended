#include "battery_policy.h"

#include <stdio.h>

namespace {

int passed;
int failed;

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return false; } } while (0)

bool thresholds_are_inclusive_and_configurable() {
    CHECK(battery_policy::level(battery_policy::from_percentage(26)) == battery_policy::LEVEL_NORMAL);
    CHECK(battery_policy::level(battery_policy::from_percentage(25)) == battery_policy::LEVEL_LOW);
    CHECK(battery_policy::level(battery_policy::from_percentage(11)) == battery_policy::LEVEL_LOW);
    CHECK(battery_policy::level(battery_policy::from_percentage(10)) == battery_policy::LEVEL_CRITICAL);
    const battery_policy::Thresholds custom = {30, 15};
    CHECK(battery_policy::level(battery_policy::from_percentage(16), custom) == battery_policy::LEVEL_LOW);
    CHECK(battery_policy::level(battery_policy::from_percentage(15), custom) == battery_policy::LEVEL_CRITICAL);
    return true;
}

bool invalid_readings_remain_unknown() {
    const battery_policy::Reading negative = battery_policy::from_percentage(-1, true, true);
    const battery_policy::Reading excessive = battery_policy::from_percentage(101);
    CHECK(!negative.known && negative.percent == 0);
    CHECK(!negative.charging_known && !negative.charging);
    CHECK(!excessive.known);
    CHECK(battery_policy::level(negative) == battery_policy::LEVEL_UNKNOWN);
    CHECK(battery_policy::start_decision(negative) ==
          battery_policy::START_ACKNOWLEDGEMENT_REQUIRED);
    CHECK(battery_policy::start_decision(negative, true) == battery_policy::START_ALLOWED);
    return true;
}

bool low_battery_requires_acknowledgement() {
    const battery_policy::Reading low = battery_policy::from_percentage(20);
    CHECK(battery_policy::start_decision(low, false) ==
          battery_policy::START_ACKNOWLEDGEMENT_REQUIRED);
    CHECK(battery_policy::start_decision(low, true) == battery_policy::START_ALLOWED);
    return true;
}

bool installation_eligibility_blocks_only_critical_readings() {
    CHECK(battery_policy::installation_eligible(battery_policy::from_percentage(100)));
    CHECK(battery_policy::installation_eligible(battery_policy::from_percentage(11)));
    CHECK(!battery_policy::installation_eligible(battery_policy::from_percentage(10)));
    CHECK(!battery_policy::installation_eligible(battery_policy::from_percentage(0)));
    CHECK(battery_policy::installation_eligible(battery_policy::Reading{}));
    return true;
}

bool charging_status_is_preserved_only_when_known() {
    const battery_policy::Reading charging = battery_policy::from_percentage(50, true, true);
    const battery_policy::Reading unavailable = battery_policy::from_percentage(50, false, true);
    CHECK(charging.charging_known && charging.charging);
    CHECK(!unavailable.charging_known && !unavailable.charging);
    return true;
}

void run(const char *name, bool (*test)()) {
    if (test()) { ++passed; printf("PASS %s\n", name); }
    else { ++failed; printf("FAIL %s\n", name); }
}

}  // namespace

int main() {
    run("thresholds are inclusive and configurable", thresholds_are_inclusive_and_configurable);
    run("invalid readings remain unknown", invalid_readings_remain_unknown);
    run("low battery requires acknowledgement", low_battery_requires_acknowledgement);
    run("installation eligibility blocks only critical readings",
        installation_eligibility_blocks_only_critical_readings);
    run("charging status is preserved only when known", charging_status_is_preserved_only_when_known);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}