#include "installation_log.h"

#include <stdio.h>
#include <string.h>

namespace {

int passed;
int failed;

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); return false; } } while (0)

struct MemoryStorage : installation_log::Storage {
    bool fail_create = false;
    int fail_append_after = -1;
    int appends = 0;
    char created_path[installation_log::MAX_PATH] = {};
    char content[4096] = {};

    bool create(const char *path, const char *text) override {
        if (fail_create) return false;
        snprintf(created_path, sizeof created_path, "%s", path ? path : "");
        snprintf(content, sizeof content, "%s", text ? text : "");
        return true;
    }

    bool append(const char *, const char *text) override {
        if (fail_append_after >= 0 && appends >= fail_append_after) return false;
        ++appends;
        const size_t used = strlen(content);
        if (!text || strlen(text) >= sizeof content - used) return false;
        snprintf(content + used, sizeof content - used, "%s", text);
        return true;
    }
};

installation_log::Metadata metadata() {
    installation_log::Metadata value;
    value.application_version = "0.2.0";
    value.source = installation_log::SOURCE_FIRMWARE_HUB;
    value.firmware_filename = "choralroot.fwsc";
    value.battery = {true, 73, true, true};
    return value;
}

bool human_readable_format_and_elapsed_time() {
    MemoryStorage storage;
    installation_log::Recorder recorder;
    CHECK(recorder.begin(&storage, "/fm1/install-logs/install-000000123.log",
                         123, 1000, metadata()));
    recorder.line(1250, "Package validation", "PREPARED CANDIDATE");
    recorder.queue(1400, "USB device disconnected");
    recorder.queue(1500, "USB device reconnected");
    recorder.finish(2500, "Installation verified");
    CHECK(strstr(storage.content, "Attempt ID: 000000123") != nullptr);
    CHECK(strstr(storage.content, "Application version: 0.2.0") != nullptr);
    CHECK(strstr(storage.content, "Installation source: Firmware Hub") != nullptr);
    CHECK(strstr(storage.content, "Initial Cardputer battery: 73% (charging)") != nullptr);
    CHECK(strstr(storage.content, "[+000000250ms] Package validation: PREPARED CANDIDATE") != nullptr);
    CHECK(strstr(storage.content, "USB device disconnected") != nullptr);
    CHECK(strstr(storage.content, "Final outcome: Installation verified") != nullptr);
    CHECK(strstr(storage.content, "Total elapsed installation time: 1500ms") != nullptr);
    return true;
}

bool filenames_and_identifiers_are_unique_and_strict() {
    char first[installation_log::MAX_FILENAME];
    char second[installation_log::MAX_FILENAME];
    CHECK(installation_log::format_filename(9, first, sizeof first));
    CHECK(installation_log::format_filename(10, second, sizeof second));
    CHECK(strcmp(first, "install-000000009.log") == 0);
    CHECK(strcmp(first, second) != 0);
    uint32_t parsed = 0;
    CHECK(installation_log::parse_filename(second, &parsed) && parsed == 10);
    CHECK(!installation_log::parse_filename("install-10.txt", &parsed));
    CHECK(!installation_log::parse_filename("other-000000010.log", &parsed));
    const uint32_t existing[] = {4, 19, 8, 19};
    CHECK(installation_log::next_identifier(existing, 4) == 20);
    return true;
}

bool retention_keeps_only_newest_bounded_identifiers() {
    uint32_t existing[25];
    for (uint32_t i = 0; i < 25; ++i) existing[i] = i + 1;
    uint32_t newest[installation_log::RETAINED_ATTEMPTS] = {};
    size_t count = 0;
    installation_log::select_newest(existing, 25, newest,
                                    installation_log::RETAINED_ATTEMPTS, &count);
    CHECK(count == installation_log::RETAINED_ATTEMPTS);
    CHECK(newest[0] == 25 && newest[count - 1] == 6);
    CHECK(installation_log::retain_identifier(25, newest, count));
    CHECK(installation_log::retain_identifier(6, newest, count));
    CHECK(!installation_log::retain_identifier(5, newest, count));
    return true;
}

bool missing_metadata_is_explicit_and_not_invented() {
    MemoryStorage storage;
    installation_log::Recorder recorder;
    installation_log::Metadata missing;
    CHECK(recorder.begin(&storage, "/logs/install-000000001.log", 1, 0, missing));
    recorder.finish(1, "blocked");
    CHECK(strstr(storage.content, "Application version: not available") != nullptr);
    CHECK(strstr(storage.content, "Firmware filename: not available") != nullptr);
    CHECK(strstr(storage.content, "Initial Cardputer battery: unknown") != nullptr);
    CHECK(strstr(storage.content, "no reliable wall clock available") != nullptr);
    CHECK(strstr(storage.content, "1970") == nullptr);
    return true;
}

bool storage_failures_are_nonfatal_and_bounded() {
    MemoryStorage create_failure;
    create_failure.fail_create = true;
    installation_log::Recorder first;
    CHECK(!first.begin(&create_failure, "/logs/install-000000001.log", 1, 0, metadata()));
    CHECK(first.storage_failed());
    first.queue(1, "ignored safely");
    first.finish(2, "installation remains independent");

    MemoryStorage append_failure;
    append_failure.fail_append_after = 1;
    installation_log::Recorder second;
    CHECK(second.begin(&append_failure, "/logs/install-000000002.log", 2, 0, metadata()));
    second.line(1, "One", "written");
    second.line(2, "Two", "fails without throwing");
    CHECK(second.storage_failed());
    second.finish(3, "installation remains independent");
    CHECK(!second.active());
    return true;
}

void run(const char *name, bool (*test)()) {
    if (test()) { ++passed; printf("PASS %s\n", name); }
    else { ++failed; printf("FAIL %s\n", name); }
}

}  // namespace

int main() {
    run("human-readable format and elapsed time", human_readable_format_and_elapsed_time);
    run("filenames and identifiers are unique and strict", filenames_and_identifiers_are_unique_and_strict);
    run("retention keeps only newest bounded identifiers", retention_keeps_only_newest_bounded_identifiers);
    run("missing metadata is explicit and not invented", missing_metadata_is_explicit_and_not_invented);
    run("storage failures are nonfatal and bounded", storage_failures_are_nonfatal_and_bounded);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}