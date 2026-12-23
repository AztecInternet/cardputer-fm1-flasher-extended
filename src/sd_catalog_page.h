#pragma once

#include "sd_readonly_core.h"

namespace sdreadonly {

// One retained catalogue, with exact forward/reverse boundaries. The cursor
// is copied before scanning because a scan replaces all of the retained rows.
class CatalogPage {
public:
    bool has_previous() const { return previous_; }
    bool has_next() const { return next_; }

    template <typename Scan>
    void first(FirmwareCatalog &catalog, CatalogOptions options, Scan scan,
               const char *preferred_path = nullptr) {
        char preferred[MAX_CATALOG_PATH] = {};
        if (preferred_path && strlen(preferred_path) < sizeof preferred)
            copy_path(preferred, preferred_path);
        load(catalog, options, scan, FIRST, nullptr);
        if (!preferred[0] || !next_) return;
        for (uint16_t i = 0; i < catalog.count(); ++i)
            if (strcmp(catalog.entry(i).path, preferred) == 0) return;

        // A retry/filter change can start at a later exact path without
        // displacing a different file from an otherwise contiguous page.
        load(catalog, options, scan, ANCHOR, preferred);
        if (!catalog.count() || strcmp(catalog.entry(0).path, preferred) != 0)
            load(catalog, options, scan, FIRST, nullptr);
    }

    template <typename Scan>
    bool move(FirmwareCatalog &catalog, CatalogOptions options, Scan scan, bool previous) {
        if (!catalog.count() || !(previous ? previous_ : next_)) return false;
        char first_path[MAX_CATALOG_PATH];
        char boundary[MAX_CATALOG_PATH];
        copy_path(first_path, catalog.entry(0).path);
        copy_path(boundary, catalog.entry(previous ? 0 : catalog.count() - 1).path);
        load(catalog, options, scan, previous ? BEFORE : AFTER, boundary);
        if (catalog.count()) return true;

        // A file may have disappeared since the preceding directory scan.
        // Restore a nonempty page where possible instead of stranding the UI.
        refresh_from(catalog, options, scan, first_path);
        return false;
    }

    // Refresh the current page after a deletion or other list change.
    // True means the former page vanished and selection should move to the
    // last row of the preceding page.
    template <typename Scan>
    bool refresh(FirmwareCatalog &catalog, CatalogOptions options, Scan scan) {
        if (!catalog.count()) {
            first(catalog, options, scan);
            return false;
        }
        char first_path[MAX_CATALOG_PATH];
        copy_path(first_path, catalog.entry(0).path);
        return refresh_from(catalog, options, scan, first_path);
    }

private:
    enum Direction { FIRST, AFTER, BEFORE, ANCHOR };

    static void copy_path(char (&destination)[MAX_CATALOG_PATH], const char *source) {
        memcpy(destination, source, strlen(source) + 1);
    }

    template <typename Scan>
    void load(FirmwareCatalog &catalog, CatalogOptions options, Scan scan,
              Direction direction, const char *boundary) {
        options.preferred_path = nullptr;
        options.after_path = direction == AFTER || direction == ANCHOR ? boundary : nullptr;
        options.include_after_path = direction == ANCHOR;
        options.before_path = direction == BEFORE ? boundary : nullptr;
        options.retain_largest = direction == BEFORE;
        scan(options);
        previous_ = direction == BEFORE ? catalog.report().capacity_exhausted
                                        : catalog.report().boundary_excluded;
        next_ = direction == BEFORE ? catalog.report().boundary_excluded
                                    : catalog.report().capacity_exhausted;
    }

    template <typename Scan>
    bool refresh_from(FirmwareCatalog &catalog, CatalogOptions options, Scan scan,
                      const char *first_path) {
        load(catalog, options, scan, ANCHOR, first_path);
        if (catalog.count() || !previous_) return false;
        load(catalog, options, scan, BEFORE, first_path);
        return catalog.count() != 0;
    }

    bool previous_ = false;
    bool next_ = false;
};

}  // namespace sdreadonly
