#include "hub_local_time.h"

#include <string.h>
#include <limits>

#include "system_time.h"

namespace hub_local_time {
namespace {
struct Transition { uint32_t minute; int16_t offset_minutes; };
struct Series { uint16_t first, count; };
struct Zone { uint16_t name_offset, series; };
#include "hub_timezone_data.inc"

const Zone *find_zone(const char *name) {
    if (!name || !*name) return nullptr;
    size_t low = 0, high = sizeof ZONES / sizeof ZONES[0];
    while (low < high) {
        const size_t mid = low + (high - low) / 2;
        const int cmp = strcmp(name, ZONE_NAMES + ZONES[mid].name_offset);
        if (cmp == 0) return &ZONES[mid];
        if (cmp < 0) high = mid;
        else low = mid + 1;
    }
    return nullptr;
}

// GeoJS documents string and integer fields. Reject nested, ambiguous or
// truncated responses instead of extracting a substring from arbitrary text.
class FlatJson {
public:
    FlatJson(const char *data, size_t length) : p(data), end(data + length) {}
    void space() { while (p != end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) ++p; }
    bool take(char c) { space(); if (p == end || *p != c) return false; ++p; return true; }
    bool done() { space(); return p == end; }
    bool string(const char *&start, size_t &length, bool &escaped) {
        if (!take('"')) return false;
        start = p;
        escaped = false;
        while (p != end) {
            const unsigned char c = static_cast<unsigned char>(*p++);
            if (c == '"') { length = static_cast<size_t>(p - start - 1); return true; }
            if (c < 32) return false;
            if (c != '\\') continue;
            escaped = true;
            if (p == end) return false;
            const char e = *p++;
            if (e == 'u') {
                for (int i = 0; i < 4; ++i) {
                    if (p == end) return false;
                    const char h = *p++;
                    if (!((h >= '0' && h <= '9') || (h >= 'a' && h <= 'f') ||
                          (h >= 'A' && h <= 'F'))) return false;
                }
            } else if (!strchr("\"\\/bfnrt", e) || !e) return false;
        }
        return false;
    }
    bool skip_value() {
        space();
        if (p == end) return false;
        if (*p == '"') { const char *s; size_t n; bool e; return string(s, n, e); }
        if (*p == 'n' && end - p >= 4 && memcmp(p, "null", 4) == 0) { p += 4; return true; }
        if (*p == '-') ++p;
        if (p == end || *p < '0' || *p > '9') return false;
        if (*p == '0') { ++p; return true; }
        while (p != end && *p >= '0' && *p <= '9') ++p;
        return true;
    }
private:
    const char *p, *end;
};
}  // namespace

bool known_zone(const char *name) { return find_zone(name) != nullptr; }

bool to_local(const char *name, time_t utc, struct tm *local) {
    if (!local || !system_time::valid(utc)) return false;
    const uint64_t minute = static_cast<uint64_t>(utc) / 60;
    if (minute < FIRST_MINUTE || minute >= END_MINUTE) return false;
    const Zone *zone = find_zone(name);
    if (!zone) return false;
    const Series &series = SERIES[zone->series];
    size_t low = series.first, high = low + series.count;
    while (high - low > 1) {
        const size_t mid = low + (high - low) / 2;
        if (TRANSITIONS[mid].minute <= minute) low = mid;
        else high = mid;
    }
    const int64_t shifted = static_cast<int64_t>(utc) +
                            static_cast<int64_t>(TRANSITIONS[low].offset_minutes) * 60;
    if (shifted < 0 || static_cast<uint64_t>(shifted) >
        static_cast<uint64_t>(std::numeric_limits<time_t>::max())) return false;
    const time_t wall = static_cast<time_t>(shifted);
    // Only this display conversion changes. SNTP, TLS, backup and cooldown
    // calculations continue using UTC; the process-wide TZ is never modified.
    return gmtime_r(&wall, local) != nullptr;
}

bool parse_response(const char *json, size_t length, char *zone, size_t capacity) {
    if (!zone || !capacity) return false;
    zone[0] = 0;
    if (!json || !length || length > RESPONSE_LIMIT) return false;
    FlatJson reader(json, length);
    if (!reader.take('{')) return false;
    char candidate[ZONE_CAPACITY] = {};
    bool seen = false;
    do {
        const char *key; size_t key_length; bool escaped;
        if (!reader.string(key, key_length, escaped) || escaped || !reader.take(':')) return false;
        if (key_length == 8 && memcmp(key, "timezone", 8) == 0) {
            const char *value; size_t value_length;
            if (seen || !reader.string(value, value_length, escaped) || escaped ||
                !value_length || value_length >= sizeof candidate || value_length >= capacity) return false;
            memcpy(candidate, value, value_length);
            candidate[value_length] = 0;
            if (!known_zone(candidate)) return false;
            seen = true;
        } else if (!reader.skip_value()) return false;
    } while (reader.take(','));
    if (!reader.take('}') || !reader.done() || !seen) return false;
    memcpy(zone, candidate, strlen(candidate) + 1);
    return true;
}

bool refresh_due(uint64_t last_attempt, time_t now) {
    if (!system_time::valid(now)) return false;
    const uint64_t epoch = static_cast<uint64_t>(now);
    return last_attempt == 0 || (epoch >= last_attempt && epoch - last_attempt >= REFRESH_SECONDS);
}

}  // namespace hub_local_time
