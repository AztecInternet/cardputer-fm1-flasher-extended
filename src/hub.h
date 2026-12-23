// Wi-Fi Firmware Hub client for M5Stack Cardputer ADV.
// Fetches the open-source FM-1 catalog from https://thefirmwarehub.com/catalog.json,
// filters by hardware chip compatibility (0xB36014 new vs 0x856014 old),
// downloads .fwsc packages to /fm1/firmware/ with SHA-256 verification,
// and hands off directly to the FM-1 flasher.
#pragma once

#include "backup_metadata.h"

namespace firmware_category_ui { class SdHints; }
namespace hub_catalog { struct HubEntry; }

namespace hub {

// Resume at categories after the USB-reset restart, without fetching a catalogue.
void run(bool resume_after_install = false);
// Exact cached-catalogue SHA-256 lookup for descriptive firmware naming only.
// It grants no installation authority and performs no network request.
bool lookup_package_identity(const char *sha256, backup_metadata::Identity *identity);
// Read-only metadata hints for SD category icons. Never mounts, repairs,
// downloads or grants installation authority.
bool read_sd_category_hints(firmware_category_ui::SdHints &hints,
                            void (*service)(void *) = nullptr, void *context = nullptr);
// Same validated read-only pass, with a consumer for session-wide hints.
bool read_sd_category_entries(void (*observe)(void *, const hub_catalog::HubEntry &),
                              void *observer_context,
                              void (*service)(void *) = nullptr, void *context = nullptr);

}  // namespace hub
