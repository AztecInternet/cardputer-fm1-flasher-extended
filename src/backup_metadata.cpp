#include "backup_metadata.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

namespace backup_metadata {
namespace {

bool leap_year(int year) {
    return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
}

int days_in_month(int year, int month) {
    static const uint8_t days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) return 0;
    return month == 2 && leap_year(year) ? 29 : days[month - 1];
}

const char *month_name(int month) {
    static const char *const names[] = {
        "January", "February", "March", "April", "May", "June",
        "July", "August", "September", "October", "November", "December",
    };
    return month >= 1 && month <= 12 ? names[month - 1] : "Unavailable";
}

bool append(char *output, size_t output_size, size_t *used, const char *format, ...) {
    if (!output || !output_size || !used || *used >= output_size) return false;
    va_list args;
    va_start(args, format);
    const int written = vsnprintf(output + *used, output_size - *used, format, args);
    va_end(args);
    if (written < 0 || static_cast<size_t>(written) >= output_size - *used) return false;
    *used += static_cast<size_t>(written);
    return true;
}

bool paths_available(const Paths &paths, Exists exists, void *context) {
    return !exists || (!exists(context, paths.binary) && !exists(context, paths.metadata));
}

bool reserved_fat_name(const char *value) {
    if (!value || !value[0]) return false;
    char stem[9] = {};
    size_t length = 0;
    while (value[length] && value[length] != '.' && length + 1 < sizeof stem) {
        stem[length] = value[length];
        ++length;
    }
    if (!strcasecmp(stem, "CON") || !strcasecmp(stem, "PRN") ||
        !strcasecmp(stem, "AUX") || !strcasecmp(stem, "NUL")) return true;
    return length == 4 && (!strncasecmp(stem, "COM", 3) || !strncasecmp(stem, "LPT", 3)) &&
           stem[3] >= '1' && stem[3] <= '9';
}

bool set_paths(const char *stem, uint16_t suffix, Paths *paths) {
    if (!stem || !paths) return false;
    const int base_written = suffix
        ? snprintf(paths->base, sizeof paths->base, "%s-%04u", stem, static_cast<unsigned>(suffix))
        : snprintf(paths->base, sizeof paths->base, "%s", stem);
    if (base_written <= 0 || static_cast<size_t>(base_written) >= sizeof paths->base) return false;
    const int binary_written = snprintf(paths->binary, sizeof paths->binary, "/fm1/%s.bin", paths->base);
    const int metadata_written = snprintf(paths->metadata, sizeof paths->metadata, "/fm1/%s.txt", paths->base);
    if (binary_written <= 0 || static_cast<size_t>(binary_written) >= sizeof paths->binary ||
        metadata_written <= 0 || static_cast<size_t>(metadata_written) >= sizeof paths->metadata) return false;
    paths->sequence = suffix;
    return true;
}

}  // namespace

bool valid_date_time(const DateTime &value) {
    if (!value.available || value.year < 2024 || value.year > 2099 ||
        value.month < 1 || value.month > 12 || value.day < 1 ||
        value.day > days_in_month(value.year, value.month) ||
        value.hour < 0 || value.hour > 23 || value.minute < 0 || value.minute > 59) return false;
    return true;
}

void sanitise_component(const char *input, const char *fallback, char *output, size_t output_size) {
    if (!output || !output_size) return;
    output[0] = 0;
    const char *source = input && input[0] ? input : fallback;
    if (!source) return;
    size_t used = 0;
    bool separator = false;
    for (const unsigned char *p = reinterpret_cast<const unsigned char *>(source); *p && used + 1 < output_size; ++p) {
        if (isalnum(*p) || *p == '.' || *p == '_' || *p == '-') {
            output[used++] = static_cast<char>(*p);
            separator = false;
        } else if (!separator && used && used + 1 < output_size) {
            output[used++] = '-';
            separator = true;
        }
    }
    while (used && (output[used - 1] == '-' || output[used - 1] == '.' || output[used - 1] == ' ')) --used;
    output[used] = 0;
    if (!used && fallback && fallback != source) sanitise_component(fallback, nullptr, output, output_size);
    if (reserved_fat_name(output) && strlen(output) + 1 < output_size) {
        memmove(output + 1, output, strlen(output) + 1);
        output[0] = '_';
    }
}

bool generate_paths(const NamingRequest &request, Exists exists, void *context, Paths *paths) {
    if (!paths) return false;
    *paths = Paths{};
    char firmware[NAME_SIZE];
    char version[VERSION_SIZE];
    sanitise_component(request.identity.known ? request.identity.name : nullptr,
                       "Unknown-FM1", firmware, sizeof firmware);
    sanitise_component(request.identity.known && request.identity.version_known
                           ? request.identity.version : nullptr,
                       "", version, sizeof version);
    char identity[BASE_SIZE];
    if (version[0]) snprintf(identity, sizeof identity, "%s-%s", firmware, version);
    else snprintf(identity, sizeof identity, "%s", firmware);

    if (valid_date_time(request.date_time)) {
        char stem[BASE_SIZE];
        const int written = snprintf(stem, sizeof stem, "%s-%04d-%02d-%02d-%02d%02d", identity,
                                     request.date_time.year, request.date_time.month,
                                     request.date_time.day, request.date_time.hour,
                                     request.date_time.minute);
        if (written <= 0 || static_cast<size_t>(written) >= sizeof stem) return false;
        if (!set_paths(stem, 0, paths)) return false;
        if (paths_available(*paths, exists, context)) return true;
        for (uint16_t suffix = 1; suffix <= 9999; ++suffix) {
            if (!set_paths(stem, suffix, paths)) return false;
            if (paths_available(*paths, exists, context)) return true;
        }
        return false;
    }

    for (uint16_t sequence = 1; sequence <= 9999; ++sequence) {
        if (!set_paths(identity, sequence, paths)) return false;
        if (paths_available(*paths, exists, context)) return true;
    }
    return false;
}

bool format_record(const Record &record, char *output, size_t output_size) {
    if (!output || !output_size) return false;
    output[0] = 0;
    size_t used = 0;
    const bool timestamp = valid_date_time(record.date_time);
    const char *firmware = record.identity.known && record.identity.name[0]
                               ? record.identity.name : "Unavailable";
    const char *version = record.identity.known && record.identity.version_known && record.identity.version[0]
                              ? record.identity.version : "Unavailable";
    if (!append(output, output_size, &used, "FM-1 Ninja - Firmware Backup\n\n") ||
        !append(output, output_size, &used, "Firmware: %s\nVersion: %s\n", firmware, version) ||
        !append(output, output_size, &used, "Firmware identity: %s\nIdentification source: %s\nIdentification limitation: %s\n",
                record.raw_firmware_identity && record.raw_firmware_identity[0]
                    ? record.raw_firmware_identity : "Unavailable",
                record.identification_source && record.identification_source[0]
                    ? record.identification_source : "Unavailable",
                record.identification_limitation && record.identification_limitation[0]
                    ? record.identification_limitation : "None recorded")) return false;
    if (timestamp) {
        if (!append(output, output_size, &used, "Date: %d %s %04d\nTime: %02d:%02d UTC\n",
                    record.date_time.day, month_name(record.date_time.month), record.date_time.year,
                    record.date_time.hour, record.date_time.minute)) return false;
    } else if (!append(output, output_size, &used, "Date: Unavailable\nTime: Unavailable\n")) {
        return false;
    }
    if (!append(output, output_size, &used, "Device: %s\nBackup type: Full flash\nFlash size: %lu bytes\n",
                record.device ? record.device : "Unavailable", static_cast<unsigned long>(record.flash_size)) ||
        !append(output, output_size, &used, "Reason: %s\nBackup verification: PASSED\nCRC32: %08lX\nSHA-256: %s\nNinja version: %s\n",
                record.reason ? record.reason : "Unavailable",
                static_cast<unsigned long>(record.crc32),
                record.sha256 && record.sha256[0] ? record.sha256 : "Unavailable",
                record.ninja_version ? record.ninja_version : "Unavailable") ||
        !append(output, output_size, &used, "\nTechnical details\nChip key: %04X\nFlash ID: %06lX\nLoader: %s\nCPU: %u MHz\nRetries: %lu\n",
                static_cast<unsigned>(record.chip_key), static_cast<unsigned long>(record.flash_id),
                record.loader ? record.loader : "Unavailable", static_cast<unsigned>(record.cpu_mhz),
                static_cast<unsigned long>(record.retries))) return false;
    if (record.has_unique_id) {
        if (!append(output, output_size, &used, "Unit ID: ")) return false;
        for (uint8_t byte : record.unique_id) {
            if (!append(output, output_size, &used, "%02x", static_cast<unsigned>(byte))) return false;
        }
        if (!append(output, output_size, &used, "\n")) return false;
    } else if (!append(output, output_size, &used, "Unit ID: Unavailable\n")) {
        return false;
    }
    return true;
}

Completion completion(bool binary_verified, bool metadata_written) {
    if (!binary_verified) return COMPLETION_FAILED;
    return metadata_written ? COMPLETION_VERIFIED_WITH_METADATA
                            : COMPLETION_VERIFIED_WITHOUT_METADATA;
}

}  // namespace backup_metadata