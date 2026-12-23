#include "firmware_category_ui.h"
#include "favourite_digest_cache.h"
#include "sd_readonly_core.h"
#include "sd_firmware_browser_ui.h"
#include "sd_session_index.h"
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
    unsigned directory_scan_calls = 0;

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
        ++directory_scan_calls;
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

bool installer_pages_scroll(bool indexed) {
    using namespace sdreadonly;
    using namespace sd_firmware_browser_ui;
    using namespace contextual_ui;
    FakeFilesystem fs;
    const char *roots[] = {"/fm1/firmware", "/", "/fm1"};
    for (const char *path : roots) {
        std::vector<FakeFilesystem::ListedEntry> entries;
        for (int i = 34; i >= 0; --i) {
            char name[24];
            snprintf(name, sizeof name, "package-%02d.fwsc", i);
            entries.push_back({name, 1});
            snprintf(name, sizeof name, "backup-%02d.bin", i);
            entries.push_back({name, 1});
        }
        entries.push_back({".hidden.fwsc", 1});
        entries.push_back({"too-large.fwsc", 3u * 1024u * 1024u});
        fs.directories.push_back(root(path, std::move(entries)));
    }
    FirmwareCatalog catalog;
    for (const auto filter : {FILTER_FWSC, FILTER_BIN}) {
        CatalogOptions options;
        options.filters = filter;
        options.maximum_size = filter == FILTER_FWSC ? 2u * 1024u * 1024u : UINT32_MAX;
        CatalogPage page;
        SessionIndex index;
        const unsigned initial_scans = fs.directory_scan_calls;
        const auto live = [&](const CatalogOptions &o) { catalog.scan(fs, o); };
        const auto scan = [&](const CatalogOptions &o) {
            if (!indexed) live(o);
            else if (index.ready() || index.capture(catalog, o, live))
                index.load_page(catalog, o);
        };
        const CatalogView view{&catalog, filter, nullptr, false, nullptr, &page,
                               indexed ? &index : nullptr};
        std::vector<std::string> expected;
        for (const char *path : roots) {
            for (int i = 0; i < 35; ++i) {
                char name[24];
                snprintf(name, sizeof name, filter == FILTER_FWSC
                         ? "package-%02d.fwsc" : "backup-%02d.bin", i);
                expected.push_back(std::string(path) + (strcmp(path, "/") == 0 ? "" : "/") + name);
            }
        }
        std::sort(expected.begin(), expected.end());
        page.first(catalog, options, scan);
        CHECK(!page.has_previous() && page.has_next() && catalog.count() == 48);
        State state = initial_state(view);
        CHECK(transition(&state, view, INPUT_UP) == EFFECT_NONE);
        size_t visited = 0;
        for (;;) {
            CHECK(selection_visible(state, view));
            CHECK(visited < expected.size());
            if (indexed) {
                char displayed[16], wanted[32];
                format_position(view, state, displayed, sizeof displayed);
                snprintf(wanted, sizeof wanted, "%u/%u", static_cast<unsigned>(visited + 1),
                         static_cast<unsigned>(expected.size()));
                CHECK(strcmp(displayed, wanted) == 0);
            }
            uint16_t selected = UINT16_MAX;
            CHECK(transition(&state, view, INPUT_SELECT, &selected) == EFFECT_SELECT);
            CHECK(expected[visited++] == catalog.entry(selected).path);
            const Effect effect = transition(&state, view, INPUT_DOWN);
            if (effect == EFFECT_NONE) break;
            if (effect == EFFECT_NEXT_PAGE) {
                CHECK(page.move(catalog, options, scan, false));
                CHECK(page.has_previous() && catalog.count() <= MAX_CATALOG_ENTRIES);
                state = initial_state(view);
            } else CHECK(effect == EFFECT_REDRAW);
        }
        CHECK(visited == expected.size() && !page.has_next());
        for (;;) {
            CHECK(selection_visible(state, view));
            CHECK(visited > 0);
            uint16_t selected = UINT16_MAX;
            CHECK(transition(&state, view, INPUT_ACTION_RIGHT, &selected) == EFFECT_SELECT);
            CHECK(expected[--visited] == catalog.entry(selected).path);
            const Effect effect = transition(&state, view, INPUT_LEFT);
            if (effect == EFFECT_NONE) break;
            if (effect == EFFECT_PREVIOUS_PAGE) {
                CHECK(page.move(catalog, options, scan, true));
                state = initial_state(view, catalog.count() - 1);
            } else CHECK(effect == EFFECT_REDRAW);
        }
        CHECK(visited == 0 && !page.has_previous() && page.has_next());
        if (indexed) {
            CHECK(index.ready() && static_cast<size_t>(index.count()) == expected.size());
            CHECK(fs.directory_scan_calls - initial_scans == 3);  // One visit per root.
        }
    }
    CHECK(fs.open_read_calls == 0 && fs.mutation_calls == 0);
    return true;
}

bool installer_pages_scroll_in_both_directions() { return installer_pages_scroll(false); }
bool session_index_scrolls_without_sd_rescan() { return installer_pages_scroll(true); }

bool session_index_metadata_and_invalidation() {
    using namespace sdreadonly;
    using namespace ui_present;
    FakeFilesystem fs;
    std::vector<FakeFilesystem::ListedEntry> entries;
    for (int i = 0; i < 97; ++i) {
        char name[24];
        snprintf(name, sizeof name, "package-%02d.fwsc", i);
        entries.push_back({name, 1});
    }
    entries.push_back({"package-96.fwsc", 1});  // Exact duplicate must not consume an index slot.
    fs.directories.push_back(root("/", std::move(entries)));
    fs.directories.push_back(root("/fm1/firmware", {{"package-96.fwsc", 2}}));
    FirmwareCatalog catalog;
    CatalogOptions options;
    options.filters = FILTER_FWSC;
    CatalogPage page;
    SessionIndex index;
    bool favourites_only = false;
    const auto live = [&](const CatalogOptions &o) { catalog.scan(fs, o); };
    const auto scan = [&](const CatalogOptions &o) {
        if (index.ready() || index.capture(catalog, o, live))
            index.load_page(catalog, o, favourites_only);
    };
    page.first(catalog, options, scan, "/package-96.fwsc");
    CHECK(index.ready() && index.count() == 98 && fs.directory_scan_calls == 3);
    CHECK(catalog.count() && strcmp(catalog.entry(0).path, "/package-96.fwsc") == 0);
    const uint16_t late = index.find(catalog.entry(0));
    CHECK(late < index.count());
    const auto selected = index.entry(late);
    CHECK(selected.extension == EXTENSION_FWSC && selected.size == 1 && selected.root_index == 2);
    index.observe_category("PACKAGE-96.FWSC", 1, ICON_SYNTH);
    CHECK(index.category(late) == ICON_SYNTH);
    for (uint16_t i = 0; i < index.count(); ++i)
        if (index.entry(i).size == 2) CHECK(index.category(i) == ICON_CATEGORY_CHIP);
    index.observe_category("package-96.fwsc", 1, ICON_DRUMS);
    CHECK(index.category(late) == ICON_CATEGORY_CHIP);
    index.set_favourite(late, true);
    index.clear_categories();
    CHECK(index.favourite(late) && index.category(late) == ICON_CATEGORY_CHIP);
    favourites_only = true;
    page.first(catalog, options, scan, selected.path);
    CHECK(catalog.count() == 1 && !page.has_previous() && !page.has_next());
    CHECK(strcmp(catalog.entry(0).path, selected.path) == 0 && fs.directory_scan_calls == 3);
    const sd_firmware_browser_ui::CatalogView view{&catalog, options.filters, nullptr,
                                                   true, nullptr, &page, &index};
    char position[16];
    sd_firmware_browser_ui::format_position(view, sd_firmware_browser_ui::initial_state(view),
                                            position, sizeof position);
    CHECK(strcmp(position, "1/1") == 0);
    index.set_favourite(late, false);
    page.refresh(catalog, options, scan);
    CHECK(!catalog.count() && fs.directory_scan_calls == 3);
    favourites_only = false;
    page.first(catalog, options, scan, selected.path);
    CHECK(catalog.count() == 1 && page.has_previous() && !page.has_next());
    // A confirmed deletion invalidates the snapshot; a new real scan removes
    // the row and the prior page is recovered using the existing anchor.
    fs.directories[0].entries.resize(96);
    index.invalidate();
    CHECK(page.refresh(catalog, options, scan));
    CHECK(index.ready() && index.count() == 97 && fs.directory_scan_calls == 6);
    CHECK(index.find(selected) == index.count());
    CHECK(strcmp(catalog.entry(catalog.count() - 1).path, "/package-95.fwsc") == 0);
    CHECK(fs.open_read_calls == 0 && fs.mutation_calls == 0);
    return true;
}

bool session_index_overflow_preserves_live_page() {
    using namespace sdreadonly;
    FakeFilesystem fs;
    std::vector<FakeFilesystem::ListedEntry> entries;
    for (unsigned i = 0; i <= SessionIndex::CAPACITY; ++i) {
        char name[24];
        snprintf(name, sizeof name, "p-%03u.fwsc", i);
        entries.push_back({name, i == SessionIndex::CAPACITY ? 2u : 1u});
    }
    fs.directories.push_back(root("/", std::move(entries)));
    FirmwareCatalog catalog;
    CatalogOptions options;
    options.filters = FILTER_FWSC;
    options.include_entry = [](void *, const CatalogEntry &entry) { return entry.size == 2; };
    SessionIndex index;
    const auto live = [&](const CatalogOptions &o) { catalog.scan(fs, o); };
    CHECK(!index.capture(catalog, options, live) && !index.ready());
    CHECK(catalog.count() == 1 && catalog.entry(0).size == 2 && fs.directory_scan_calls == 3);
    CHECK(strcmp(catalog.entry(0).path, "/p-512.fwsc") == 0);

    // Path-arena exhaustion is independent of the record limit.
    fs.directories[0].entries.clear();
    for (unsigned i = 0; i < 200; ++i) {
        char suffix[16];
        snprintf(suffix, sizeof suffix, "%03u.fwsc", i);
        fs.directories[0].entries.push_back({std::string(84, 'x') + suffix, 1});
    }
    options.include_entry = nullptr;
    CHECK(!index.capture(catalog, options, live) && !index.ready());
    CHECK(catalog.count() == 48 && catalog.report().capacity_exhausted);
    CHECK(fs.directory_scan_calls == 6 && fs.mutation_calls == 0);
    return true;
}

bool installer_page_anchor_and_rescan_after_deletion() {
    using namespace sdreadonly;
    using namespace sd_firmware_browser_ui;
    using namespace contextual_ui;
    FakeFilesystem fs;
    std::vector<FakeFilesystem::ListedEntry> entries;
    for (int i = 0; i < 97; ++i) {
        char name[24];
        snprintf(name, sizeof name, "package-%02d.fwsc", i);
        entries.push_back({name, 1});
    }
    fs.directories.push_back(root("/", std::move(entries)));
    FirmwareCatalog catalog;
    CatalogOptions options;
    options.filters = FILTER_FWSC;
    CatalogPage page;
    const auto scan = [&](const CatalogOptions &o) { catalog.scan(fs, o); };
    const CatalogView view{&catalog, options.filters, nullptr, false, nullptr, &page};
    page.first(catalog, options, scan, "/package-96.fwsc");
    CHECK(catalog.count() == 1 && page.has_previous() && !page.has_next());
    State state = initial_state(view);
    CHECK(restore_path(&state, view, "/package-96.fwsc"));
    CHECK(transition(&state, view, INPUT_DOWN) == EFFECT_NONE);
    CHECK(transition(&state, view, INPUT_UP) == EFFECT_PREVIOUS_PAGE);

    // Removing the only item on a later page exposes its immediate predecessor.
    fs.directories[0].entries.pop_back();
    CHECK(page.refresh(catalog, options, scan));
    CHECK(catalog.count() == 48 && page.has_previous() && !page.has_next());
    state = initial_state(view, catalog.count() - 1);
    CHECK(strcmp(entry(view, state.selection)->path, "/package-95.fwsc") == 0);

    // Removing the first row of this page does not strand the later files.
    fs.directories[0].entries.erase(fs.directories[0].entries.begin() + 48);
    CHECK(!page.refresh(catalog, options, scan));
    CHECK(catalog.count() == 47 && page.has_previous() && !page.has_next());
    CHECK(restore_path(&state, view, "/package-95.fwsc"));
    CHECK(strcmp(catalog.entry(0).path, "/package-49.fwsc") == 0);

    // Missing retry paths do not silently select a similarly named file.
    page.first(catalog, options, scan, "/package-96.fwsc");
    CHECK(catalog.count() == 48 && !page.has_previous() && page.has_next());
    CHECK(!restore_path(&state, view, "/package-96.fwsc"));
    CHECK(strcmp(catalog.entry(0).path, "/package-00.fwsc") == 0);

    // The last unvisited page can disappear while the first page is displayed.
    fs.directories[0].entries.resize(48);
    CHECK(!page.move(catalog, options, scan, false));
    CHECK(catalog.count() == 48 && !page.has_previous() && !page.has_next());
    state = initial_state(view, 47);
    CHECK(transition(&state, view, INPUT_RIGHT) == EFFECT_NONE);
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

bool favourite_storage_and_failure() {
    using namespace firmware_favourites;
    FavouriteBackend backend;
    Store store;
    uint8_t digest[32] = {42}, other[32] = {43};
    CHECK(!store.ready() && store.add(backend, 1, digest) == FAILED);
    CHECK(store.load(backend) && store.ready());
    backend.fail_write = true;
    CHECK(store.add(backend, 1, digest) == FAILED && !store.has(1, digest));
    backend.fail_write = false;
    CHECK(store.add(backend, 1, digest, "/one.fwsc") == SAVED);
    CHECK(store.has(1, digest) && store.may_match_size(1));
    CHECK(!store.has(2, digest) && !store.has(1, other));
    // The old path-bearing r25 layout is retained; Hub uses the same digest.
    CHECK(sizeof(Record) == 168);
    CHECK(memcmp(backend.records[0].sha256, digest, sizeof digest) == 0);
    CHECK(store.has_hex(1, "2A00000000000000000000000000000000000000000000000000000000000000"));
    CHECK(!store.has_hex(1, "2b00000000000000000000000000000000000000000000000000000000000000"));
    CHECK(!store.has_hex(1, "bad"));
    CHECK(store.add(backend, 1, digest) == SAVED && !backend.records[1].magic);
    backend.records[1] = backend.records[0];  // Legacy duplicate of exact bytes.
    Store reloaded;
    CHECK(reloaded.load(backend) && reloaded.has(1, digest));
    backend.fail_write = true;
    CHECK(reloaded.remove(backend, 1, digest) == FAILED && reloaded.has(1, digest));
    backend.fail_write = false;
    CHECK(reloaded.remove(backend, 1, digest) == REMOVED && !reloaded.has(1, digest));
    CHECK(!backend.records[0].magic && !backend.records[1].magic);
    CHECK(store.load(backend) && !store.has(1, digest));
    // Same-sized releases with different content are independent favourites.
    CHECK(store.add(backend, 1, digest, "/one.fwsc") == SAVED);
    CHECK(store.add(backend, 1, other, "/one.fwsc") == SAVED);
    CHECK(store.remove(backend, 1, other) == REMOVED && store.has(1, digest));
    CHECK(store.remove(backend, 1, digest) == REMOVED);
    for (uint8_t i = 0; i < MAX_FAVOURITES; ++i) {
        uint8_t key[32] = {i};
        CHECK(store.add(backend, 1, key) == SAVED);
    }
    CHECK(store.add(backend, 1, digest) == FULL);
    uint8_t first[32] = {};
    CHECK(store.remove(backend, 1, first) == REMOVED);
    CHECK(store.add(backend, 1, digest) == SAVED);
    backend.records[0].magic = 1;
    CHECK(!store.load(backend) && !store.ready() && !store.has(1, digest));
    CHECK(store.add(backend, 1, digest) == FAILED);
    backend.fail_read = true;
    CHECK(!store.load(backend));
    return true;
}

bool favourite_digest_cache_lifetime() {
    using namespace firmware_favourites;
    DigestCache cache;
    sdreadonly::CatalogEntry entry{};
    strcpy(entry.path, "/one.fwsc");
    entry.size = 1234;
    uint8_t digest[32] = {42}, replacement[32] = {7}, out[32] = {};
    cache.clear(5);
    CHECK(!cache.get(5, entry, out));
    cache.put(5, entry, digest);
    CHECK(cache.get(5, entry, out) && memcmp(out, digest, sizeof out) == 0);
    CHECK(!cache.get(6, entry, out));
    auto different = entry;
    ++different.size;
    CHECK(!cache.get(5, different, out));
    strcpy(different.path, "/two.fwsc");
    different.size = entry.size;
    CHECK(!cache.get(5, different, out));
    cache.put(5, entry, replacement);
    CHECK(cache.get(5, entry, out) && memcmp(out, replacement, sizeof out) == 0);
    cache.forget(entry);
    CHECK(!cache.get(5, entry, out));
    for (uint16_t i = 0; i < DigestCache::CAPACITY; ++i) {
        snprintf(entry.path, sizeof entry.path, "/file-%u.fwsc", static_cast<unsigned>(i));
        cache.put(5, entry, digest);
    }
    strcpy(different.path, "/overflow.fwsc");
    cache.put(5, different, replacement);
    CHECK(!cache.get(5, different, out));
    CHECK(cache.get(5, entry, out));
    cache.put(6, different, replacement);
    CHECK(!cache.get(5, entry, out) && !cache.get(6, entry, out));
    CHECK(cache.get(6, different, out));
    cache.clear(6);
    CHECK(!cache.get(6, different, out));
    return true;
}

bool favourite_hub_candidate_collisions() {
    using namespace firmware_favourites;
    FavouriteBackend backend;
    Store store;
    CHECK(store.load(backend));
    const char first[] = "2a00000000000000000000000000000000000000000000000000000000000000";
    const char alias[] = "2A00000000000000000000000000000000000000000000000000000000000000";
    const char collision[] = "2a01000000000000000000000000000000000000000000000000000000000000";
    const char other[] = "2b00000000000000000000000000000000000000000000000000000000000000";
    CHECK(candidate_bucket(first) == candidate_bucket(alias));
    CHECK(candidate_bucket(first) == candidate_bucket(collision));
    CHECK(candidate_bucket(first) != candidate_bucket(other));
    uint8_t digest[32];
    CHECK(parse_digest(first, digest) && store.add(backend, 42, digest) == SAVED);
    CHECK(store.has_hex(42, first) && store.has_hex(42, alias));
    CHECK(!store.has_hex(42, collision) && !store.has_hex(43, first));
    CHECK(store.remove(backend, 42, digest) == REMOVED);
    CHECK(!store.has_hex(42, alias));
    return true;
}

// Fixture sizes stand in for distinct file bytes. The production predicate
// hashes size candidates; this checks pre-retention filtering and row mapping.
bool fixture_favourite(void *context, const sdreadonly::CatalogEntry &entry) {
    uint8_t key[32] = {static_cast<uint8_t>(entry.size)};
    return static_cast<const firmware_favourites::Store *>(context)->has(entry.size, key);
}

bool favourites_filter_before_catalogue_capacity() {
    using namespace firmware_favourites;
    FakeFilesystem fs;
    std::vector<FakeFilesystem::ListedEntry> entries;
    for (int i = 0; i < 55; ++i) {
        char name[24];
        snprintf(name, sizeof name, "package-%02d.fwsc", i);
        entries.push_back({name, static_cast<uint64_t>(i + 1)});
    }
    fs.directories.push_back(root("/", std::move(entries)));
    FavouriteBackend backend;
    Store store;
    CHECK(store.load(backend));
    uint8_t early[32] = {1}, late[32] = {55}, missing[32] = {56};
    CHECK(store.add(backend, 1, early, "/package-00.fwsc") == SAVED);
    CHECK(store.add(backend, 55, late) == SAVED);
    CHECK(store.add(backend, 56, missing) == SAVED);
    sdreadonly::FirmwareCatalog catalog;
    sdreadonly::CatalogOptions options;
    options.filters = sdreadonly::FILTER_FWSC;
    catalog.scan(fs, options);
    CHECK(catalog.count() == 48);
    bool marked[sdreadonly::MAX_CATALOG_ENTRIES] = {true};
    sd_firmware_browser_ui::CatalogView view{&catalog, options.filters, marked, false};
    CHECK(sd_firmware_browser_ui::is_favourite(view, catalog.entry(0)));
    CHECK(!sd_firmware_browser_ui::is_favourite(view, catalog.entry(1)));
    const sd_firmware_browser_ui::CatalogView inspector{&catalog, options.filters};
    CHECK(!sd_firmware_browser_ui::is_favourite(inspector, catalog.entry(0)));
    options.include_entry = fixture_favourite;
    options.include_context = &store;
    catalog.scan(fs, options);
    CHECK(catalog.count() == 2 && !catalog.report().capacity_exhausted);
    CHECK(strcmp(catalog.entry(1).path, "/package-54.fwsc") == 0);
    auto state = sd_firmware_browser_ui::initial_state(view, 1);
    CHECK(store.remove(backend, 55, late) == REMOVED);
    catalog.scan(fs, options);
    state = sd_firmware_browser_ui::initial_state(view, state.selection);
    CHECK(state.selection == 0 && catalog.count() == 1);
    CHECK(store.remove(backend, 1, early) == REMOVED);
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
    // The page-aware installer can switch back to Show All while preserving a
    // favourite beyond the first page. Non-favourites must not imply pages
    // in the filtered view.
    CHECK(store.add(backend, 55, late) == SAVED);
    sdreadonly::CatalogPage page;
    const auto scan = [&](const sdreadonly::CatalogOptions &o) { catalog.scan(fs, o); };
    const sd_firmware_browser_ui::CatalogView paged_view{
        &catalog, options.filters, nullptr, false, nullptr, &page};
    options.include_entry = fixture_favourite;
    options.include_context = &store;
    page.first(catalog, options, scan, "/package-54.fwsc");
    CHECK(catalog.count() == 1 && !page.has_previous() && !page.has_next());
    CHECK(strcmp(catalog.entry(0).path, "/package-54.fwsc") == 0);
    options.include_entry = nullptr;
    options.include_context = nullptr;
    page.first(catalog, options, scan, "/package-54.fwsc");
    CHECK(catalog.count() == 1 && page.has_previous() && !page.has_next());
    state = sd_firmware_browser_ui::initial_state(paged_view);
    CHECK(sd_firmware_browser_ui::restore_path(&state, paged_view, "/package-54.fwsc"));
    options.include_entry = fixture_favourite;
    options.include_context = &store;
    page.first(catalog, options, scan, "/package-54.fwsc");
    CHECK(store.remove(backend, 55, late) == REMOVED);
    CHECK(!page.refresh(catalog, options, scan));
    CHECK(catalog.count() == 0 && !page.has_previous() && !page.has_next());
    CHECK(fs.open_read_calls == 0 && fs.mutation_calls == 0);
    return true;
}

bool category_icons_fit_and_favourites_override() {
    using namespace ui_present;
    CHECK(firmware_category_ui::ICON_CELL == 14);
    struct Kind { const char *name; ListIcon icon; };
    const Kind kinds[] = {{"synth", ICON_SYNTH}, {"groove", ICON_GROOVEBOX},
        {"drums", ICON_DRUMS}, {"tracker", ICON_TRACKER}, {"chords", ICON_CHORDS},
        {"dev", ICON_TOOLS}, {"other", ICON_CATEGORY_CHIP}};
    for (size_t i = 0; i < sizeof kinds / sizeof kinds[0]; ++i) {
        CHECK(firmware_category_ui::kind_icon(kinds[i].name) == kinds[i].icon);
        CHECK(firmware_category_ui::row_icon(kinds[i].icon, true) == ICON_FAVOURITE);
        CHECK(firmware_category_ui::row_icon(kinds[i].icon, false) == kinds[i].icon);
        const uint8_t *mask = firmware_category_ui::icon_mask(kinds[i].icon);
        CHECK(mask);
        bool solid = false, clear = false, antialiased = false;
        for (uint8_t row = 0; row < 14; ++row) {
            for (uint8_t col = 0; col < 14; ++col) {
                const uint8_t alpha = firmware_category_ui::icon_coverage(mask, row, col);
                solid |= alpha >= 12;
                clear |= alpha == 0;
                antialiased |= alpha > 0 && alpha < 15;
            }
        }
        CHECK(solid && clear && antialiased);
        CHECK(firmware_category_ui::icon_coverage(mask, 14, 0) == 0);
        CHECK(firmware_category_ui::icon_coverage(mask, 0, 14) == 0);
        for (size_t j = 0; j < i; ++j)
            CHECK(memcmp(mask, firmware_category_ui::icon_mask(kinds[j].icon),
                         firmware_category_ui::ICON_MASK_BYTES) != 0);
    }
    CHECK(firmware_category_ui::kind_icon("SYNTH") == ICON_SYNTH);
    CHECK(firmware_category_ui::kind_icon("other") == ICON_CATEGORY_CHIP);
    CHECK(firmware_category_ui::kind_icon(nullptr) == ICON_CATEGORY_CHIP);
    CHECK(!firmware_category_ui::icon_mask(ICON_FAVOURITE));
    FakeFilesystem fs;
    fs.directories.push_back(root("/", {{"one.fwsc", 123, false, true}, {"two.fwsc", 456, false, true}}));
    sdreadonly::FirmwareCatalog catalog;
    catalog.scan(fs);
    CHECK(catalog.count() == 2);
    ListIcon icons[] = {ICON_SYNTH, ICON_DRUMS};
    bool starred[] = {true, false};
    const sd_firmware_browser_ui::CatalogView view{&catalog, sdreadonly::FILTER_FWSC, starred, false, icons};
    CHECK(sd_firmware_browser_ui::row_icon(view, catalog.entry(0)) == ICON_FAVOURITE);
    CHECK(sd_firmware_browser_ui::row_icon(view, catalog.entry(1)) == ICON_DRUMS);
    starred[0] = false;
    CHECK(sd_firmware_browser_ui::row_icon(view, catalog.entry(0)) == ICON_SYNTH);
    const sd_firmware_browser_ui::CatalogView inspector{&catalog, sdreadonly::FILTER_INSPECTOR};
    CHECK(sd_firmware_browser_ui::row_icon(inspector, catalog.entry(0)) == ICON_FIRMWARE);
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
    run("both installers scroll across multiple bounded pages", installer_pages_scroll_in_both_directions);
    run("session index scrolls both installers without SD rescans", session_index_scrolls_without_sd_rescan);
    run("session index metadata, favourites and deletion invalidation", session_index_metadata_and_invalidation);
    run("session index overflow preserves live fallback", session_index_overflow_preserves_live_page);
    run("installer page anchors and deletion refresh", installer_page_anchor_and_rescan_after_deletion);
    run("favourite storage, reload, capacity and write failures", favourite_storage_and_failure);
    run("favourite digest cache lifetime and capacity", favourite_digest_cache_lifetime);
    run("Hub favourite candidate collisions", favourite_hub_candidate_collisions);
    run("favourites filter before catalogue capacity", favourites_filter_before_catalogue_capacity);
    run("category icon bounds and favourite precedence", category_icons_fit_and_favourites_override);
    run("catalog owner supports scoped browser storage", catalog_owner_supports_scoped_browser_storage);
    run("retry path retained and selected without opening", retry_path_is_retained_and_selected_without_opening);
    printf("sizeof(CatalogEntry)=%zu sizeof(FirmwareCatalog)=%zu sizeof(TestStream)=%zu\n",
           sizeof(sdreadonly::CatalogEntry), sizeof(sdreadonly::FirmwareCatalog), sizeof(TestStream));
    printf("%d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}