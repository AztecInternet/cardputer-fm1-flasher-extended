#include "system_time.h"

#include <stdio.h>

namespace {
int passed;
int failed;
#define CHECK(value) do { if (!(value)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #value); return false; } } while (0)

bool validates_and_formats_utc_time() {
    backup_metadata::DateTime value;
    CHECK(system_time::utc_date_time(1797075000, &value));
    CHECK(value.year == 2026 && value.month == 12 && value.day == 12);
    CHECK(value.hour == 11 && value.minute == 30 && value.available);
    return true;
}

bool rejects_unavailable_or_invalid_time() {
    backup_metadata::DateTime value{2026, 1, 1, 1, 1, true};
    CHECK(!system_time::valid(0));
    CHECK(!system_time::utc_date_time(0, &value));
    CHECK(!value.available);
    CHECK(system_time::valid(system_time::MINIMUM_VALID_EPOCH));
    return true;
}

bool reuses_valid_time_and_requires_invalid_time_sync() {
    CHECK(system_time::synchronization_required(0));
    CHECK(!system_time::synchronization_required(system_time::MINIMUM_VALID_EPOCH));
    CHECK(!system_time::synchronization_required(1797075000));
    return true;
}

bool sync_timeout_is_bounded() {
    CHECK(!system_time::sync_timed_out(system_time::SYNC_TIMEOUT_MS - 1));
    CHECK(system_time::sync_timed_out(system_time::SYNC_TIMEOUT_MS));
    CHECK(system_time::sync_timed_out(system_time::SYNC_TIMEOUT_MS + 1));
    return true;
}

void run(const char *name, bool (*test)()) {
    if (test()) { ++passed; printf("PASS %s\n", name); }
    else ++failed;
}
}  // namespace

int main() {
    run("valid UTC system time", validates_and_formats_utc_time);
    run("invalid system time", rejects_unavailable_or_invalid_time);
    run("valid time reuse", reuses_valid_time_and_requires_invalid_time_sync);
    run("bounded synchronisation timeout", sync_timeout_is_bounded);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}