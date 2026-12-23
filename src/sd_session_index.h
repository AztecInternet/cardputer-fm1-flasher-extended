#pragma once

#include <strings.h>

#include "sd_readonly_core.h"
#include "ui_presentation.h"

#ifdef ARDUINO
#include <Arduino.h>
#include <memory>
#include <new>
#endif

namespace sdreadonly {

// Optional, browser-session-only snapshot of eligible paths. Store each path
// once rather than retaining a full CatalogEntry (path AND name) per file.
// If either bound is exceeded, callers keep using the live paged scanner.
// The snapshot contains browsing hints only, not installation authority.
class SessionIndex {
public:
    static constexpr uint16_t CAPACITY = 512;
    static constexpr uint16_t PATH_BYTES = 16u * 1024u;

    bool ready() const { return ready_; }
    uint16_t count() const { return count_; }
    void invalidate() {
        ready_ = false;
        overflow_ = false;
        count_ = used_ = 0;
    }

    // Capture all eligible candidates in the same directory pass that would
    // normally load the requested page. The original predicate and report
    // are preserved, so even overflow leaves a valid live fallback page.
    template <typename Scan>
    bool capture(FirmwareCatalog &catalog, CatalogOptions options, Scan scan) {
        invalidate();
        Capture context{this, options.include_entry, options.include_context};
        options.include_entry = collect;
        options.include_context = &context;
        scan(options);
        ready_ = !overflow_ && !catalog.report().inaccessible_entries &&
                 !catalog.report().inaccessible_roots;
        return ready_;
    }

    // Use the same catalogue filters, path ordering and bounded forward/
    // reverse page selection as the live scanner, but read from RAM only.
    void load_page(FirmwareCatalog &catalog, CatalogOptions options, bool favourites_only = false) {
        options.include_entry = nullptr;
        options.include_context = nullptr;
        favourites_only_ = favourites_only;
        catalog.scan(*this, options);
        favourites_only_ = false;
    }

    DirectoryStatus scan_directory(const char *root, DirectoryVisitor visitor, void *context) const {
        if (!ready_) return DirectoryStatus::INACCESSIBLE;
        static constexpr const char *ROOTS[] = {"/fm1/firmware", "/fm1", "/"};
        uint8_t root_index = 0;
        while (root_index < 3 && strcmp(root, ROOTS[root_index]) != 0) ++root_index;
        if (root_index == 3) return DirectoryStatus::NOT_FOUND;
        for (uint16_t i = 0; i < count_; ++i) {
            const Record &record = rows_[i];
            if (record.root != root_index || (favourites_only_ && !favourite(i))) continue;
            const DirectoryEntry item{base_name(path(i)), record.size, false, true};
            if (!visitor(context, item)) break;
        }
        return DirectoryStatus::OK;
    }

    CatalogEntry entry(uint16_t i) const {
        CatalogEntry result;
        if (i >= count_) return result;
        const Record &record = rows_[i];
        const char *value = path(i);
        const char *name = base_name(value);
        memcpy(result.path, value, strlen(value) + 1);
        memcpy(result.name, name, strlen(name) + 1);
        result.size = record.size;
        result.extension = static_cast<ExtensionHint>(record.extension);
        result.root_index = record.root;
        return result;
    }

    uint16_t find(const CatalogEntry &entry) const {
        for (uint16_t i = 0; i < count_; ++i)
            if (rows_[i].size == entry.size && strcmp(path(i), entry.path) == 0) return i;
        return count_;
    }

    bool position(const CatalogEntry *selected, bool favourites_only,
                  uint16_t *ordinal, uint16_t *total) const {
        if (!ready_ || !ordinal || !total) return false;
        *ordinal = *total = 0;
        bool found = false;
        for (uint16_t i = 0; i < count_; ++i) {
            if (favourites_only && !favourite(i)) continue;
            ++*total;
            if (!selected) continue;
            const int order = strcmp(path(i), selected->path);
            if (order < 0) ++*ordinal;
            else if (order == 0 && rows_[i].size == selected->size) found = true;
        }
        if (found) ++*ordinal;
        return found || (!selected && !*total);
    }

    bool favourite(uint16_t i) const {
        return i < count_ && (rows_[i].flags & FAVOURITE);
    }
    void set_favourite(uint16_t i, bool value) {
        if (i >= count_) return;
        if (value) rows_[i].flags |= FAVOURITE;
        else rows_[i].flags &= static_cast<uint8_t>(~FAVOURITE);
    }

    bool may_match_size(uint32_t size) const {
        for (uint16_t i = 0; i < count_; ++i)
            if (rows_[i].size == size) return true;
        return false;
    }

    // Same exact-size, case-insensitive filename rule as the existing
    // SdHints. Ambiguous catalogue categories use the generic chip.
    void observe_category(const char *name, uint32_t size, ui_present::ListIcon icon) {
        for (uint16_t i = 0; i < count_; ++i) {
            Record &row = rows_[i];
            if (row.size != size || strcasecmp(base_name(path(i)), name) != 0) continue;
            if (!(row.flags & SEEN))
                row.flags = (row.flags & FAVOURITE) | SEEN | static_cast<uint8_t>(icon);
            else if ((row.flags & ICON_MASK) != static_cast<uint8_t>(icon))
                row.flags |= CONFLICT;
        }
    }
    void clear_categories() {
        for (uint16_t i = 0; i < count_; ++i)
            rows_[i].flags = (rows_[i].flags & FAVOURITE) | ui_present::ICON_CATEGORY_CHIP;
    }
    ui_present::ListIcon category(uint16_t i) const {
        return i >= count_ || (rows_[i].flags & CONFLICT) ? ui_present::ICON_CATEGORY_CHIP
            : static_cast<ui_present::ListIcon>(rows_[i].flags & ICON_MASK);
    }

private:
    static constexpr uint8_t ICON_MASK = 0x1f;
    static constexpr uint8_t SEEN = 0x20;
    static constexpr uint8_t CONFLICT = 0x40;
    static constexpr uint8_t FAVOURITE = 0x80;
    static_assert(ui_present::ICON_ALL_CATEGORIES <= ICON_MASK, "Category hint must fit");

    struct Record {
        uint32_t size;
        uint16_t offset;
        uint8_t root;
        uint8_t extension;
        uint8_t flags;
    };
    struct Capture {
        SessionIndex *index;
        bool (*include)(void *, const CatalogEntry &);
        void *context;
    };
    static bool collect(void *opaque, const CatalogEntry &candidate) {
        auto &capture = *static_cast<Capture *>(opaque);
        capture.index->add(candidate);
        return !capture.include || capture.include(capture.context, candidate);
    }
    static const char *base_name(const char *path) {
        const char *slash = strrchr(path, '/');
        return slash ? slash + 1 : path;
    }
    const char *path(uint16_t i) const { return paths_ + rows_[i].offset; }

    void add(const CatalogEntry &entry) {
        if (overflow_) return;
        for (uint16_t i = 0; i < count_; ++i)
            if (strcmp(path(i), entry.path) == 0) return;
        const size_t length = strlen(entry.path) + 1;
        if (count_ >= CAPACITY || length > static_cast<size_t>(PATH_BYTES - used_)) {
            overflow_ = true;
            return;
        }
        memcpy(paths_ + used_, entry.path, length);
        rows_[count_++] = {entry.size, used_, entry.root_index,
                          static_cast<uint8_t>(entry.extension), ui_present::ICON_CATEGORY_CHIP};
        used_ += static_cast<uint16_t>(length);
    }

    Record rows_[CAPACITY] = {};
    char paths_[PATH_BYTES] = {};
    uint16_t count_ = 0;
    uint16_t used_ = 0;
    bool ready_ = false;
    bool overflow_ = false;
    bool favourites_only_ = false;
};

static_assert(sizeof(SessionIndex) <= 23u * 1024u, "Bounded optional browser index");

#ifdef ARDUINO
inline std::unique_ptr<SessionIndex> make_session_index() {
    // Leave space for the SD/FAT operations and the Hub's 8-record read
    // buffer. Allocation failure/fragmentation merely selects live paging.
    if (ESP.getFreeHeap() < sizeof(SessionIndex) + 16u * 1024u ||
        ESP.getMaxAllocHeap() < sizeof(SessionIndex)) return {};
    std::unique_ptr<SessionIndex> index(new (std::nothrow) SessionIndex);
    if (index && ESP.getMaxAllocHeap() < 6u * 1024u) index.reset();
    return index;
}
#endif

}  // namespace sdreadonly
