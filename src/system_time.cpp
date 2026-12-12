#include "system_time.h"

namespace system_time {

bool valid(time_t value) { return value >= MINIMUM_VALID_EPOCH; }

bool synchronization_required(time_t value) { return !valid(value); }

bool utc_date_time(time_t value, backup_metadata::DateTime *date_time) {
    if (!date_time) return false;
    *date_time = backup_metadata::DateTime{};
    if (!valid(value)) return false;
    struct tm utc = {};
    if (!gmtime_r(&value, &utc)) return false;
    date_time->year = utc.tm_year + 1900;
    date_time->month = utc.tm_mon + 1;
    date_time->day = utc.tm_mday;
    date_time->hour = utc.tm_hour;
    date_time->minute = utc.tm_min;
    date_time->available = true;
    if (!backup_metadata::valid_date_time(*date_time)) {
        *date_time = backup_metadata::DateTime{};
        return false;
    }
    return true;
}

backup_metadata::DateTime current_utc() {
    backup_metadata::DateTime date_time;
    const time_t now = time(nullptr);
    utc_date_time(now, &date_time);
    return date_time;
}

bool sync_timed_out(uint32_t elapsed_ms) { return elapsed_ms >= SYNC_TIMEOUT_MS; }

}  // namespace system_time