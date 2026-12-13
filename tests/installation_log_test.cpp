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
    char content[16384] = {};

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
    value.operation_type = "Raw BIN installation";
    value.source = installation_log::SOURCE_FIRMWARE_HUB;
    value.firmware_filename = "choralroot.fwsc";
    value.device_identification = "FM-1; key 980F; flash B36014; ID 0123456789ABCDEF";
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
    CHECK(strstr(storage.content, "Operation ID: 000000123") != nullptr);
    CHECK(strstr(storage.content, "Application version: 0.2.0") != nullptr);
    CHECK(strstr(storage.content, "Operation type: Raw BIN installation") != nullptr);
    CHECK(strstr(storage.content, "Operation source: Firmware Hub") != nullptr);
    CHECK(strstr(storage.content, "Device identification: FM-1; key 980F") != nullptr);
    CHECK(strstr(storage.content, "Initial Cardputer battery: 73% (charging)") != nullptr);
    CHECK(strstr(storage.content, "[+000000250ms] Package validation: PREPARED CANDIDATE") != nullptr);
    CHECK(strstr(storage.content, "USB device disconnected") != nullptr);
    CHECK(strstr(storage.content, "Final outcome: Installation verified") != nullptr);
    CHECK(strstr(storage.content, "Total elapsed operation time: 1500ms") != nullptr);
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

bool operation_events_keep_order_and_complete_diagnostics() {
    MemoryStorage storage;
    installation_log::Recorder recorder;
    CHECK(recorder.begin(&storage, "/logs/install-000000003.log", 3, 100, metadata()));
    static const char DIAGNOSTIC[] =
        "verification failed at protected-boundary-check: "
        "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
        "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
        "-complete-diagnostic-tail";
    recorder.line(110, "Device identification", "FM-1 ID 0123456789ABCDEF");
    recorder.queue(120, DIAGNOSTIC);
    recorder.flush();
    recorder.line(130, "Backup filename", "/fm1/backup/FM1-00000042.bin");
    recorder.line(140, "Expected firmware identity", "FM-1_10003400");
    recorder.line(150, "Received firmware identity", "FM-1_100");
    recorder.line(160, "Verification", "failed");
    recorder.line(170, "Restart command", "failed: device disconnected");
    recorder.finish(180, "recovery failed");
    const char *device = strstr(storage.content, "Device identification:");
    const char *diagnostic = strstr(storage.content, DIAGNOSTIC);
    const char *backup = strstr(storage.content, "Backup filename:");
    const char *expected = strstr(storage.content,
                                  "Expected firmware identity: FM-1_10003400");
    const char *received = strstr(storage.content,
                                  "Received firmware identity: FM-1_100");
    const char *verification = strstr(storage.content, "Verification: failed");
    const char *outcome = strstr(storage.content, "Final outcome: recovery failed");
    CHECK(device && diagnostic && backup && expected && received && verification && outcome);
    CHECK(device < diagnostic && diagnostic < backup && backup < expected && expected < received);
    CHECK(received < verification && verification < outcome);
    return true;
}

bool bounded_queue_reports_overflow_without_reordering_retained_events() {
    MemoryStorage storage;
    installation_log::Recorder recorder;
    CHECK(recorder.begin(&storage, "/logs/install-000000004.log", 4, 0, metadata()));
    char event[32];
    for (uint8_t i = 0; i < installation_log::MAX_PENDING_EVENTS + 3; ++i) {
        snprintf(event, sizeof event, "callback-%02u", static_cast<unsigned>(i));
        recorder.queue(i + 1, event);
    }
    recorder.finish(100, "complete");
    CHECK(strstr(storage.content, "callback-00") != nullptr);
    CHECK(strstr(storage.content, "callback-23") != nullptr);
    CHECK(strstr(storage.content, "callback-24") == nullptr);
    const char *last = strstr(storage.content, "callback-23");
    const char *overflow = strstr(storage.content, "bounded queue was full");
    const char *outcome = strstr(storage.content, "Final outcome: complete");
    CHECK(last && overflow && outcome && last < overflow && overflow < outcome);
    return true;
}

bool representative_installation_batches_drain_without_event_loss() {
    MemoryStorage storage;
    installation_log::Recorder recorder;
    CHECK(recorder.begin(&storage, "/logs/install-000000005.log", 5, 1000, metadata()));

    const char *first_batch[] = {
        "installation stage: Checking connected firmware",
        "USB-MIDI opened application interface",
        "installation stage: Preparing firmware transfer",
        "installation stage: Transferring loader data",
        "significant progress: 0%",
        "significant progress: 10%",
        "significant progress: 20%",
        "significant progress: 30%",
        "significant progress: 40%",
        "significant progress: 50%",
        "significant progress: 60%",
        "significant progress: 70%",
        "significant progress: 80%",
        "significant progress: 90%",
        "significant progress: 100%",
        "USB disconnect requested for OTA stage transition",
        "USB-MIDI closed application interface",
    };
    uint32_t now = 1100;
    for (const char *event : first_batch) {
        recorder.queue(now, event);
        now += 10;
    }
    recorder.flush();

    const char *second_batch[] = {
        "USB device reconnected",
        "installation stage: Transferring firmware data",
        "significant progress: 0%",
        "significant progress: 10%",
        "significant progress: 20%",
        "significant progress: 30%",
        "significant progress: 40%",
        "significant progress: 50%",
        "significant progress: 60%",
        "significant progress: 70%",
        "significant progress: 80%",
        "significant progress: 90%",
        "significant progress: 100%",
        "USB disconnect requested for OTA stage transition",
        "USB-MIDI closed loader interface",
    };
    for (const char *event : second_batch) {
        recorder.queue(now, event);
        now += 10;
    }
    recorder.flush();

    const char *final_batch[] = {
        "USB device reconnected",
        "installation stage: Checking installed firmware",
        "identity query timed out",
        "USB-MIDI I/O failed",
    };
    for (const char *event : final_batch) {
        recorder.queue(now, event);
        now += 10;
    }
    recorder.finish(now, "Installation not verified");

    const char *loader_60 = strstr(storage.content, "significant progress: 60%");
    const char *first_close = strstr(storage.content, "USB-MIDI closed application interface");
    const char *reconnected = strstr(storage.content, "USB device reconnected");
    const char *application_60 = reconnected ? strstr(reconnected, "significant progress: 60%") : nullptr;
    const char *verification = strstr(storage.content, "installation stage: Checking installed firmware");
    const char *timeout = strstr(storage.content, "identity query timed out");
    const char *error = strstr(storage.content, "USB-MIDI I/O failed");
    const char *outcome = strstr(storage.content, "Final outcome: Installation not verified");
    CHECK(loader_60 && first_close && reconnected && application_60 && verification && timeout && error && outcome);
    CHECK(loader_60 < first_close && first_close < reconnected && reconnected < application_60);
    CHECK(application_60 < verification && verification < timeout && timeout < error && error < outcome);
    CHECK(strstr(storage.content, "[+000000100ms] Event: installation stage: Checking connected firmware") != nullptr);
    CHECK(strstr(storage.content, "bounded queue was full") == nullptr);
    return true;
}

bool missing_metadata_is_explicit_and_not_invented() {
    MemoryStorage storage;
    installation_log::Recorder recorder;
    installation_log::Metadata missing;
    CHECK(recorder.begin(&storage, "/logs/install-000000001.log", 1, 0, missing));
    recorder.finish(1, "blocked");
    CHECK(strstr(storage.content, "Application version: not available") != nullptr);
    CHECK(strstr(storage.content, "Input filename: not available") != nullptr);
    CHECK(strstr(storage.content, "Device identification: not available") != nullptr);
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
    CHECK(!first.active());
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
    run("operation events keep order and complete diagnostics",
        operation_events_keep_order_and_complete_diagnostics);
    run("bounded queue reports overflow in order",
        bounded_queue_reports_overflow_without_reordering_retained_events);
    run("representative installation batches drain without event loss",
        representative_installation_batches_drain_without_event_loss);
    run("missing metadata is explicit and not invented", missing_metadata_is_explicit_and_not_invented);
    run("storage failures are nonfatal and bounded", storage_failures_are_nonfatal_and_bounded);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}