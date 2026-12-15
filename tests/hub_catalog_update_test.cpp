#include "hub_catalog_update.h"
#include "inspector_fonts.h"
#include "ui_typography.h"

#include <initializer_list>
#include <stdio.h>
#include <string.h>

namespace {
using namespace hub_catalog_update;
constexpr time_t NOW = 1797075000;
int passed = 0, failed = 0;
#define CHECK(value) do { if (!(value)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #value); return false; } } while (0)

struct PersistentStore {
    uint64_t last = 0;
    bool readable = true;
    bool writable = true;
    unsigned writes = 0;
    bool read(uint64_t &value) { value = last; return readable; }
    bool write(uint64_t value) {
        ++writes;
        if (!writable) return false;
        last = value;
        return true;
    }
};

bool first_attempt_and_rolling_boundary() {
    PersistentStore store;
    CHECK(inspect(store, NOW).status == READY);
    CHECK(store.writes == 0);
    CHECK(reserve(store, NOW).status == READY);
    CHECK(store.last == static_cast<uint64_t>(NOW));
    CHECK(reserve(store, NOW).status == WAIT);
    CHECK(inspect(store, NOW).remaining_seconds == 86400);
    CHECK(inspect(store, NOW).next_attempt_epoch == static_cast<uint64_t>(NOW) + INTERVAL_SECONDS);
    CHECK(reserve(store, NOW + 86399).status == WAIT);
    CHECK(inspect(store, NOW + 86399).remaining_seconds == 1);
    CHECK(inspect(store, NOW + 86399).next_attempt_epoch == static_cast<uint64_t>(NOW) + INTERVAL_SECONDS);
    CHECK(store.writes == 1);
    CHECK(reserve(store, NOW + 86400).status == READY);
    CHECK(store.writes == 2);
    CHECK(store.last == static_cast<uint64_t>(NOW + 86400));
    return true;
}

bool reboot_and_failed_attempt() {
    PersistentStore first;
    CHECK(reserve(first, NOW).status == READY);
    // No success callback. A new instance representing the stored NVS value
    // after reboot must honour the failed/interrupted attempt as well.
    PersistentStore after_reboot;
    after_reboot.last = first.last;
    CHECK(reserve(after_reboot, 0).status == CLOCK_REQUIRED);
    CHECK(after_reboot.writes == 0);
    CHECK(reserve(after_reboot, NOW + 3600).status == WAIT);
    CHECK(after_reboot.writes == 0);
    CHECK(inspect(after_reboot, NOW + 3600).remaining_seconds == 23 * 3600);
    CHECK(reserve(after_reboot, NOW + INTERVAL_SECONDS).status == READY);
    return true;
}

bool rejects_invalid_time_and_storage() {
    PersistentStore store;
    CHECK(reserve(store, 0).status == CLOCK_REQUIRED);
    CHECK(reserve(store, -1).status == CLOCK_REQUIRED);
    CHECK(store.writes == 0);
    store.last = NOW;
    CHECK(reserve(store, NOW - 1).status == CLOCK_BEHIND);
    CHECK(store.writes == 0);
    store.last = 1;
    CHECK(reserve(store, NOW).status == STORAGE_ERROR);
    store.last = 0;
    store.readable = false;
    CHECK(reserve(store, NOW).status == STORAGE_ERROR);
    CHECK(store.writes == 0);
    store.readable = true;
    store.writable = false;
    CHECK(reserve(store, NOW).status == STORAGE_ERROR);
    CHECK(store.last == 0 && store.writes == 1);
    store.writable = true;
    CHECK(reserve(store, NOW).status == READY);
    return true;
}

bool wait_wording_and_geometry() {
    char text[40];
    const struct { uint64_t epoch; const char *expected; } cases[] = {
        {1797405960, "after 07:26 on Wed 16th."},
        {1797405901, "after 07:26 on Wed 16th."},
        {1798761599, "after 00:00 on Fri 1st."},
        {1835395200, "after 00:00 on Tue 29th."},
        {1796979900, "after 09:05 on Fri 11th."},
        {1797066300, "after 09:05 on Sat 12th."},
        {1797152700, "after 09:05 on Sun 13th."},
        {1797843900, "after 09:05 on Mon 21st."},
        {1797930300, "after 09:05 on Tue 22nd."},
        {1798016700, "after 09:05 on Wed 23rd."},
    };
    for (const auto &item : cases) {
        CHECK(format_next_attempt(item.epoch, "Europe/London", text, sizeof text));
        CHECK(strcmp(text, item.expected) == 0);
    }
    CHECK(!format_next_attempt(0, "Europe/London", text, sizeof text));
    CHECK(!format_next_attempt(UINT64_MAX, "Europe/London", text, sizeof text));
    CHECK(!format_next_attempt(1797405960, "Europe/London", text, 4));
    CHECK(!format_next_attempt(1797405960, "Europe/London", nullptr, 0));
    // Cover every time of day and date in a month, then all weekday labels
    // paired with each day number across successive months.
    for (uint64_t offset = 0; offset < 31u * 86400u; offset += 60u) {
        CHECK(format_next_attempt(1796083200u + offset, "Europe/London", text, sizeof text));
        CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18, text) <= 224);
    }
    for (uint64_t offset = 0; offset < 366u * 86400u; offset += 86400u) {
        CHECK(format_next_attempt(1796083200u + offset, "Europe/London", text, sizeof text));
        CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18, text) <= 224);
    }
    for (const char *line : {"Next Catalogue Update available", "Check network time", "Update time unavailable"}) {
        CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18, line) <= 224);
    }
    CHECK(45 + 22 + inspector_fonts::BarlowMedium18.line_height <= 109);
    CHECK(32 + 22 + inspector_fonts::BarlowMedium18.line_height <= 80);
    return true;
}

bool local_time_and_daylight_saving() {
    char text[40];
    const struct { const char *zone; uint64_t epoch; const char *expected; } cases[] = {
        {"Europe/London", 1784186760, "after 08:26 on Thu 16th."},
        {"Europe/London", 1774745999, "after 02:00 on Sun 29th."},
        {"Europe/London", 1792890000, "after 01:00 on Sun 25th."},
        {"America/New_York", 1797405960, "after 02:26 on Wed 16th."},
        {"America/Los_Angeles", 1797405960, "after 23:26 on Tue 15th."},
        {"US/Pacific", 1797405960, "after 23:26 on Tue 15th."},
        {"Asia/Kathmandu", 1797405960, "after 13:11 on Wed 16th."},
        {"Australia/Adelaide", 1797405960, "after 17:56 on Wed 16th."},
        {"Pacific/Auckland", 1797435000, "after 04:30 on Thu 17th."},
        {"Australia/Lord_Howe", 1775314800, "after 01:30 on Sun 5th."},
        {"Africa/Casablanca", 1772349960, "after 07:26 on Sun 1st."},
        {"Asia/Jerusalem", 1784186760, "after 10:26 on Thu 16th."},
        {"America/St_Johns", 1797405960, "after 03:56 on Wed 16th."},
        {"Etc/UTC", 1797405960, "after 07:26 on Wed 16th."},
    };
    for (const auto &item : cases) {
        CHECK(format_next_attempt(item.epoch, item.zone, text, sizeof text));
        CHECK(strcmp(text, item.expected) == 0);
        CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18, text) <= 224);
    }
    // The exact gate remains a UTC elapsed-time decision even across DST.
    PersistentStore store;
    CHECK(reserve(store, 1774700000).status == READY);
    CHECK(inspect(store, 1774700000 + 86399).status == WAIT);
    CHECK(inspect(store, 1774700000 + 86400).status == READY);
    CHECK(!format_next_attempt(1797405960, "", text, sizeof text));
    CHECK(!format_next_attempt(1797405960, "Unknown/Place", text, sizeof text));
    CHECK(!format_next_attempt(2240611200ULL, "Europe/London", text, sizeof text));
    CHECK(text[0] == 0);
    format_wait(86400, text, sizeof text);
    CHECK(strcmp(text, "in 24 hours.") == 0);
    format_wait(3601, text, sizeof text);
    CHECK(strcmp(text, "in 1 h 1 min.") == 0);
    format_wait(1, text, sizeof text);
    CHECK(strcmp(text, "in 1 minute.") == 0);
    for (uint32_t seconds = 1; seconds <= INTERVAL_SECONDS; seconds += 60) {
        format_wait(seconds, text, sizeof text);
        CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18, text) <= 224);
    }
    return true;
}

bool bounded_geo_response_and_refresh_policy() {
    char zone[hub_local_time::ZONE_CAPACITY];
    const char *good = R"json({"accuracy":5,"city":"London","ip":"192.0.2.1","organization":"escaped \" \u0041","timezone":"Europe/London","asn":123})json";
    CHECK(hub_local_time::parse_response(good, strlen(good), zone, sizeof zone));
    CHECK(strcmp(zone, "Europe/London") == 0);
    const char *bad[] = {
        R"({"timezone":"Invalid/Place"})", R"({"timezone":null})",
        R"({"city":"London"})", R"({"timezone":"Europe/London")",
        R"({"timezone":"Europe/London","timezone":"Asia/Tokyo"})",
        R"({"timezone":"Europe/London"}garbage)", R"({"nested":{"timezone":"Europe/London"}})",
        R"([{"timezone":"Europe/London"}])", R"({"timezone":"Europe/London",})",
        R"({"timezone":"Europe/London","number":00})", R"({"timezone":"Europe/London","ip":"unterminated})",
    };
    for (const char *item : bad) {
        CHECK(!hub_local_time::parse_response(item, strlen(item), zone, sizeof zone));
        CHECK(zone[0] == 0);
    }
    CHECK(!hub_local_time::parse_response(good, strlen(good), zone, 4));
    CHECK(!hub_local_time::parse_response(good, hub_local_time::RESPONSE_LIMIT + 1, zone, sizeof zone));
    CHECK(hub_local_time::refresh_due(0, NOW));
    CHECK(!hub_local_time::refresh_due(0, 0));
    CHECK(!hub_local_time::refresh_due(NOW, NOW - 1));
    CHECK(!hub_local_time::refresh_due(NOW, NOW + 86399));
    CHECK(hub_local_time::refresh_due(NOW, NOW + 86400));
    return true;
}

void run(const char *name, bool (*test)()) {
    if (test()) { ++passed; printf("PASS %s\n", name); }
    else ++failed;
}
}  // namespace

int main() {
    run("first attempt and exact rolling 24-hour boundary", first_attempt_and_rolling_boundary);
    run("reboot and failed attempt remain limited", reboot_and_failed_attempt);
    run("invalid time, rollback and persistence fail closed", rejects_invalid_time_and_storage);
    run("next available date, minute rounding and notice geometry", wait_wording_and_geometry);
    run("regional time, daylight saving and countdown fallback", local_time_and_daylight_saving);
    run("bounded GeoJS parsing and daily refresh policy", bounded_geo_response_and_refresh_policy);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
