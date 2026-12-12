#include "backup_metadata.h"

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

namespace {
int passed;
int failed;
#define CHECK(value) do { if (!(value)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #value); return false; } } while (0)

struct Existing {
    std::vector<std::string> paths;
    static bool contains(void *context, const char *path) {
        const Existing &self = *static_cast<Existing *>(context);
        for (const auto &value : self.paths) if (value == path) return true;
        return false;
    }
};

backup_metadata::NamingRequest request(const char *name, const char *version, bool timestamp = true) {
    backup_metadata::NamingRequest value;
    value.identity.known = name != nullptr;
    value.identity.version_known = version != nullptr;
    if (name) snprintf(value.identity.name, sizeof value.identity.name, "%s", name);
    if (version) snprintf(value.identity.version, sizeof value.identity.version, "%s", version);
    value.date_time = {2026, 12, 11, 8, 20, timestamp};
    return value;
}

bool known_unknown_and_timestamp_names() {
    Existing existing;
    backup_metadata::Paths paths;
    CHECK(backup_metadata::generate_paths(request("Shrub", "1.27"), Existing::contains, &existing, &paths));
    CHECK(strcmp(paths.binary, "/fm1/Shrub-1.27-2026-12-11-0820.bin") == 0);
    CHECK(strcmp(paths.metadata, "/fm1/Shrub-1.27-2026-12-11-0820.txt") == 0);
    CHECK(backup_metadata::generate_paths(request("JamesOS", nullptr), Existing::contains, &existing, &paths));
    CHECK(strstr(paths.binary, "/fm1/JamesOS-2026-") == paths.binary);
    CHECK(backup_metadata::generate_paths(request(nullptr, nullptr), Existing::contains, &existing, &paths));
    CHECK(strstr(paths.binary, "/fm1/Unknown-FM1-2026-") == paths.binary);
    return true;
}

bool sanitises_fat32_names_and_handles_identity_failure() {
    Existing existing;
    backup_metadata::Paths paths;
    CHECK(backup_metadata::generate_paths(request(" Bad:/Name*? ", " v1|2<3> "), Existing::contains, &existing, &paths));
    CHECK(strstr(paths.binary, "Bad-Name-v1-2-3-") != nullptr);
    CHECK(strpbrk(paths.binary, ":*?\"<>|") == nullptr);
    CHECK(backup_metadata::generate_paths(request("CON", nullptr), Existing::contains, &existing, &paths));
    CHECK(strstr(paths.binary, "/fm1/_CON-") == paths.binary);
    CHECK(backup_metadata::generate_paths(request(nullptr, nullptr, false), Existing::contains, &existing, &paths));
    CHECK(strcmp(paths.binary, "/fm1/Unknown-FM1-0001.bin") == 0);
    return true;
}

bool unavailable_time_and_duplicates_use_sequences() {
    Existing existing{{"/fm1/Shrub-1.27-0001.bin", "/fm1/Shrub-1.27-0002.txt"}};
    backup_metadata::Paths paths;
    CHECK(backup_metadata::generate_paths(request("Shrub", "1.27", false), Existing::contains, &existing, &paths));
    CHECK(strcmp(paths.binary, "/fm1/Shrub-1.27-0003.bin") == 0);
    existing.paths.push_back("/fm1/Shrub-1.27-2026-12-11-0820.bin");
    CHECK(backup_metadata::generate_paths(request("Shrub", "1.27"), Existing::contains, &existing, &paths));
    CHECK(strcmp(paths.binary, "/fm1/Shrub-1.27-2026-12-11-0820-0001.bin") == 0);
    CHECK(strcmp(paths.metadata, "/fm1/Shrub-1.27-2026-12-11-0820-0001.txt") == 0);
    return true;
}

bool rejects_unset_or_impossible_clock_values() {
    backup_metadata::DateTime unset{2000, 1, 1, 0, 0, true};
    backup_metadata::DateTime impossible{2026, 2, 30, 8, 20, true};
    backup_metadata::DateTime leap{2028, 2, 29, 8, 20, true};
    CHECK(!backup_metadata::valid_date_time(unset));
    CHECK(!backup_metadata::valid_date_time(impossible));
    CHECK(backup_metadata::valid_date_time(leap));
    return true;
}

bool metadata_is_truthful_and_preserves_technical_evidence() {
    backup_metadata::Record record;
    record.identity = request("Felucca", "1.8.2").identity;
    record.raw_firmware_identity = "FM-1_918";
    record.identification_source = "Verified installation record and installed device identity";
    record.identification_limitation = "None";
    record.date_time = request("Felucca", "1.8.2").date_time;
    record.device = "M-VAVE FM-1";
    record.reason = "Before Guided Rescue";
    record.flash_size = 1048576;
    record.crc32 = 0x89ABCDEF;
    record.sha256 = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    record.ninja_version = "8.6.3-r10";
    record.chip_key = 0x1234;
    record.flash_id = 0x856014;
    record.loader = "1.2.3";
    record.cpu_mhz = 160;
    char text[1536];
    CHECK(backup_metadata::format_record(record, text, sizeof text));
    CHECK(strstr(text, "Firmware: Felucca\nVersion: 1.8.2") != nullptr);
    CHECK(strstr(text, "Firmware identity: FM-1_918") != nullptr);
    CHECK(strstr(text, "Identification source: Verified installation record") != nullptr);
    CHECK(strstr(text, "Date: 11 December 2026\nTime: 08:20 UTC") != nullptr);
    CHECK(strstr(text, "Backup verification: PASSED") != nullptr);
    CHECK(strstr(text, "CRC32: 89ABCDEF") != nullptr);
    CHECK(strstr(text, "SHA-256: 0123456789abcdef") != nullptr);
    CHECK(strstr(text, "Flash ID: 856014") != nullptr);
    record.identity = {};
    record.raw_firmware_identity = nullptr;
    record.identification_source = nullptr;
    record.identification_limitation = nullptr;
    record.date_time = {};
    CHECK(backup_metadata::format_record(record, text, sizeof text));
    CHECK(strstr(text, "Firmware: Unavailable\nVersion: Unavailable") != nullptr);
    CHECK(strstr(text, "Date: Unavailable\nTime: Unavailable") != nullptr);
    CHECK(!backup_metadata::format_record(record, text, 32));
    return true;
}

bool metadata_failure_does_not_misrepresent_binary_validity() {
    CHECK(backup_metadata::completion(false, false) == backup_metadata::COMPLETION_FAILED);
    CHECK(backup_metadata::completion(true, false) ==
          backup_metadata::COMPLETION_VERIFIED_WITHOUT_METADATA);
    CHECK(backup_metadata::completion(true, true) ==
          backup_metadata::COMPLETION_VERIFIED_WITH_METADATA);
    return true;
}

bool legacy_backup_names_do_not_block_new_names() {
    Existing existing{{"/fm1/backup-001.bin", "/fm1/backup-001.txt"}};
    backup_metadata::Paths paths;
    CHECK(backup_metadata::generate_paths(request(nullptr, nullptr, false), Existing::contains, &existing, &paths));
    CHECK(strcmp(paths.binary, "/fm1/Unknown-FM1-0001.bin") == 0);
    return true;
}

void run(const char *name, bool (*test)()) {
    if (test()) { ++passed; printf("PASS %s\n", name); }
    else ++failed;
}
}  // namespace

int main() {
    run("known unknown and timestamp names", known_unknown_and_timestamp_names);
    run("FAT32 sanitising and identity failure", sanitises_fat32_names_and_handles_identity_failure);
    run("unavailable time and duplicate sequences", unavailable_time_and_duplicates_use_sequences);
    run("clock validation", rejects_unset_or_impossible_clock_values);
    run("metadata accuracy", metadata_is_truthful_and_preserves_technical_evidence);
    run("metadata write failure policy", metadata_failure_does_not_misrepresent_binary_validity);
    run("legacy backup compatibility", legacy_backup_names_do_not_block_new_names);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}