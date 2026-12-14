#include "hub_catalog.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include <limits>

namespace hub_catalog {
namespace {

void set_error(char *error, size_t size, const char *message) {
    if (error && size) snprintf(error, size, "%s", message ? message : "Catalogue error");
}

const char *trim(const char *line) {
    while (line && (*line == ' ' || *line == '\t')) ++line;
    return line ? line : "";
}

bool line_key(const char *line, const char *key, const char **value) {
    const char *p = trim(line);
    if (*p++ != '"') return false;
    const size_t length = strlen(key);
    if (strncmp(p, key, length) != 0 || p[length] != '"') return false;
    p += length + 1;
    while (*p == ' ' || *p == '\t') ++p;
    if (*p++ != ':') return false;
    while (*p == ' ' || *p == '\t') ++p;
    if (value) *value = p;
    return true;
}

enum StringResult : uint8_t { STRING_MISSING, STRING_NULL, STRING_OK, STRING_TOO_LONG, STRING_BAD };

StringResult json_string(const char *line, const char *key, char *output, size_t capacity,
                         bool display_ascii = false, bool truncate = false) {
    const char *p = nullptr;
    if (!line_key(line, key, &p)) return STRING_MISSING;
    if (strncmp(p, "null", 4) == 0) {
        if (output && capacity) output[0] = 0;
        return STRING_NULL;
    }
    if (*p++ != '"') return STRING_BAD;
    size_t used = 0;
    bool overflow = false;
    while (*p && *p != '"') {
        unsigned char c = static_cast<unsigned char>(*p++);
        if (c == '\\') {
            if (!*p) return STRING_BAD;
            c = static_cast<unsigned char>(*p++);
            if (c == 'u') {
                unsigned value = 0;
                for (int i = 0; i < 4; ++i) {
                    const unsigned char h = static_cast<unsigned char>(*p++);
                    if (!isxdigit(h)) return STRING_BAD;
                    value = value * 16 + (isdigit(h) ? h - '0' : tolower(h) - 'a' + 10);
                }
                if (display_ascii) {
                    if (value == 0x2013 || value == 0x2014) c = '-';
                    else if (value == 0x2018 || value == 0x2019) c = '\'';
                    else if (value == 0x201C || value == 0x201D) c = '"';
                    else if (value == 0x00FC || value == 0x00FB) c = 'u';
                    else if (value == 0x00E9 || value == 0x00E8) c = 'e';
                    else c = value >= 32 && value < 127 ? static_cast<unsigned char>(value) : ' ';
                } else if (value < 128) {
                    c = static_cast<unsigned char>(value);
                } else {
                    return STRING_BAD;
                }
            } else if (c == 'n' || c == 'r' || c == 't') {
                c = ' ';
            } else if (c != '"' && c != '\\' && c != '/') {
                return STRING_BAD;
            }
        }
        if (display_ascii && (c < 32 || c >= 127)) c = ' ';
        if (output && capacity && used + 1 < capacity) output[used++] = static_cast<char>(c);
        else overflow = true;
    }
    if (*p != '"') return STRING_BAD;
    if (output && capacity) output[used] = 0;
    return overflow && !truncate ? STRING_TOO_LONG : STRING_OK;
}

enum NumberResult : uint8_t { NUMBER_MISSING, NUMBER_NULL, NUMBER_OK, NUMBER_BAD };

NumberResult json_u32(const char *line, const char *key, uint32_t *output) {
    const char *p = nullptr;
    if (!line_key(line, key, &p)) return NUMBER_MISSING;
    if (strncmp(p, "null", 4) == 0) return NUMBER_NULL;
    if (!isdigit(static_cast<unsigned char>(*p))) return NUMBER_BAD;
    uint32_t value = 0;
    do {
        const uint32_t digit = static_cast<uint32_t>(*p++ - '0');
        if (value > (std::numeric_limits<uint32_t>::max() - digit) / 10) return NUMBER_BAD;
        value = value * 10 + digit;
    } while (isdigit(static_cast<unsigned char>(*p)));
    while (*p == ' ' || *p == '\t') ++p;
    if (*p && *p != ',') return NUMBER_BAD;
    if (output) *output = value;
    return NUMBER_OK;
}

int braces_delta(const char *line) {
    int delta = 0;
    bool quoted = false;
    bool escaped = false;
    for (const char *p = line; p && *p; ++p) {
        if (quoted) {
            if (escaped) escaped = false;
            else if (*p == '\\') escaped = true;
            else if (*p == '"') quoted = false;
        } else if (*p == '"') {
            quoted = true;
        } else if (*p == '{') {
            ++delta;
        } else if (*p == '}') {
            --delta;
        }
    }
    return delta;
}

bool array_item(const char *line, char *output, size_t capacity) {
    const char *p = trim(line);
    if (*p != '"') return false;
    char synthetic[256];
    if (strlen(p) + 6 >= sizeof synthetic) return false;
    snprintf(synthetic, sizeof synthetic, "\"x\": %s", p);
    return json_string(synthetic, "x", output, capacity) == STRING_OK;
}

bool leap(int year) {
    return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
}

bool valid_date(int year, int month, int day) {
    static const uint8_t DAYS[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (year < 1970 || year > 2105 || month < 1 || month > 12 || day < 1) return false;
    const int maximum = DAYS[month - 1] + (month == 2 && leap(year) ? 1 : 0);
    return day <= maximum;
}

uint32_t days_from_1970(int year, int month, int day) {
    uint32_t days = 0;
    for (int y = 1970; y < year; ++y) days += leap(y) ? 366 : 365;
    static const uint16_t BEFORE[] = {0, 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
    days += BEFORE[month] + (month > 2 && leap(year) ? 1 : 0) + static_cast<uint32_t>(day - 1);
    return days;
}

}  // namespace

bool parse_asset_id(const char *value, uint64_t *asset_id) {
    if (!value || !isdigit(static_cast<unsigned char>(*value))) return false;
    uint64_t result = 0;
    do {
        const uint64_t digit = static_cast<uint64_t>(*value++ - '0');
        if (result > (std::numeric_limits<uint64_t>::max() - digit) / 10) return false;
        result = result * 10 + digit;
    } while (isdigit(static_cast<unsigned char>(*value)));
    if (*value && *value != ' ') return false;
    if (asset_id) *asset_id = result;
    return true;
}

bool parse_added_date(const char *value, uint16_t *days) {
    int year = 0, month = 0, day = 0;
    char tail = 0;
    if (!value || sscanf(value, "%4d-%2d-%2d%c", &year, &month, &day, &tail) != 3 ||
        !valid_date(year, month, day)) return false;
    const uint32_t result = days_from_1970(year, month, day);
    if (result > std::numeric_limits<uint16_t>::max()) return false;
    if (days) *days = static_cast<uint16_t>(result);
    return true;
}

bool parse_published_time(const char *value, uint32_t *utc_seconds) {
    int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
    char tail = 0;
    if (!value || sscanf(value, "%4d-%2d-%2dT%2d:%2d:%2dZ%c",
                         &year, &month, &day, &hour, &minute, &second, &tail) != 6 ||
        !valid_date(year, month, day) || hour > 23 || minute > 59 || second > 59) return false;
    const uint64_t result = static_cast<uint64_t>(days_from_1970(year, month, day)) * 86400u +
                            static_cast<uint32_t>(hour * 3600 + minute * 60 + second);
    if (result > std::numeric_limits<uint32_t>::max()) return false;
    if (utc_seconds) *utc_seconds = static_cast<uint32_t>(result);
    return true;
}

bool canonical_release(const char *repo, const char *tag, const char *release) {
    if (!repo || !repo[0] || !tag || !tag[0] || !release) return false;
    char expected[193];
    const int length = snprintf(expected, sizeof expected, "https://github.com/%s/releases/tag/%s", repo, tag);
    return length > 0 && static_cast<size_t>(length) < sizeof expected && strcmp(expected, release) == 0;
}

bool github_release_asset_filename(const char *repo, const char *url,
                                   char *filename, size_t filename_size) {
    if (!repo || !repo[0] || !url || !filename || !filename_size || strlen(repo) > 96) return false;
    filename[0] = 0;
    static constexpr const char *PREFIX = "https://github.com/";
    if (strncmp(url, PREFIX, strlen(PREFIX)) != 0) return false;
    const char *path = url + strlen(PREFIX);
    const char *release = strstr(path, "/releases/download/");
    if (!release || release == path) return false;
    const size_t repo_length = static_cast<size_t>(release - path);
    if (repo_length != strlen(repo)) return false;
    for (size_t i = 0; i < repo_length; ++i)
        if (tolower(static_cast<unsigned char>(path[i])) !=
            tolower(static_cast<unsigned char>(repo[i]))) return false;
    const char *tag = release + strlen("/releases/download/");
    const char *base = strchr(tag, '/');
    if (!base || base == tag || !base[1] || strchr(base + 1, '/') ||
        strchr(tag, '?') || strchr(tag, '#') || strchr(tag, '%') ||
        strchr(tag, '@') || strchr(tag, '\\') || strstr(tag, "..")) return false;
    ++base;
    const size_t length = strlen(base);
    if (length + 1 > filename_size || length < 5 ||
        strcasecmp(base + length - 5, ".fwsc") != 0) return false;
    for (const unsigned char *p = reinterpret_cast<const unsigned char *>(base); *p; ++p)
        if (*p < 0x21 || *p == 0x7F || *p == ':' || *p == '/') return false;
    snprintf(filename, filename_size, "%s", base);
    return true;
}

bool valid_sha256(const char *value) {
    if (!value || strlen(value) != 64) return false;
    for (const char *p = value; *p; ++p)
        if (!isxdigit(static_cast<unsigned char>(*p))) return false;
    return true;
}

size_t stored_string_bytes(const ParsedEntry &entry) {
    size_t bytes = entry.repo[0] ? strlen(entry.repo) + 1 : 0;
    bytes += entry.tag[0] ? strlen(entry.tag) + 1 : 0;
    bytes += entry.release[0] && !(entry.record.metadata.flags & META_RELEASE_DERIVED)
                 ? strlen(entry.release) + 1 : 0;
    bytes += entry.asset_pkg[0] ? strlen(entry.asset_pkg) + 1 : 0;
    return bytes;
}

bool assign_string_offsets(ParsedEntry *entry, uint16_t base_offset, uint16_t *end_offset) {
    if (!entry) return false;
    uint32_t next = base_offset;
    auto assign = [&](const char *text, uint16_t *offset) {
        *offset = NO_STRING;
        if (!text || !text[0]) return true;
        const size_t bytes = strlen(text) + 1;
        if (next + bytes > NO_STRING) return false;
        *offset = static_cast<uint16_t>(next);
        next += bytes;
        return true;
    };
    HubMetadata &metadata = entry->record.metadata;
    uint16_t repo_offset = NO_STRING;
    uint16_t tag_offset = NO_STRING;
    uint16_t release_offset = NO_STRING;
    uint16_t asset_pkg_offset = NO_STRING;
    if (!assign(entry->repo, &repo_offset) ||
        !assign(entry->tag, &tag_offset) ||
        !assign((metadata.flags & META_RELEASE_DERIVED) ? "" : entry->release,
                &release_offset) ||
        !assign(entry->asset_pkg, &asset_pkg_offset)) return false;
    metadata.repo_offset = repo_offset;
    metadata.tag_offset = tag_offset;
    metadata.release_offset = release_offset;
    metadata.asset_pkg_offset = asset_pkg_offset;
    if (end_offset) *end_offset = static_cast<uint16_t>(next);
    return true;
}

uint32_t hub3_records_end(const Hub3Header &header) {
    return static_cast<uint32_t>(header.header_size) + header.count * header.record_size;
}

bool valid_hub2_header(const Hub2Header &header, uint32_t file_size) {
    if (header.magic != HUB2_MAGIC || header.count == 0 || header.count > MAX_ENTRIES) return false;
    const uint64_t expected = sizeof(Hub2Header) + static_cast<uint64_t>(header.count) * sizeof(HubEntry);
    return expected == file_size;
}

bool valid_hub3_header(const Hub3Header &header, uint32_t file_size) {
    if (header.magic != HUB3_MAGIC || header.version != HUB3_VERSION ||
        header.header_size != sizeof(Hub3Header) || header.record_size != sizeof(HubRecord) ||
        header.capacity != MAX_ENTRIES || header.count == 0 || header.count > MAX_ENTRIES ||
        header.state != HUB3_COMPLETE) return false;
    const uint64_t expected = static_cast<uint64_t>(hub3_records_end(header)) + header.strings_size;
    return expected == file_size && header.strings_size < NO_STRING;
}

bool valid_hub3_record(const HubRecord &record, uint32_t strings_size) {
    if (!valid_sha256(record.entry.sha256) || !record.entry.pkg[0] || !record.entry.name[0] ||
        record.entry.size == 0) return false;
    const HubMetadata &metadata = record.metadata;
    auto offset_valid = [&](uint16_t offset, uint16_t flag) {
        const bool present = (metadata.flags & flag) != 0;
        if (!present) return offset == NO_STRING;
        return offset == NO_STRING || offset < strings_size;
    };
    if (!offset_valid(metadata.repo_offset, META_REPO_PRESENT) ||
        !offset_valid(metadata.tag_offset, META_TAG_PRESENT) ||
        !offset_valid(metadata.asset_pkg_offset, META_ASSET_PKG_PRESENT)) return false;
    if (!(metadata.flags & META_RELEASE_PRESENT)) {
        if (metadata.release_offset != NO_STRING || (metadata.flags & META_RELEASE_DERIVED)) return false;
    } else if (metadata.flags & META_RELEASE_DERIVED) {
        if (metadata.release_offset != NO_STRING ||
            !(metadata.flags & META_REPO_PRESENT) || !(metadata.flags & META_TAG_PRESENT)) return false;
    } else if (metadata.release_offset == NO_STRING || metadata.release_offset >= strings_size) {
        return false;
    }
    if ((metadata.flags & META_ASSET_VALID) && !(metadata.flags & META_ASSET_PRESENT)) return false;
    return true;
}

void Parser::reset() {
    current_ = ParsedEntry{};
    in_firmwares_ = false;
    done_ = false;
    root_closed_ = false;
    in_entry_ = false;
    malformed_ = false;
    supports_fm1_ = false;
    package_candidate_ = false;
    size_present_ = false;
    field_error_ = false;
    object_depth_ = 0;
    array_field_ = ARRAY_NONE;
}

void Parser::begin_entry() {
    current_ = ParsedEntry{};
    current_.record.metadata.repo_offset = NO_STRING;
    current_.record.metadata.tag_offset = NO_STRING;
    current_.record.metadata.release_offset = NO_STRING;
    current_.record.metadata.asset_pkg_offset = NO_STRING;
    supports_fm1_ = false;
    package_candidate_ = false;
    size_present_ = false;
    field_error_ = false;
    object_depth_ = 1;
    array_field_ = ARRAY_NONE;
    in_entry_ = true;
}

bool Parser::finish_entry(ParsedEntry *entry, char *error, size_t error_size) {
    in_entry_ = false;
    object_depth_ = 0;
    array_field_ = ARRAY_NONE;
    current_.eligible = supports_fm1_ && package_candidate_;
    if (!current_.eligible) return true;
    if (strstr(current_.package_reference, "://")) {
        char filename[sizeof current_.record.entry.pkg];
        const HubMetadata &metadata = current_.record.metadata;
        if (!github_release_asset_filename(current_.repo, current_.package_reference,
                                           filename, sizeof filename) ||
            !(metadata.flags & META_REPO_PRESENT) ||
            !(metadata.flags & META_ASSET_PRESENT) ||
            !(metadata.flags & META_ASSET_VALID) || !metadata.asset_id) {
            current_.eligible = false;
            return true;
        }
        snprintf(current_.record.entry.pkg, sizeof current_.record.entry.pkg, "%s", filename);
    }
    if (field_error_ || !size_present_ || current_.record.entry.size == 0 ||
        !valid_sha256(current_.record.entry.sha256) || !current_.record.entry.name[0]) {
        set_error(error, error_size, "Incomplete or malformed FM-1 catalogue entry");
        malformed_ = true;
        return false;
    }
    if (entry) *entry = current_;
    return true;
}

ConsumeResult Parser::consume_line(const char *line, ParsedEntry *entry,
                                   char *error, size_t error_size) {
    if (entry) *entry = ParsedEntry{};
    if (!line || malformed_) return CONSUME_ERROR;
    const char *p = trim(line);
    if (root_closed_) return CONSUME_DONE;
    if (done_) {
        if (strcmp(p, "}") == 0) {
            root_closed_ = true;
            return CONSUME_DONE;
        }
        return CONSUME_OK;
    }
    if (!in_firmwares_) {
        const char *value = nullptr;
        if (line_key(p, "firmwares", &value) && value && *value == '[') in_firmwares_ = true;
        return CONSUME_OK;
    }
    if (!in_entry_) {
        if (strcmp(p, "{") == 0) {
            begin_entry();
            return CONSUME_OK;
        }
        if (*p == ']') {
            done_ = true;
            return CONSUME_OK;
        }
        return CONSUME_OK;
    }

    if (array_field_ != ARRAY_NONE) {
        if (*p == ']') {
            array_field_ = ARRAY_NONE;
            return CONSUME_OK;
        }
        char value[32];
        if (!array_item(p, value, sizeof value)) {
            field_error_ = true;
            return CONSUME_OK;
        }
        if (array_field_ == ARRAY_KIND && !current_.record.entry.kind[0])
            snprintf(current_.record.entry.kind, sizeof current_.record.entry.kind, "%s", value);
        else if (array_field_ == ARRAY_DEVICES && strcmp(value, "m-vave-fm-1") == 0)
            supports_fm1_ = true;
        return CONSUME_OK;
    }

    if (object_depth_ == 1 && (*p == '}')) {
        if (!finish_entry(entry, error, error_size)) return CONSUME_ERROR;
        return current_.eligible ? CONSUME_ENTRY : CONSUME_OK;
    }

    if (object_depth_ == 1) {
        const char *value = nullptr;
        if (line_key(p, "kind", &value) && value && *value == '[') array_field_ = ARRAY_KIND;
        else if (line_key(p, "devices", &value) && value && *value == '[') array_field_ = ARRAY_DEVICES;
        else {
            auto string_field = [&](const char *key, char *out, size_t capacity,
                                    bool display = false, bool truncate = false) {
                const StringResult result = json_string(p, key, out, capacity, display, truncate);
                if (result == STRING_TOO_LONG || result == STRING_BAD) field_error_ = true;
                return result;
            };
            HubEntry &core = current_.record.entry;
            HubMetadata &metadata = current_.record.metadata;
            string_field("name", core.name, sizeof core.name, true, true);
            string_field("author", core.author, sizeof core.author, true, true);
            string_field("version", core.version, sizeof core.version, true, true);
            const StringResult package_result = json_string(
                p, "pkg", current_.package_reference, sizeof current_.package_reference);
            if (package_result == STRING_OK) {
                package_candidate_ = current_.package_reference[0] != 0;
                if (!strstr(current_.package_reference, "://")) {
                    if (strlen(current_.package_reference) >= sizeof core.pkg) field_error_ = true;
                    else snprintf(core.pkg, sizeof core.pkg, "%s", current_.package_reference);
                }
            } else if (package_result == STRING_TOO_LONG) {
                package_candidate_ = true;
                field_error_ = true;
            } else if (package_result == STRING_BAD) {
                package_candidate_ = true;
                field_error_ = true;
            }
            string_field("sha256", core.sha256, sizeof core.sha256);
            string_field("kind", core.kind, sizeof core.kind, true, true);
            string_field("what", core.what, sizeof core.what, true, true);
            StringResult result = string_field("repo", current_.repo, sizeof current_.repo);
            if (result == STRING_OK) metadata.flags |= META_REPO_PRESENT;
            result = string_field("tag", current_.tag, sizeof current_.tag);
            if (result == STRING_OK) metadata.flags |= META_TAG_PRESENT;
            result = string_field("release", current_.release, sizeof current_.release);
            if (result == STRING_OK) metadata.flags |= META_RELEASE_PRESENT;
            result = string_field("assetPkg", current_.asset_pkg, sizeof current_.asset_pkg);
            if (result == STRING_OK) metadata.flags |= META_ASSET_PKG_PRESENT;

            char date[32];
            result = json_string(p, "added", date, sizeof date);
            if (result == STRING_OK) {
                uint16_t added_days = 0;
                if (parse_added_date(date, &added_days)) {
                    metadata.added_days = added_days;
                    metadata.flags |= META_ADDED_PRESENT;
                } else {
                    field_error_ = true;
                }
            } else if (result == STRING_BAD || result == STRING_TOO_LONG) field_error_ = true;
            result = json_string(p, "published", date, sizeof date);
            if (result == STRING_OK) {
                uint32_t published_utc = 0;
                if (parse_published_time(date, &published_utc)) {
                    metadata.published_utc = published_utc;
                    metadata.flags |= META_PUBLISHED_PRESENT;
                } else {
                    field_error_ = true;
                }
            } else if (result == STRING_BAD || result == STRING_TOO_LONG) field_error_ = true;
            char asset[64];
            result = json_string(p, "asset", asset, sizeof asset);
            if (result == STRING_OK) {
                metadata.flags |= META_ASSET_PRESENT;
                uint64_t asset_id = 0;
                if (parse_asset_id(asset, &asset_id)) {
                    metadata.asset_id = asset_id;
                    metadata.flags |= META_ASSET_VALID;
                } else {
                    field_error_ = true;
                }
            } else if (result == STRING_BAD || result == STRING_TOO_LONG) field_error_ = true;

            uint32_t number = 0;
            NumberResult number_result = json_u32(p, "size", &number);
            if (number_result == NUMBER_OK) {
                core.size = number;
                size_present_ = true;
            } else if (number_result == NUMBER_BAD) field_error_ = true;
            number_result = json_u32(p, "stars", &number);
            if (number_result == NUMBER_OK)
                core.stars = static_cast<uint16_t>(number > 65535 ? 65535 : number);
            else if (number_result == NUMBER_BAD) field_error_ = true;
            number_result = json_u32(p, "installs", &number);
            if (number_result == NUMBER_OK) {
                metadata.installs = number;
                metadata.flags |= META_INSTALLS_PRESENT;
            } else if (number_result == NUMBER_BAD) field_error_ = true;
            number_result = json_u32(p, "installs7", &number);
            if (number_result == NUMBER_OK) {
                metadata.installs7 = number;
                metadata.flags |= META_INSTALLS7_PRESENT;
            } else if (number_result == NUMBER_BAD) field_error_ = true;
            char chip[16];
            result = json_string(p, "chip", chip, sizeof chip);
            if (result == STRING_OK) {
                core.chip = strcmp(chip, "new") == 0 ? CHIP_NEW
                          : strcmp(chip, "any") == 0 ? CHIP_ANY : CHIP_OLD;
            } else if (result == STRING_BAD || result == STRING_TOO_LONG) field_error_ = true;
        }
    }
    const int delta = braces_delta(p);
    if (delta < 0 && static_cast<unsigned>(-delta) > object_depth_) {
        malformed_ = true;
        set_error(error, error_size, "Malformed catalogue object nesting");
        return CONSUME_ERROR;
    }
    object_depth_ = static_cast<uint8_t>(object_depth_ + delta);
    return CONSUME_OK;
}

bool Parser::finish(char *error, size_t error_size) const {
    if (malformed_ || in_entry_ || !in_firmwares_ || !done_ || !root_closed_) {
        set_error(error, error_size, "Catalogue ended before the firmware list completed");
        return false;
    }
    return true;
}

}  // namespace hub_catalog