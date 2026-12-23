#include "diagnostic_log.h"

#include <stdio.h>
#include <string>
#include <utility>

namespace {

using namespace diagnostic_log;
static constexpr char HEADER[] = "rotated\n";
static constexpr char LINE[] = "event\n";

struct Node {
    bool present = false;
    bool directory = false;
    size_t size = 0;
    std::string written;
};

struct Storage {
    struct File {
        Storage *storage = nullptr;
        Node *node = nullptr;
        explicit operator bool() const { return node != nullptr; }
        bool isDirectory() const { return node->directory; }
        size_t size() const { return node->size; }
        size_t write(const uint8_t *bytes, size_t length) {
            const size_t written = storage->short_write ? length - 1 : length;
            node->written.append(reinterpret_cast<const char *>(bytes), written);
            node->size += written;
            ++storage->writes;
            return written;
        }
        void close() {
            if (node) --storage->handles;
            node = nullptr;
        }
    };

    Node current, previous;
    unsigned handles = 0, opens = 0, writes = 0, removes = 0, renames = 0;
    unsigned fail_open = 0;
    bool fail_remove = false, fail_rename = false, short_write = false, unexpected = false;

    Node *get(const char *path) {
        if (std::string(path) == CURRENT_PATH) return &current;
        if (std::string(path) == PREVIOUS_PATH) return &previous;
        unexpected = true;
        return nullptr;
    }
    File open_append(const char *path) {
        ++opens;
        Node *node = get(path);
        if (!node || opens == fail_open) return {};
        if (!node->present) {
            *node = Node{};
            node->present = true;
        }
        ++handles;
        return {this, node};
    }
    bool exists(const char *path) {
        const auto *node = get(path);
        return node && node->present;
    }
    bool remove_file(const char *path) {
        ++removes;
        auto *node = get(path);
        if (handles || node != &previous) { unexpected = true; return false; }
        if (fail_remove || !node->present || node->directory) return false;
        *node = Node{};
        return true;
    }
    bool rename_file(const char *from, const char *to) {
        ++renames;
        auto *source = get(from);
        auto *target = get(to);
        if (handles || source != &current || target != &previous) {
            unexpected = true;
            return false;
        }
        if (fail_rename || !source->present || source->directory || target->present) return false;
        *target = std::move(*source);
        *source = Node{};
        return true;
    }
};

#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); return false; } } while (0)

bool append_line(Storage &storage) {
    return append(storage, LINE, sizeof LINE - 1, HEADER, sizeof HEADER - 1);
}

bool boundary_and_repeated_rotation() {
    Storage storage;
    storage.current = {true, false, MAX_BYTES - (sizeof LINE - 1), "old"};
    CHECK(append_line(storage));
    CHECK(storage.current.size == MAX_BYTES && storage.renames == 0);
    CHECK(append_line(storage));
    CHECK(storage.previous.size == MAX_BYTES && storage.previous.written == "oldevent\n");
    CHECK(storage.current.written == "rotated\nevent\n");
    CHECK(storage.current.size == sizeof HEADER + sizeof LINE - 2);
    CHECK(storage.removes == 0 && storage.renames == 1 && !storage.handles);

    storage.current.size = MAX_BYTES;
    const auto recent = storage.current.written;
    CHECK(append_line(storage));
    CHECK(storage.previous.size == MAX_BYTES && storage.previous.written == recent);
    CHECK(storage.current.written == "rotated\nevent\n");
    CHECK(storage.removes == 1 && storage.renames == 2);
    CHECK(storage.current.size + storage.previous.size <= 2 * MAX_BYTES);
    CHECK(!storage.handles && !storage.unexpected);
    return true;
}

bool failure_does_not_expand_active_log() {
    Storage storage;
    storage.current = {true, false, MAX_BYTES, "latest"};
    storage.previous = {true, false, MAX_BYTES, "older"};
    storage.fail_remove = true;
    CHECK(!append_line(storage));
    CHECK(storage.current.written == "latest" && storage.previous.written == "older");
    CHECK(storage.renames == 0 && storage.writes == 0);
    storage.fail_remove = false;
    storage.fail_rename = true;
    CHECK(!append_line(storage));
    CHECK(storage.current.size == MAX_BYTES && storage.current.written == "latest");
    CHECK(storage.writes == 0 && !storage.handles && !storage.unexpected);
    storage.fail_rename = false;
    CHECK(append_line(storage));
    CHECK(storage.previous.written == "latest");
    CHECK(storage.current.written == "rotated\nevent\n" && !storage.handles);
    return true;
}

bool reopen_failure_preserves_archive() {
    Storage storage;
    storage.current = {true, false, MAX_BYTES, "latest"};
    storage.fail_open = 2;  // Rotation succeeded, but opening the new active file failed.
    CHECK(!append_line(storage));
    CHECK(!storage.current.present && storage.previous.written == "latest");
    CHECK(!storage.handles && !storage.writes);
    CHECK(append_line(storage));
    CHECK(storage.current.present && storage.current.written == "event\n");
    CHECK(storage.previous.written == "latest" && !storage.unexpected && !storage.handles);
    return true;
}

bool oversized_legacy_log_retained_once() {
    Storage storage;
    storage.current = {true, false, MAX_BYTES * 3, "legacy"};
    CHECK(append_line(storage));
    CHECK(storage.previous.size == MAX_BYTES * 3 && storage.previous.written == "legacy");
    CHECK(storage.current.size < MAX_BYTES);
    storage.current.size = MAX_BYTES;
    CHECK(append_line(storage));
    CHECK(storage.previous.size == MAX_BYTES && storage.previous.written != "legacy");
    CHECK(storage.current.size + storage.previous.size <= 2 * MAX_BYTES);
    CHECK(!storage.handles && !storage.unexpected);
    return true;
}

bool rejects_directories_and_short_writes() {
    Storage storage;
    storage.current = {true, true, 0, {}};
    CHECK(!append_line(storage));
    CHECK(!storage.handles && !storage.writes && !storage.renames);
    storage.current = {true, false, MAX_BYTES, "latest"};
    storage.previous = {true, true, 0, {}};
    CHECK(!append_line(storage));
    CHECK(storage.current.written == "latest" && storage.previous.directory);
    CHECK(!storage.writes && !storage.renames);

    Storage partial;
    partial.short_write = true;
    CHECK(!append_line(partial));
    CHECK(partial.current.size == sizeof LINE - 2 && !partial.handles);
    CHECK(!append(partial, LINE, MAX_BYTES + 1, HEADER, sizeof HEADER - 1));
    CHECK(partial.opens == 1 && !partial.unexpected);
    return true;
}

}  // namespace

int main() {
    unsigned passed = 0;
    const struct { const char *name; bool (*test)(); } tests[] = {
        {"exact limit, rotation and one archive", boundary_and_repeated_rotation},
        {"failed removal or rename preserves active log", failure_does_not_expand_active_log},
        {"failed reopen preserves previous history", reopen_failure_preserves_archive},
        {"oversized legacy log preserved once", oversized_legacy_log_retained_once},
        {"directories, short writes and invalid lengths rejected safely", rejects_directories_and_short_writes}
    };
    for (const auto &test : tests) {
        if (!test.test()) return 1;
        ++passed;
        printf("PASS %s\n", test.name);
    }
    printf("%u passed, 0 failed\n", passed);
    return 0;
}
