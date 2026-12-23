#pragma once

#include <string.h>
#include <strings.h>

#include "firmware_category_ui.h"
#include "hub_catalog.h"
#include "hub_security.h"
#include "sd_readonly_core.h"

namespace firmware_category_ui {

// Read-only decoration for the retained SD list. Same case-insensitive
// filename and exact size rules as the existing Hub "On SD" hint. Conflicting
// catalogue categories deliberately fall back to the generic chip.
class SdHints {
public:
    void invalidate() { complete_ = false; count_ = 0; }

    void prepare(const sdreadonly::FirmwareCatalog &catalog, uint32_t generation) {
        complete_ = false;
        generation_ = generation;
        count_ = catalog.count();
        for (uint16_t i = 0; i < count_; ++i) {
            rows_[i] = Row{};
            const auto &entry = catalog.entry(i);
            memcpy(rows_[i].name, entry.name, sizeof rows_[i].name);
            rows_[i].size = entry.size;
        }
    }

    void observe(const hub_catalog::HubEntry &entry) {
        if (!entry.size || !memchr(entry.pkg, 0, sizeof entry.pkg) ||
            !memchr(entry.kind, 0, sizeof entry.kind)) return;
        // Most Hub records cannot match a retained SD file, avoid processing
        // or comparing names unless an exact size is present.
        bool possible = false;
        for (uint16_t i = 0; i < count_; ++i)
            if (rows_[i].size == entry.size) { possible = true; break; }
        if (!possible) return;
        char name[sizeof entry.pkg];
        if (!hub_security::safe_firmware_filename(entry.pkg, name, sizeof name)) return;
        const auto icon = kind_icon(entry.kind);
        for (uint16_t i = 0; i < count_; ++i) {
            auto &row = rows_[i];
            if (row.size != entry.size || strcasecmp(row.name, name) != 0) continue;
            if (!row.seen) { row.icon = icon; row.seen = true; }
            else if (row.icon != icon) row.conflict = true;
        }
    }

    void finish(bool success) {
        if (!success) {
            for (uint16_t i = 0; i < count_; ++i) {
                rows_[i].icon = ui_present::ICON_CATEGORY_CHIP;
                rows_[i].conflict = true;
            }
        }
        complete_ = true;
    }

    // Reuse hints when switching back from a favourites-only view. If any new
    // retained filename appears, refresh all rows in one catalogue pass.
    bool copy(const sdreadonly::FirmwareCatalog &catalog, uint32_t generation,
              ui_present::ListIcon *output) const {
        if (!complete_ || generation != generation_ || !output) return false;
        for (uint16_t i = 0; i < catalog.count(); ++i) {
            const auto &entry = catalog.entry(i);
            bool found = false;
            for (uint16_t j = 0; j < count_; ++j) {
                const auto &row = rows_[j];
                if (row.size != entry.size || strcasecmp(row.name, entry.name) != 0) continue;
                output[i] = row.conflict ? ui_present::ICON_CATEGORY_CHIP : row.icon;
                found = true;
                break;
            }
            if (!found) return false;
        }
        return true;
    }

private:
    struct Row {
        char name[sdreadonly::MAX_CATALOG_NAME] = {};
        uint32_t size = 0;
        ui_present::ListIcon icon = ui_present::ICON_CATEGORY_CHIP;
        bool seen = false;
        bool conflict = false;
    };
    Row rows_[sdreadonly::MAX_CATALOG_ENTRIES] = {};
    uint16_t count_ = 0;
    uint32_t generation_ = 0;
    bool complete_ = false;
};
static_assert(sizeof(SdHints) <= 5100, "Bounded optional SD icon hints");
}  // namespace firmware_category_ui
