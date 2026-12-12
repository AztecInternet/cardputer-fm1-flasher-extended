#pragma once

#include <stddef.h>
#include <stdint.h>

namespace backup_metadata {

static constexpr size_t NAME_SIZE = 32;
static constexpr size_t VERSION_SIZE = 16;
static constexpr size_t BASE_SIZE = 72;
static constexpr size_t PATH_SIZE = 88;
static constexpr size_t SHA256_HEX_SIZE = 65;

struct Identity {
    char name[NAME_SIZE] = {};
    char version[VERSION_SIZE] = {};
    bool known = false;
    bool version_known = false;
};

struct DateTime {
    int year = 0;
    int month = 0;
    int day = 0;
    int hour = 0;
    int minute = 0;
    bool available = false;
};

struct NamingRequest {
    Identity identity;
    DateTime date_time;
};

struct Paths {
    char base[BASE_SIZE] = {};
    char binary[PATH_SIZE] = {};
    char metadata[PATH_SIZE] = {};
    uint16_t sequence = 0;
};

using Exists = bool (*)(void *context, const char *path);

struct Record {
    Identity identity;
    const char *raw_firmware_identity = nullptr;
    const char *identification_source = nullptr;
    const char *identification_limitation = nullptr;
    DateTime date_time;
    const char *device = nullptr;
    const char *reason = nullptr;
    uint32_t flash_size = 0;
    uint32_t crc32 = 0;
    const char *sha256 = nullptr;
    const char *ninja_version = nullptr;
    uint16_t chip_key = 0;
    uint32_t flash_id = 0;
    const char *loader = nullptr;
    uint8_t cpu_mhz = 0;
    uint32_t retries = 0;
    bool has_unique_id = false;
    uint8_t unique_id[8] = {};
};

enum Completion : uint8_t {
    COMPLETION_FAILED = 0,
    COMPLETION_VERIFIED_WITHOUT_METADATA,
    COMPLETION_VERIFIED_WITH_METADATA,
};

bool valid_date_time(const DateTime &value);
void sanitise_component(const char *input, const char *fallback, char *output, size_t output_size);
bool generate_paths(const NamingRequest &request, Exists exists, void *context, Paths *paths);
bool format_record(const Record &record, char *output, size_t output_size);
Completion completion(bool binary_verified, bool metadata_written);

}  // namespace backup_metadata