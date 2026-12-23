// Bounded, policy-neutral read-only SD stream and firmware-file catalog logic.
// This header has no Arduino dependency so the safety-critical bounds and
// filtering behavior can be exercised by host tests.
#pragma once

#include <ctype.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "fw_file.h"

namespace sdreadonly {

using CancelCallback = bool (*)(void *context);

enum class StreamStatus : uint8_t {
    OK = 0,
    NOT_OPEN,
    OPEN_FAILED,
    FILE_TOO_LARGE,
    INVALID_ARGUMENT,
    OUT_OF_BOUNDS,
    SEEK_FAILED,
    SHORT_READ,
    CANCELLED,
};

// FileSystem must provide File and open_read(path, File *). File must provide
// valid(), size(), seek(), read() and close(). No write operation is required or
// exposed by this type.
template <typename FileSystem>
class BasicSdFileStream : public fw::Stream {
public:
    using File = typename FileSystem::File;

    explicit BasicSdFileStream(FileSystem &filesystem) : filesystem_(filesystem) {}
    ~BasicSdFileStream() override { close(); }

    BasicSdFileStream(const BasicSdFileStream &) = delete;
    BasicSdFileStream &operator=(const BasicSdFileStream &) = delete;
    BasicSdFileStream(BasicSdFileStream &&) = delete;
    BasicSdFileStream &operator=(BasicSdFileStream &&) = delete;

    bool open(const char *path) {
        close();
        if (!path || !path[0] || !filesystem_.open_read(path, &file_) || !file_.valid()) {
            file_.close();
            reset(StreamStatus::OPEN_FAILED);
            return false;
        }
        const uint64_t file_size = file_.size();
        if (file_size > UINT32_MAX) {
            file_.close();
            reset(StreamStatus::FILE_TOO_LARGE);
            return false;
        }
        size = static_cast<uint32_t>(file_size);
        open_ = true;
        status_ = StreamStatus::OK;
        return true;
    }

    void close() {
        file_.close();
        reset(StreamStatus::OK);
    }

    bool is_open() const { return open_; }
    StreamStatus status() const { return status_; }
    bool cancelled() const { return status_ == StreamStatus::CANCELLED; }

    bool current_size(uint32_t *out) {
        if (!out) return fail(StreamStatus::INVALID_ARGUMENT);
        if (!open_ || !file_.valid()) return fail(StreamStatus::NOT_OPEN);
        const uint64_t file_size = file_.size();
        if (file_size > UINT32_MAX) return fail(StreamStatus::FILE_TOO_LARGE);
        *out = static_cast<uint32_t>(file_size);
        status_ = StreamStatus::OK;
        return true;
    }

    uint32_t source_revision() const override { return revision_; }

    void set_cancel_callback(CancelCallback callback, void *context = nullptr) {
        cancel_callback_ = callback;
        cancel_context_ = context;
    }

    void clear_cancel_callback() {
        cancel_callback_ = nullptr;
        cancel_context_ = nullptr;
    }

    bool read_at(uint32_t offset, uint8_t *buffer, size_t length) override {
        if (!open_ || !file_.valid()) return fail(StreamStatus::NOT_OPEN);
        if (length > 0 && !buffer) return fail(StreamStatus::INVALID_ARGUMENT);
        if (offset > size || length > static_cast<size_t>(size - offset)) {
            return fail(StreamStatus::OUT_OF_BOUNDS);
        }
        if (poll_cancel()) return fail(StreamStatus::CANCELLED);
        if (length == 0) {
            status_ = StreamStatus::OK;
            return true;
        }
        if (!file_.seek(offset)) return fail(StreamStatus::SEEK_FAILED);
        if (poll_cancel()) return fail(StreamStatus::CANCELLED);
        const size_t read_count = file_.read(buffer, length);
        if (read_count != length) return fail(StreamStatus::SHORT_READ);
        status_ = StreamStatus::OK;
        return true;
    }

private:
    bool poll_cancel() const { return cancel_callback_ && cancel_callback_(cancel_context_); }

    bool fail(StreamStatus status) {
        status_ = status;
        return false;
    }

    void reset(StreamStatus status) {
        ++revision_;
        if (revision_ == 0) ++revision_;
        size = 0;
        open_ = false;
        status_ = status;
    }

    FileSystem &filesystem_;
    File file_{};
    CancelCallback cancel_callback_ = nullptr;
    void *cancel_context_ = nullptr;
    StreamStatus status_ = StreamStatus::OK;
    bool open_ = false;
    uint32_t revision_ = 0;
};

static constexpr uint16_t MAX_CATALOG_ENTRIES = 48;
static constexpr size_t MAX_CATALOG_PATH = 128;
static constexpr size_t MAX_CATALOG_NAME = 96;
static constexpr uint32_t DEFAULT_MAX_INSPECTION_SIZE = 16u * 1024u * 1024u;

enum ExtensionHint : uint8_t {
    EXTENSION_FWSC = 1u << 0,
    EXTENSION_UFW = 1u << 1,
    EXTENSION_BIN = 1u << 2,
    EXTENSION_OTHER = 1u << 3,
};

using FilterMask = uint8_t;
static constexpr FilterMask FILTER_FWSC = EXTENSION_FWSC;
static constexpr FilterMask FILTER_UFW = EXTENSION_UFW;
static constexpr FilterMask FILTER_BIN = EXTENSION_BIN;
static constexpr FilterMask FILTER_OTHER = EXTENSION_OTHER;
static constexpr FilterMask FILTER_INSPECTOR = FILTER_FWSC | FILTER_UFW | FILTER_BIN | FILTER_OTHER;

enum class DirectoryStatus : uint8_t {
    OK = 0,
    NOT_FOUND,
    INACCESSIBLE,
};

struct DirectoryEntry {
    const char *name = nullptr;
    uint64_t size = 0;
    bool is_directory = false;
    bool accessible = true;
};

using DirectoryVisitor = bool (*)(void *context, const DirectoryEntry &entry);

struct CatalogEntry {
    char path[MAX_CATALOG_PATH] = {};
    char name[MAX_CATALOG_NAME] = {};
    uint32_t size = 0;
    ExtensionHint extension = EXTENSION_OTHER;
    uint8_t root_index = 0;
};

struct CatalogReport {
    uint16_t accepted = 0;
    uint16_t duplicate_paths = 0;
    uint16_t hidden_files = 0;
    uint16_t directories = 0;
    uint16_t inaccessible_entries = 0;
    uint16_t missing_roots = 0;
    uint16_t inaccessible_roots = 0;
    uint16_t over_size_limit = 0;
    uint16_t over_uint32 = 0;
    uint16_t overlong_paths = 0;
    bool capacity_exhausted = false;
    // An otherwise eligible path was excluded by the page boundary.
    bool boundary_excluded = false;
};

struct CatalogOptions {
    FilterMask filters = FILTER_INSPECTOR;
    uint32_t maximum_size = DEFAULT_MAX_INSPECTION_SIZE;
    // Optional exclusive lexicographic cursor used for bounded catalogue pages.
    // Matching paths before this value are ignored; equality is excluded
    // unless the caller explicitly requests an inclusive anchor.
    const char *after_path = nullptr;
    bool include_after_path = false;  // Inclusive anchor for rescanning a page.
    // The reverse-page equivalent. Matching paths at or after this value are
    // ignored, and the greatest matching paths are retained when requested.
    const char *before_path = nullptr;
    bool retain_largest = false;
    // A retry can keep one exact, otherwise eligible file in the bounded list.
    // Never bypass directory, extension, size or paging filters.
    const char *preferred_path = nullptr;
    // Optional read-only eligibility predicate, applied before bounded retention.
    bool (*include_entry)(void *, const CatalogEntry &) = nullptr;
    void *include_context = nullptr;
};

class FirmwareCatalog {
public:
    void clear() {
        count_ = 0;
        report_ = CatalogReport{};
        for (uint16_t i = 0; i < MAX_CATALOG_ENTRIES; ++i) entries_[i] = CatalogEntry{};
    }

    uint16_t count() const { return count_; }
    const CatalogEntry &entry(uint16_t index) const { return entries_[index]; }
    const CatalogReport &report() const { return report_; }

    // FileSystem must provide scan_directory(root, visitor, context), returning
    // DirectoryStatus. Scanning is non-recursive. Retaining the lexicographically
    // smallest 48 paths makes the result deterministic without unbounded storage.
    template <typename FileSystem>
    void scan(FileSystem &filesystem, const CatalogOptions &options = CatalogOptions{}) {
        clear();
        ScanContext context{this, &options, nullptr, 0};
        static constexpr const char *ROOTS[] = {"/fm1/firmware", "/fm1", "/"};
        for (uint8_t i = 0; i < sizeof(ROOTS) / sizeof(ROOTS[0]); ++i) {
            context.root = ROOTS[i];
            context.root_index = i;
            const DirectoryStatus status = filesystem.scan_directory(ROOTS[i], visit_entry, &context);
            if (status == DirectoryStatus::NOT_FOUND) {
                increment(report_.missing_roots);
            } else if (status == DirectoryStatus::INACCESSIBLE) {
                increment(report_.inaccessible_roots);
            }
        }
        sort_entries();
        report_.accepted = count_;
    }

private:
    struct ScanContext {
        FirmwareCatalog *catalog;
        const CatalogOptions *options;
        const char *root;
        uint8_t root_index;
    };

    static void increment(uint16_t &value) {
        if (value != UINT16_MAX) ++value;
    }

    static bool ends_with_ci(const char *value, const char *suffix) {
        const size_t value_length = strlen(value);
        const size_t suffix_length = strlen(suffix);
        if (value_length < suffix_length) return false;
        const char *at = value + value_length - suffix_length;
        for (size_t i = 0; i < suffix_length; ++i) {
            if (tolower(static_cast<unsigned char>(at[i])) !=
                tolower(static_cast<unsigned char>(suffix[i]))) return false;
        }
        return true;
    }

    static ExtensionHint extension_hint(const char *name) {
        if (ends_with_ci(name, ".fwsc")) return EXTENSION_FWSC;
        if (ends_with_ci(name, ".ufw")) return EXTENSION_UFW;
        if (ends_with_ci(name, ".bin")) return EXTENSION_BIN;
        return EXTENSION_OTHER;
    }

    static const char *base_name(const char *name) {
        const char *slash = strrchr(name, '/');
        return slash ? slash + 1 : name;
    }

    static bool build_path(const char *root, const char *name, char *path, size_t path_capacity) {
        const char *base = base_name(name);
        const size_t root_length = strlen(root);
        const size_t base_length = strlen(base);
        const bool root_is_slash = root_length == 1 && root[0] == '/';
        const size_t required = root_length + (root_is_slash ? 0u : 1u) + base_length + 1u;
        if (required > path_capacity) return false;
        memcpy(path, root, root_length);
        size_t at = root_length;
        if (!root_is_slash) path[at++] = '/';
        memcpy(path + at, base, base_length + 1);
        return true;
    }

    static bool visit_entry(void *opaque, const DirectoryEntry &entry) {
        ScanContext &context = *static_cast<ScanContext *>(opaque);
        context.catalog->consider(context, entry);
        return true;
    }

    void consider(const ScanContext &context, const DirectoryEntry &source) {
        if (!source.accessible || !source.name) {
            increment(report_.inaccessible_entries);
            return;
        }
        if (source.is_directory) {
            increment(report_.directories);
            return;
        }
        const char *base = base_name(source.name);
        if (!base[0] || base[0] == '.') {
            increment(report_.hidden_files);
            return;
        }
        const ExtensionHint extension = extension_hint(base);
        if ((context.options->filters & static_cast<FilterMask>(extension)) == 0) return;
        if (source.size > UINT32_MAX) {
            increment(report_.over_uint32);
            return;
        }
        if (source.size > context.options->maximum_size) {
            increment(report_.over_size_limit);
            return;
        }
        if (strlen(base) + 1 > MAX_CATALOG_NAME) {
            increment(report_.overlong_paths);
            return;
        }

        CatalogEntry candidate;
        if (!build_path(context.root, source.name, candidate.path, sizeof(candidate.path))) {
            increment(report_.overlong_paths);
            return;
        }
        memcpy(candidate.name, base, strlen(base) + 1);
        candidate.size = static_cast<uint32_t>(source.size);
        candidate.extension = extension;
        candidate.root_index = context.root_index;
        if (context.options->include_entry &&
            !context.options->include_entry(context.options->include_context, candidate)) return;
        if (context.options->after_path && context.options->after_path[0]) {
            const int order = strcmp(candidate.path, context.options->after_path);
            if (order < 0 || (order == 0 && !context.options->include_after_path)) {
                report_.boundary_excluded = true;
                return;
            }
        }
        if (context.options->before_path && context.options->before_path[0] &&
            strcmp(candidate.path, context.options->before_path) >= 0) {
            report_.boundary_excluded = true;
            return;
        }

        for (uint16_t i = 0; i < count_; ++i) {
            if (strcmp(entries_[i].path, candidate.path) == 0) {
                increment(report_.duplicate_paths);
                return;
            }
        }
        if (count_ < MAX_CATALOG_ENTRIES) {
            entries_[count_++] = candidate;
            return;
        }

        report_.capacity_exhausted = true;
        const char *preferred = context.options->preferred_path;
        uint16_t boundary = count_;
        for (uint16_t i = 0; i < count_; ++i) {
            if (preferred && strcmp(entries_[i].path, preferred) == 0) continue;
            if (boundary == count_) { boundary = i; continue; }
            const int order = strcmp(entries_[boundary].path, entries_[i].path);
            if (context.options->retain_largest ? order > 0 : order < 0) boundary = i;
        }
        if (boundary == count_) return;
        const int order = strcmp(candidate.path, entries_[boundary].path);
        if ((preferred && strcmp(candidate.path, preferred) == 0) ||
            (context.options->retain_largest ? order > 0 : order < 0)) entries_[boundary] = candidate;
    }

    void sort_entries() {
        for (uint16_t i = 1; i < count_; ++i) {
            CatalogEntry value = entries_[i];
            uint16_t at = i;
            while (at > 0 && strcmp(value.path, entries_[at - 1].path) < 0) {
                entries_[at] = entries_[at - 1];
                --at;
            }
            entries_[at] = value;
        }
    }

    CatalogEntry entries_[MAX_CATALOG_ENTRIES] = {};
    CatalogReport report_{};
    uint16_t count_ = 0;
};

}  // namespace sdreadonly