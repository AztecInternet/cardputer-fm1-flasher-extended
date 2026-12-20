#include "sd_readonly_core.h"
#include "sd_firmware_browser_ui.h"
#include "firmware_catalog_owner.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

struct FakeFileRecord {
    std::string path;
    uint64_t declared_size = 0;
    std::vector<uint8_t> bytes;
    bool available = true;
    bool seek_ok = true;
    size_t maximum_read = SIZE_MAX;
};

struct FakeFilesystem {
    struct File {
        FakeFileRecord *record = nullptr;
        size_t position = 0;

        bool valid() const { return record != nullptr && record->available; }
        uint64_t size() const { return record ? record->declared_size : 0; }
        bool seek(uint32_t offset) {
            if (!record || !record->seek_ok) return false;
            position = offset;
            return true;
        }
        size_t read(uint8_t *buffer, size_t length) {
            if (!record || position > record->bytes.size()) return 0;
            size_t available = record->bytes.size() - position;
            size_t count = std::min(length, std::min(available, record->maximum_read));
            if (count) memcpy(buffer, record->bytes.data() + position, count);
            position += count;
            return count;
        }
        void close() {
            record = nullptr;
            position = 0;
        }
    };

    struct ListedEntry {
        std::string name;
        uint64_t size = 0;
        bool directory = false;
        bool accessible = true;
    };
    struct Directory {
        std::string path;
        sdreadonly::DirectoryStatus status = sdreadonly::DirectoryStatus::OK;
        std::vector<ListedEntry> entries;
    };

    std::vector<FakeFileRecord> files;
    std::vector<Directory> directories;
    unsigned open_read_calls = 0;
    unsigned mutation_calls = 0;

    bool open_read(const char *path, File *out) {
        ++open_read_calls;
        out->close();
        for (auto &file : files) {
            if (file.path == path && file.available) {
                out->record = &file;
                return true;
            }
        }
        return false;
    }

    sdreadonly::DirectoryStatus scan_directory(const char *path, sdreadonly::DirectoryVisitor visitor, void *context) {
        for (const auto &directory : directories) {
            if (directory.path != path) continue;
            if (directory.status != sdreadonly::DirectoryStatus::OK) return directory.status;
            for (const auto &item : directory.entries) {
                sdreadonly::DirectoryEntry entry{item.name.c_str(), item.size, item.directory, item.accessible};
                if (!visitor(context, entry)) break;
            }
            return sdreadonly::DirectoryStatus::OK;
        }
        return sdreadonly::DirectoryStatus::NOT_FOUND;
    }
};

using TestStream = sdreadonly::BasicSdFileStream<FakeFilesystem>;

template <typename T, typename = void>
struct has_write : std::false_type {};
template <typename T>
struct has_write<T, std::void_t<decltype(&T::write)>> : std::true_type {};
template <typename T, typename = void>
struct has_append : std::false_type {};
template <typename T>
struct has_append<T, std::void_t<decltype(&T::append)>> : std::true_type {};
template <typename T, typename = void>
struct has_truncate : std::false_type {};
template <typename T>
struct has_truncate<T, std::void_t<decltype(&T::truncate)>> : std::true_type {};
template <typename T, typename = void>
struct has_erase : std::false_type {};
template <typename T>
struct has_erase<T, std::void_t<decltype(&T::erase)>> : std::true_type {};

static_assert(!std::is_copy_constructible<TestStream>::value, "stream ownership must not be copied");
static_assert(!std::is_move_constructible<TestStream>::value, "stream ownership must not be moved unsafely");
static_assert(!has_write<TestStream>::value && !has_append<TestStream>::value &&
                  !has_truncate<TestStream>::value && !has_erase<TestStream>::value,
              "read-only stream must expose no mutation methods");
static_assert(sdreadonly::MAX_CATALOG_ENTRIES == 48, "catalog capacity is a safety limit");
static_assert(sizeof(sdreadonly::CatalogEntry) == 232, "catalog entry size affects bounded RAM usage");
static_assert(sizeof(sdreadonly::FirmwareCatalog) == 11160, "catalog size affects Hub RAM headroom");
static_assert(!std::is_copy_constructible<sdreadonly::FirmwareCatalogOwner>::value,
              "catalog ownership must not be copied");
static_assert(!std::is_move_constructible<sdreadonly::FirmwareCatalogOwner>::value,
              "catalog ownership must not outlive its browser scope through moves");

static int passed;
static int failed;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                                      \
            return false;                                                                                              \
        }                                                                                                              \
    } while (0)

FakeFileRecord make_file(const char *path, std::vector<uint8_t> bytes) {
    FakeFileRecord file;
    file.path = path;
    file.declared_size = bytes.size();
    file.bytes = std::move(bytes);
    return file;
}

bool stream_open_close_and_bounds() {
    FakeFilesystem fs;
    fs.files.push_back(make_file("/data.bin", {1, 2, 3, 4}));
    fs.files.push_back(make_file("/empty.bin", {}));
    TestStream stream(fs);
    const uint32_t initial_revision = stream.source_revision();
    CHECK(stream.open("/data.bin"));
    CHECK(stream.source_revision() != initial_revision);
    const uint32_t open_revision = stream.source_revision();
    CHECK(stream.is_open());
    CHECK(stream.size == 4);
    uint8_t byte = 0;
    CHECK(stream.read_at(0, &byte, 1) && byte == 1);
    CHECK(stream.read_at(3, &byte, 1) && byte == 4);
    CHECK(stream.read_at(4, nullptr, 0));
    CHECK(!stream.read_at(4, &byte, 1));
    CHECK(stream.status() == sdreadonly::StreamStatus::OUT_OF_BOUNDS);
    CHECK(!stream.read_at(UINT32_MAX, &byte, 2));
    stream.close();
    CHECK(stream.source_revision() != open_revision);
    CHECK(!stream.is_open() && stream.size == 0);
    CHECK(!stream.read_at(0, &byte, 1));
    CHECK(stream.status() == sdreadonly::StreamStatus::NOT_OPEN);
    CHECK(stream.open("/empty.bin"));
    CHECK(stream.source_revision() != open_revision);
    CHECK(stream.size == 0 && stream.read_at(0, nullptr, 0));
    return true;
}

bool stream_failures_and_reopen() {
    FakeFilesystem fs;
    fs.files.push_back(make_file("/seek.bin", {1, 2, 3}));
    fs.files.back().seek_ok = false;
    fs.files.push_back(make_file("/short.bin", {1, 2, 3}));
    fs.files.back().maximum_read = 1;
    FakeFileRecord huge = make_file("/huge.bin", {});
    huge.declared_size = static_cast<uint64_t>(UINT32_MAX) + 1;
    fs.files.push_back(std::move(huge));
    TestStream stream(fs);
    uint8_t bytes[3] = {};
    CHECK(stream.open("/seek.bin"));
    CHECK(!stream.read_at(0, bytes, sizeof(bytes)));
    CHECK(stream.status() == sdreadonly::StreamStatus::SEEK_FAILED);
    CHECK(stream.open("/short.bin"));
    CHECK(!stream.read_at(0, bytes, sizeof(bytes)));
    CHECK(stream.status() == sdreadonly::StreamStatus::SHORT_READ);
    CHECK(!stream.open("/missing.bin"));
    CHECK(!stream.is_open() && stream.size == 0);
    CHECK(stream.status() == sdreadonly::StreamStatus::OPEN_FAILED);
    CHECK(!stream.open("/huge.bin"));
    CHECK(!stream.is_open() && stream.size == 0);
    CHECK(stream.status() == sdreadonly::StreamStatus::FILE_TOO_LARGE);
    fs.files[0].available = false;
    CHECK(!stream.open("/seek.bin"));
    CHECK(stream.open("/short.bin"));
    fs.files[1].available = false;
    CHECK(!stream.read_at(0, bytes, 1));
    CHECK(stream.status() == sdreadonly::StreamStatus::NOT_OPEN);
    return true;
}

struct CancelState {
    unsigned polls = 0;
    unsigned cancel_at = 0;
};

bool cancel_on_poll(void *opaque) {
    CancelState &state = *static_cast<CancelState *>(opaque);
    ++state.polls;
    return state.cancel_at != 0 && state.polls >= state.cancel_at;
}

bool stream_cancellation() {
    FakeFilesystem fs;
    fs.files.push_back(make_file("/data.bin", {1, 2, 3, 4}));
    TestStream stream(fs);
    CancelState cancel{0, 1};
    stream.set_cancel_callback(cancel_on_poll, &cancel);
    CHECK(stream.open("/data.bin"));
    uint8_t byte = 0;
    CHECK(!stream.read_at(0, &byte, 1));
    CHECK(stream.cancelled());

    cancel = CancelState{0, 2};
    CHECK(stream.open("/data.bin"));
    CHECK(!stream.read_at(0, &byte, 1));
    CHECK(cancel.polls == 2 && stream.cancelled());

    cancel = CancelState{};
    CHECK(stream.open("/data.bin"));
    CHECK(stream.read_at(1, &byte, 1) && byte == 2);
    stream.clear_cancel_callback();
    return true;
}

FakeFilesystem::Directory root(const char *path, std::vector<FakeFilesystem::ListedEntry> entries) {
    return FakeFilesystem::Directory{path, sdreadonly::DirectoryStatus::OK, std::move(entries)};
}

bool catalog_empty_missing_and_filters() {
    FakeFilesystem fs;
    fs.directories.push_back(FakeFilesystem::Directory{"/fm1", sdreadonly::DirectoryStatus::INACCESSIBLE, {}});
    fs.directories.push_back(root("/", {{"Alpha.FWSC", 1}, {"beta.UfW", 2}, {"gamma.BIN", 3},
                                         {"notes.txt", 4}, {".hidden.bin", 5}, {"folder", 0, true},
                                         {"bad.bin", 1, false, false}}));
    sdreadonly::FirmwareCatalog catalog;
    sdreadonly::CatalogOptions options;
    options.filters = sdreadonly::FILTER_FWSC | sdreadonly::FILTER_UFW | sdreadonly::FILTER_BIN;
    catalog.scan(fs, options);
    CHECK(catalog.count() == 3);
    CHECK(strcmp(catalog.entry(0).path, "/Alpha.FWSC") == 0);
    CHECK(catalog.entry(0).extension == sdreadonly::EXTENSION_FWSC);
    CHECK(catalog.entry(1).extension == sdreadonly::EXTENSION_UFW);
    CHECK(catalog.entry(2).extension == sdreadonly::EXTENSION_BIN);
    CHECK(catalog.report().missing_roots == 1);
    CHECK(catalog.report().inaccessible_roots == 1);
    CHECK(catalog.report().hidden_files == 1);
    CHECK(catalog.report().directories == 1);
    CHECK(catalog.report().inaccessible_entries == 1);

    options.filters = sdreadonly::FILTER_OTHER;
    catalog.scan(fs, options);
    CHECK(catalog.count() == 1 && strcmp(catalog.entry(0).name, "notes.txt") == 0);

    FakeFilesystem empty;
    catalog.scan(empty);
    CHECK(catalog.count() == 0 && catalog.report().missing_roots == 3);
    return true;
}

bool catalog_duplicates_sizes_and_long_paths() {
    FakeFilesystem fs;
    fs.directories.push_back(root("/fm1/firmware", {{"same.bin", 7}, {"same.bin", 7},
                                                     {"limit.bin", 16u * 1024u * 1024u},
                                                     {"too-big.bin", 16u * 1024u * 1024u + 1u},
                                                     {"huge.bin", static_cast<uint64_t>(UINT32_MAX) + 1}}));
    fs.directories.push_back(root("/fm1", {}));
    fs.directories.push_back(root("/", {{std::string(140, 'x') + ".bin", 1}}));
    sdreadonly::FirmwareCatalog catalog;
    catalog.scan(fs);
    CHECK(catalog.count() == 2);
    CHECK(catalog.report().duplicate_paths == 1);
    CHECK(catalog.report().over_size_limit == 1);
    CHECK(catalog.report().over_uint32 == 1);
    CHECK(catalog.report().overlong_paths == 1);
    CHECK(catalog.entry(0).size == 16u * 1024u * 1024u || catalog.entry(1).size == 16u * 1024u * 1024u);
    CHECK(fs.mutation_calls == 0);
    return true;
}

bool catalog_capacity_order_and_rescan() {
    FakeFilesystem fs;
    std::vector<FakeFilesystem::ListedEntry> entries;
    for (int i = 47; i >= 0; --i) {
        char name[24];
        snprintf(name, sizeof(name), "file-%02d.bin", i);
        entries.push_back({name, static_cast<uint64_t>(i)});
    }
    fs.directories.push_back(root("/", std::move(entries)));
    sdreadonly::FirmwareCatalog catalog;
    catalog.scan(fs);
    CHECK(catalog.count() == 48);
    CHECK(!catalog.report().capacity_exhausted);
    for (uint16_t i = 1; i < catalog.count(); ++i) {
        CHECK(strcmp(catalog.entry(i - 1).path, catalog.entry(i).path) < 0);
    }

    for (int i = 49; i >= 48; --i) {
        char name[24];
        snprintf(name, sizeof(name), "file-%02d.bin", i);
        fs.directories[0].entries.push_back({name, static_cast<uint64_t>(i)});
    }
    catalog.scan(fs);
    CHECK(catalog.count() == 48);
    CHECK(catalog.report().capacity_exhausted);
    CHECK(strcmp(catalog.entry(0).path, "/file-00.bin") == 0);
    CHECK(strcmp(catalog.entry(47).path, "/file-47.bin") == 0);
    fs.directories[0].entries = {{"only.ufw", 9}};
    catalog.scan(fs);
    CHECK(catalog.count() == 1);
    CHECK(strcmp(catalog.entry(0).path, "/only.ufw") == 0);
    CHECK(!catalog.report().capacity_exhausted);
    return true;
}

bool catalog_bounded_forward_and_reverse_pages() {
    FakeFilesystem fs;
    std::vector<FakeFilesystem::ListedEntry> entries;
    for (int i = 0; i < 55; ++i) {
        char name[24];
        snprintf(name, sizeof(name), "package-%02d.fwsc", i);
        entries.push_back({name, 1});
    }
    fs.directories.push_back(root("/", std::move(entries)));
    sdreadonly::FirmwareCatalog catalog;
    sdreadonly::CatalogOptions options;
    options.filters = sdreadonly::FILTER_FWSC;
    catalog.scan(fs, options);
    CHECK(catalog.count() == 48 && catalog.report().capacity_exhausted);
    char cursor[sdreadonly::MAX_CATALOG_PATH];
    snprintf(cursor, sizeof(cursor), "%s", catalog.entry(47).path);

    options.after_path = cursor;
    catalog.scan(fs, options);
    CHECK(catalog.count() == 7);
    CHECK(strcmp(catalog.entry(0).path, "/package-48.fwsc") == 0);
    char reverse_cursor[sdreadonly::MAX_CATALOG_PATH];
    snprintf(reverse_cursor, sizeof(reverse_cursor), "%s", catalog.entry(0).path);

    options.after_path = nullptr;
    options.before_path = reverse_cursor;
    options.retain_largest = true;
    catalog.scan(fs, options);
    CHECK(catalog.count() == 48);
    CHECK(strcmp(catalog.entry(0).path, "/package-00.fwsc") == 0);
    CHECK(strcmp(catalog.entry(47).path, "/package-47.fwsc") == 0);
    return true;
}

bool retry_path_is_retained_and_selected_without_opening() {
    FakeFilesystem fs;
    std::vector<FakeFilesystem::ListedEntry> entries;
    // Preferred file arrives before more than 48 other files; it must survive
    // subsequent insertions. Same basename in another root is not the target.
    entries.push_back({"z-retry.fwsc", 610000});
    for (int i = 59; i >= 0; --i) {
        char name[24];
        snprintf(name, sizeof name, "package-%02d.fwsc", i);
        entries.push_back({name, 610000});
    }
    fs.directories.push_back(root("/fm1/firmware", std::move(entries)));
    fs.directories.push_back(root("/", {{"z-retry.fwsc", 610000}}));
    sdreadonly::FirmwareCatalog catalog;
    sdreadonly::CatalogOptions options;
    options.filters = sdreadonly::FILTER_FWSC;
    options.maximum_size = 2u * 1024u * 1024u;
    const char *preferred = "/fm1/firmware/z-retry.fwsc";
    const sd_firmware_browser_ui::CatalogView view{&catalog, options.filters};
    catalog.scan(fs, options);
    auto state = sd_firmware_browser_ui::initial_state(view);
    CHECK(!sd_firmware_browser_ui::restore_path(&state, view, preferred));
    CHECK(catalog.count() == 48);
    options.preferred_path = preferred;
    catalog.scan(fs, options);
    CHECK(catalog.count() == 48 && catalog.report().capacity_exhausted);
    state = sd_firmware_browser_ui::initial_state(view);
    CHECK(sd_firmware_browser_ui::restore_path(&state, view, preferred));
    CHECK(sd_firmware_browser_ui::selection_visible(state, view));
    CHECK(strcmp(sd_firmware_browser_ui::entry(view, state.selection)->path, preferred) == 0);
    uint16_t selected = 65535;
    CHECK(sd_firmware_browser_ui::transition(&state, view, contextual_ui::INPUT_NONE, &selected) ==
          sd_firmware_browser_ui::EFFECT_NONE);
    CHECK(selected == 65535 && fs.open_read_calls == 0 && fs.mutation_calls == 0);
    CHECK(sd_firmware_browser_ui::transition(&state, view, contextual_ui::INPUT_ACTION_RIGHT, &selected) ==
          sd_firmware_browser_ui::EFFECT_SELECT);
    CHECK(strcmp(catalog.entry(selected).path, preferred) == 0);
    // Also cover preferred file encountered after the list has filled.
    std::reverse(fs.directories[0].entries.begin(), fs.directories[0].entries.end());
    catalog.scan(fs, options);
    state = sd_firmware_browser_ui::initial_state(view);
    CHECK(sd_firmware_browser_ui::restore_path(&state, view, preferred));
    // Missing or ineligible retry files do not create a fictitious listing.
    fs.directories[0].entries.back().size = 3u * 1024u * 1024u;
    catalog.scan(fs, options);
    state = sd_firmware_browser_ui::initial_state(view);
    CHECK(!sd_firmware_browser_ui::restore_path(&state, view, preferred));
    CHECK(state.selection == 0 && catalog.count() == 48);
    return true;
}

struct FavouriteBackend {
    firmware_favourites::Record records[firmware_favourites::MAX_FAVOURITES] = {};
    bool fail_write = false;
    bool fail_read = false;
    firmware_favourites::ReadResult read(uint8_t slot, firmware_favourites::Record *out) {
        if (fail_read) return firmware_favourites::READ_ERROR;
        if (!records[slot].magic) return firmware_favourites::MISSING;
        *out = records[slot];
        return firmware_favourites::PRESENT;
    }
    bool write(uint8_t slot, const firmware_favourites::Record &record) {
        if (fail_write) return false;
        records[slot] = record;
        return true;
    }
    bool erase(uint8_t slot) {
        if (fail_write) return false;
        records[slot] = firmware_favourites::Record{};
        return true;
    }
};

sdreadonly::CatalogEntry favourite_entry(const char *path, uint32_t size = 1) {
    sdreadonly::CatalogEntry entry{};
    snprintf(entry.path, sizeof entry.path, "%s", path);
    entry.size = size;
    entry.extension = sdreadonly::EXTENSION_FWSC;
    return entry;
}

bool favourite_storage_and_failure() {
    using namespace firmware_favourites;
    FavouriteBackend backend;
    Store store;
    auto entry = favourite_entry("/one.fwsc");
    uint8_t digest[32] = {42};
    CHECK(!store.ready() && store.add(backend, entry, digest) == FAILED);
    CHECK(store.load(backend) && store.ready());
    backend.fail_write = true;
    CHECK(store.add(backend, entry, digest) == FAILED && !store.has(entry));
    backend.fail_write = false;
    CHECK(store.add(backend, entry, digest) == SAVED && store.has(entry));
    CHECK(memcmp(backend.records[0].sha256, digest, sizeof digest) == 0);
    CHECK(!store.has(favourite_entry("/one.fwsc", 2)));
    CHECK(!store.has(favourite_entry("/two.fwsc")));
    Store reloaded;
    CHECK(reloaded.load(backend) && reloaded.has(entry));
    backend.fail_write = true;
    CHECK(reloaded.remove(backend, entry) == FAILED && reloaded.has(entry));
    backend.fail_write = false;
    CHECK(reloaded.remove(backend, entry) == REMOVED && !reloaded.has(entry));
    CHECK(store.load(backend) && !store.has(entry));
    for (uint8_t i = 0; i < MAX_FAVOURITES; ++i) {
        char path[32];
        snprintf(path, sizeof path, "/fav-%02u.fwsc", static_cast<unsigned>(i));
        CHECK(store.add(backend, favourite_entry(path), digest) == SAVED);
    }
    CHECK(store.add(backend, entry, digest) == FULL);
    CHECK(store.add(backend, favourite_entry("/fav-00.fwsc", 2), digest) == SAVED);
    CHECK(!store.has(favourite_entry("/fav-00.fwsc")) && store.has(favourite_entry("/fav-00.fwsc", 2)));
    CHECK(store.remove(backend, favourite_entry("/fav-00.fwsc", 2)) == REMOVED);
    CHECK(store.add(backend, entry, digest) == SAVED);
    backend.records[0].magic = 1;
    CHECK(!store.load(backend) && !store.ready() && !store.has(entry));
    CHECK(store.add(backend, entry, digest) == FAILED);
    backend.fail_read = true;
    CHECK(!store.load(backend));
    return true;
}

bool favourites_filter_before_catalogue_capacity() {
    using namespace firmware_favourites;
    FakeFilesystem fs;
    std::vector<FakeFilesystem::ListedEntry> entries;
    for (int i = 0; i < 55; ++i) {
        char name[24];
        snprintf(name, sizeof name, "package-%02d.fwsc", i);
        entries.push_back({name, 1});
    }
    fs.directories.push_back(root("/", std::move(entries)));
    FavouriteBackend backend;
    Store store;
    uint8_t digest[32] = {42};
    CHECK(store.load(backend));
    auto early = favourite_entry("/package-00.fwsc");
    auto late = favourite_entry("/package-54.fwsc");
    CHECK(store.add(backend, early, digest) == SAVED);
    CHECK(store.add(backend, late, digest) == SAVED);
    CHECK(store.add(backend, favourite_entry("/missing.fwsc"), digest) == SAVED);
    sdreadonly::FirmwareCatalog catalog;
    sdreadonly::CatalogOptions options;
    options.filters = sdreadonly::FILTER_FWSC;
    catalog.scan(fs, options);
    CHECK(catalog.count() == 48);
    sd_firmware_browser_ui::CatalogView view{&catalog, options.filters, &store, false};
    CHECK(sd_firmware_browser_ui::is_favourite(view, catalog.entry(0)));
    const sd_firmware_browser_ui::CatalogView inspector{&catalog, options.filters};
    CHECK(!sd_firmware_browser_ui::is_favourite(inspector, catalog.entry(0)));
    options.include_entry = Store::include;
    options.include_context = &store;
    catalog.scan(fs, options);
    CHECK(catalog.count() == 2 && !catalog.report().capacity_exhausted);
    CHECK(strcmp(catalog.entry(1).path, late.path) == 0);
    auto state = sd_firmware_browser_ui::initial_state(view, 1);
    CHECK(store.remove(backend, late) == REMOVED);
    catalog.scan(fs, options);
    state = sd_firmware_browser_ui::initial_state(view, state.selection);
    CHECK(state.selection == 0 && catalog.count() == 1);
    CHECK(store.remove(backend, early) == REMOVED);
    catalog.scan(fs, options);
    CHECK(catalog.count() == 0);
    uint16_t selected = 65535;
    CHECK(sd_firmware_browser_ui::transition(&state, view, contextual_ui::INPUT_SELECT, &selected) ==
          sd_firmware_browser_ui::EFFECT_NONE);
    CHECK(selected == 65535);
    options.include_entry = nullptr;
    options.include_context = nullptr;
    catalog.scan(fs, options);
    CHECK(catalog.count() == 48);
    CHECK(fs.open_read_calls == 0 && fs.mutation_calls == 0);
    return true;
}

bool catalog_owner_supports_scoped_browser_storage() {
    sdreadonly::FirmwareCatalogOwner owner;
    CHECK(owner);
    FakeFilesystem fs;
    fs.directories.push_back(root("/", {{"scoped.fwsc", 1024, false, true}}));
    sdreadonly::CatalogOptions options;
    options.filters = sdreadonly::FILTER_FWSC;
    owner.get().scan(fs, options);
    CHECK(owner.get().count() == 1);
    CHECK(strcmp(owner.get().entry(0).path, "/scoped.fwsc") == 0);
    return true;
}

void run(const char *name, bool (*test)()) {
    if (test()) {
        ++passed;
        printf("PASS %s\n", name);
    } else {
        ++failed;
        printf("FAIL %s\n", name);
    }
}

}  // namespace

int main() {
    run("stream open close and bounds", stream_open_close_and_bounds);
    run("stream failures and reopen", stream_failures_and_reopen);
    run("stream cancellation", stream_cancellation);
    run("catalog empty missing and filters", catalog_empty_missing_and_filters);
    run("catalog duplicates sizes and long paths", catalog_duplicates_sizes_and_long_paths);
    run("catalog capacity ordering and rescan", catalog_capacity_order_and_rescan);
    run("catalog bounded forward and reverse pages", catalog_bounded_forward_and_reverse_pages);
    run("favourite storage, reload, capacity and write failures", favourite_storage_and_failure);
    run("favourites filter before catalogue capacity", favourites_filter_before_catalogue_capacity);
    run("catalog owner supports scoped browser storage", catalog_owner_supports_scoped_browser_storage);
    run("retry path retained and selected without opening", retry_path_is_retained_and_selected_without_opening);
    printf("sizeof(CatalogEntry)=%zu sizeof(FirmwareCatalog)=%zu sizeof(TestStream)=%zu\n",
           sizeof(sdreadonly::CatalogEntry), sizeof(sdreadonly::FirmwareCatalog), sizeof(TestStream));
    printf("%d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}