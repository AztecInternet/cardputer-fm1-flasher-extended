#pragma once

#include <stdint.h>
#include <time.h>

#include "backup_metadata.h"

namespace system_time {

static constexpr time_t MINIMUM_VALID_EPOCH = 1704067200;  // 2024-01-01 00:00:00 UTC
static constexpr uint32_t SYNC_TIMEOUT_MS = 10000;

bool valid(time_t value);
bool synchronization_required(time_t value);
bool utc_date_time(time_t value, backup_metadata::DateTime *date_time);
backup_metadata::DateTime current_utc();
bool sync_timed_out(uint32_t elapsed_ms);

}  // namespace system_time