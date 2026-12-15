#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <time.h>
#include <limits>

#include "system_time.h"
#include "hub_local_time.h"

namespace hub_catalog_update {

static constexpr uint32_t INTERVAL_SECONDS = 24u * 60u * 60u;

enum Status : uint8_t { READY, CLOCK_REQUIRED, WAIT, CLOCK_BEHIND, STORAGE_ERROR };
struct Decision {
    Status status;
    uint32_t remaining_seconds;
    uint64_t next_attempt_epoch = 0;
};

// An absent timestamp is represented by zero. A failed read must not be
// interpreted as absence. A backward clock never grants an early request.
inline Decision evaluate(bool readable, uint64_t last_attempt, time_t now) {
    if (!readable || (last_attempt && last_attempt <
                     static_cast<uint64_t>(system_time::MINIMUM_VALID_EPOCH)))
        return {STORAGE_ERROR, 0};
    if (!system_time::valid(now)) return {CLOCK_REQUIRED, 0};
    const uint64_t current = static_cast<uint64_t>(now);
    if (!last_attempt) return {READY, 0};
    if (current < last_attempt) return {CLOCK_BEHIND, 0};
    const uint64_t elapsed = current - last_attempt;
    if (elapsed >= INTERVAL_SECONDS) return {READY, 0};
    return {WAIT, static_cast<uint32_t>(INTERVAL_SECONDS - elapsed),
            last_attempt + INTERVAL_SECONDS};
}

template<class Store>
Decision inspect(Store &store, time_t now) {
    uint64_t last_attempt = 0;
    const bool readable = store.read(last_attempt);
    return evaluate(readable, last_attempt, now);
}

// Commit before any catalogue request: a failed transfer or a power loss
// after this point counts as an attempt, not permission to try again.
template<class Store>
Decision reserve(Store &store, time_t now) {
    const Decision decision = inspect(store, now);
    if (decision.status != READY) return decision;
    if (!store.write(static_cast<uint64_t>(now))) return {STORAGE_ERROR, 0};
    return decision;
}

// Display the first whole minute at which the request is allowed. The actual
// gate retains its exact second-level boundary and never depends on this text.
inline bool format_next_attempt(uint64_t epoch, const char *zone, char *output, size_t size) {
    if (!output || !size) return false;
    output[0] = 0;
    if (epoch < static_cast<uint64_t>(system_time::MINIMUM_VALID_EPOCH) ||
        epoch > static_cast<uint64_t>(std::numeric_limits<time_t>::max()) - 59u)
        return false;
    const time_t minute = static_cast<time_t>(((epoch + 59u) / 60u) * 60u);
    struct tm local = {};
    if (!hub_local_time::to_local(zone, minute, &local) || local.tm_wday < 0 || local.tm_wday > 6 ||
        local.tm_mday < 1 || local.tm_mday > 31) return false;
    static constexpr const char *DAYS[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    const int day = local.tm_mday;
    const char *suffix = "th";
    if (day < 11 || day > 13) {
        if (day % 10 == 1) suffix = "st";
        else if (day % 10 == 2) suffix = "nd";
        else if (day % 10 == 3) suffix = "rd";
    }
    const int written = snprintf(output, size, "after %02d:%02d on %s %d%s.",
                                 local.tm_hour, local.tm_min, DAYS[local.tm_wday], day, suffix);
    return written >= 0 && static_cast<size_t>(written) < size;
}

// If the regional timezone is unknown, show a rounded-up relative wait rather
// than presenting UTC as if it were local time.
inline void format_wait(uint32_t seconds, char *output, size_t size) {
    if (!output || !size) return;
    if (seconds > INTERVAL_SECONDS) seconds = INTERVAL_SECONDS;
    const unsigned minutes = (seconds + 59u) / 60u;
    const unsigned hours = minutes / 60u, rest = minutes % 60u;
    if (hours && rest)
        snprintf(output, size, "in %u h %u min.", hours, rest);
    else if (hours)
        snprintf(output, size, "in %u hour%s.", hours, hours == 1 ? "" : "s");
    else
        snprintf(output, size, "in %u minute%s.", minutes, minutes == 1 ? "" : "s");
}

}  // namespace hub_catalog_update
