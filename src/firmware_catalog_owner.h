#pragma once

#include <new>

#include "sd_readonly_core.h"

namespace sdreadonly {

static_assert(sizeof(FirmwareCatalog) == 11160,
              "FirmwareCatalog size changed; re-evaluate browser RAM lifetime and Hub headroom");

// FirmwareCatalog is intentionally large and is only needed while an SD browser
// is active. This owner keeps it off permanent static storage and guarantees
// release on every return path without putting the catalogue on the loop stack.
class FirmwareCatalogOwner {
public:
    FirmwareCatalogOwner() : catalog_(new (std::nothrow) FirmwareCatalog) {}
    ~FirmwareCatalogOwner() { delete catalog_; }

    FirmwareCatalogOwner(const FirmwareCatalogOwner &) = delete;
    FirmwareCatalogOwner &operator=(const FirmwareCatalogOwner &) = delete;
    FirmwareCatalogOwner(FirmwareCatalogOwner &&) = delete;
    FirmwareCatalogOwner &operator=(FirmwareCatalogOwner &&) = delete;

    explicit operator bool() const { return catalog_ != nullptr; }
    FirmwareCatalog &get() { return *catalog_; }
    const FirmwareCatalog &get() const { return *catalog_; }

private:
    FirmwareCatalog *catalog_ = nullptr;
};

}  // namespace sdreadonly