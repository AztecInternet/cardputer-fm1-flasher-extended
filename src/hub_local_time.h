#pragma once

#include <stddef.h>
#include <stdint.h>
#include <time.h>

namespace hub_local_time {

static constexpr size_t ZONE_CAPACITY = 64;
static constexpr size_t RESPONSE_LIMIT = 2048;
static constexpr uint32_t REFRESH_SECONDS = 86400;

bool known_zone(const char *name);
bool to_local(const char *name, time_t utc, struct tm *local);
// The GeoJS single-IP response is a flat JSON object. Retain only its timezone.
bool parse_response(const char *json, size_t length, char *zone, size_t capacity);
bool refresh_due(uint64_t last_attempt, time_t now);

}  // namespace hub_local_time
