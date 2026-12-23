#include "fm1_installation_ui.h"

#include <Arduino.h>
#include <mbedtls/sha256.h>
#include "catalogue_wait_ui.h"
#include "favourite_digest_cache.h"
#include "sd_category_hints.h"
#include "sd_session_index.h"
#include <memory>
#include <new>
#include <esp_attr.h>
#include <esp_system.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "battery_monitor.h"
#include "battery_protection.h"
#include "firmware_dispatch.h"
#include "firmware_identity.h"
#include "firmware_identity_store.h"
#include "firmware_catalog_owner.h"
#include "firmware_favourites_nvs.h"
#include "fm1pkg_io.h"
#include "fm1_ota_preflight.h"
#include "fm1pkg_profile_registry.h"
#include "help_ui.h"
#include "hub.h"
#include "inspection_presenter.h"
#include "inspector_fonts.h"
#include "installation_log.h"
#include "installation_log_sd.h"
#include "installation_ui.h"
#include "modes.h"
#include "official_legacy_ota_hardware.h"
#include "sd_readonly.h"
#include "sd_firmware_browser_ui.h"
#include "sdcard.h"
#include "uboot_host.h"
#include "ui.h"
#include "ui_presentation.h"
#include "usbkey.h"

namespace fm1_installation_ui {
namespace {

#ifndef APP_VERSION
#define APP_VERSION "not available"
#endif

static fm1_ota_preflight::Workspace workspace;
static constexpr uint32_t COMPLETION_HEADLINE_MAGIC = 0x46314348;  // "F1CH"
RTC_NOINIT_ATTR static uint32_t completion_headline_magic;
RTC_NOINIT_ATTR static uint32_t completion_headline_index;

bool compiled_package_identity(const char *sha256, backup_metadata::Identity *identity) {
    if (identity) *identity = backup_metadata::Identity{};
    if (!identity || !sha256) return false;
    const auto registry = fm1pkg::portable::profile_registry();
    for (size_t i = 0; i < registry.count; ++i) {
        const auto &profile = registry.profiles[i];
        if (!profile.source.expected_sha256_hex ||
            strcasecmp(profile.source.expected_sha256_hex, sha256) != 0) continue;
        const char *name = profile.family_id;
        if (strcmp(name, "SLOOP_FELUCCA") == 0) name = "Sloop";
        else if (strcmp(name, "TRANSITFM1") == 0) name = "Transit";
        else if (strcmp(name, "FELUCCA") == 0) name = "Felucca";
        identity->known = true;
        identity->version_known = profile.release_id && profile.release_id[0];
        snprintf(identity->name, sizeof identity->name, "%s", name);
        snprintf(identity->version, sizeof identity->version, "%s",
                 identity->version_known ? profile.release_id : "");
        return true;
    }
    return false;
}

void package_display_name(const fm1_ota_preflight::PackageReport &package,
                          char *out, size_t capacity) {
    if (!out || capacity == 0) return;
    backup_metadata::Identity identity;
    if (hub::lookup_package_identity(package.package_sha256, &identity) ||
        compiled_package_identity(package.package_sha256, &identity)) {
        snprintf(out, capacity, "%s", identity.name);
        return;
    }
    installation_ui::filename_display_name(package.filename, out, capacity);
}

uint8_t claim_completion_headline() {
    if (completion_headline_magic != COMPLETION_HEADLINE_MAGIC ||
        completion_headline_index >= installation_ui::COMPLETION_HEADLINE_COUNT) {
        completion_headline_magic = COMPLETION_HEADLINE_MAGIC;
        completion_headline_index = 0;
    }
    const uint8_t claimed = static_cast<uint8_t>(completion_headline_index);
    completion_headline_index = installation_ui::next_completion_headline(claimed);
    return claimed;
}

void remember_verified_installation(const fm1_ota_preflight::PackageReport &package,
                                    const official_legacy_ota::Session &session,
                                    installation_log::Recorder *log) {
    if (!session.final_identity_valid()) return;
    backup_metadata::Identity identity;
    const bool described = hub::lookup_package_identity(package.package_sha256, &identity) ||
                           compiled_package_identity(package.package_sha256, &identity);
    if (!described) {
        if (log) log->line(millis(), "Firmware naming evidence",
                           "verified install has no cached descriptive package metadata");
        return;
    }
    firmware_identity::Observation observation;
    observation.identity_valid = true;
    snprintf(observation.raw_identity, sizeof observation.raw_identity, "%s",
             session.final_identity());
    if (session.final_capability_valid()) {
        observation.build_hash_valid = true;
        memcpy(observation.build_hash, session.final_capability().build_hash,
               sizeof observation.build_hash);
    }
    firmware_identity::LearnedRecord record;
    if (!firmware_identity::make_record(observation, identity, &record)) return;
    const bool saved = firmware_identity_store::remember(record);
    if (log) log->line(millis(), "Firmware naming evidence",
                       saved ? "verified installed identity saved for future offline backups"
                             : "verified install completed; descriptive identity record was not saved");
}

struct PreparationDiagnostics {
    uint32_t started_ms = 0;
    fm1_fwsc_package::Stage last_stage = fm1_fwsc_package::STAGE_COMPLETE;
    installation_log::Recorder *log = nullptr;
};

const char *preparation_stage_name(fm1_fwsc_package::Stage stage) {
    switch (stage) {
        case fm1_fwsc_package::STAGE_HEADER: return "Checking file format";
        case fm1_fwsc_package::STAGE_TABLE: return "Checking file structure";
        case fm1_fwsc_package::STAGE_COMPONENTS: return "Checking firmware contents";
        case fm1_fwsc_package::STAGE_PHYSICAL_HASH: return "Checking file integrity";
        case fm1_fwsc_package::STAGE_COMPLETE: return "Firmware file checked";
        default: return "Opening firmware file";
    }
}

void draw_preparation(fm1_fwsc_package::Stage stage) {
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    ui_present::instrument_header("Checking File");
    ui_present::text_center(inspector_fonts::BarlowMedium18, 120, 37,
                            preparation_stage_name(stage), ui_present::COLOR_PALE_ORANGE,
                            ui_present::COLOR_DARK_TEAL);
    ui_present::text_center(inspector_fonts::Barlow15, 120, 64,
                            "No changes to FM-1 yet",
                            ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);
    lcd.fillRect(12, 87, 216, 9, ui_present::COLOR_TEAL_DIVIDER);
    lcd.fillRect(12, 87, 48, 9, ui_present::COLOR_INSTRUMENT_SELECTED);
    ui_present::instrument_action_bar({"BACK", nullptr, nullptr});
    lcd.endWrite();
}

const char *reset_reason_name(esp_reset_reason_t reason) {
    switch (reason) {
        case ESP_RST_BROWNOUT: return "brownout";
        case ESP_RST_TASK_WDT: return "task watchdog";
        case ESP_RST_INT_WDT: return "interrupt watchdog";
        case ESP_RST_PANIC: return "panic";
        case ESP_RST_POWERON: return "power-on";
        case ESP_RST_SW: return "software";
        default: return "other";
    }
}

bool preparation_cancel(void *) {
    const contextual_ui::Input input = contextual_ui::map_key(ui::read_key());
    return input == contextual_ui::INPUT_BACK || input == contextual_ui::INPUT_ACTION_LEFT;
}

void preparation_yield(void *) {
    delay(0);
}

void preparation_checkpoint(void *context, fm1_fwsc_package::Stage stage,
                            uint32_t processed, uint32_t total) {
    PreparationDiagnostics &diagnostics = *static_cast<PreparationDiagnostics *>(context);
    if (stage == diagnostics.last_stage) return;
    diagnostics.last_stage = stage;
    if (diagnostics.log) {
        char event[128];
        snprintf(event, sizeof event, "package validation stage: %s (%lu/%lu)",
                 fm1_fwsc_package::stage_name(stage),
                 static_cast<unsigned long>(processed), static_cast<unsigned long>(total));
        diagnostics.log->queue(millis(), event);
    }
    draw_preparation(stage);
    ulog("FWSC %s: %lu/%lu, %lums, heap %lu, stack %lu",
         fm1_fwsc_package::stage_name(stage),
         static_cast<unsigned long>(processed), static_cast<unsigned long>(total),
         static_cast<unsigned long>(millis() - diagnostics.started_ms),
         static_cast<unsigned long>(ESP.getFreeHeap()),
         static_cast<unsigned long>(uxTaskGetStackHighWaterMark(nullptr)));
}

void wait_back() {
    ui::wait_released();
    while (!ui::read_key()) delay(20);
}

void favourite_error(const char *message) {
    ui::clear_log();
    ui::console("Favourites", ui::ORANGE);
    ulog("%s", message);
    ui::status("Any key: back");
    wait_back();
}

// Sequential SHA-256 for browsing only, with the same mbedTLS implementation
// already used by Hub downloads. Preserve exact byte count and mount checks.
bool read_favourite_digest(const sdreadonly::CatalogEntry &entry, fm1pkg::Digest *digest,
                           catalogue_wait_ui::Screen &loading) {
    const uint32_t generation = sd_mount_generation();
    sdreadonly::ArduinoReadOnlyFile file;
    if (!sdreadonly::read_only_filesystem().open_read(entry.path, &file) ||
        file.size() != entry.size) {
        file.close();
        return false;
    }
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    bool ok = mbedtls_sha256_starts(&sha, 0) == 0;
    uint32_t total = 0;
    auto &buffer = workspace.package.stream.buffer;
    while (ok && total < entry.size) {
        const size_t wanted = entry.size - total < sizeof buffer ? entry.size - total : sizeof buffer;
        ok = file.read(buffer, wanted) == wanted &&
             mbedtls_sha256_update(&sha, buffer, wanted) == 0;
        if (ok) total += static_cast<uint32_t>(wanted);
        loading.service();
        delay(0);
    }
    ok = ok && total == entry.size && file.size() == entry.size &&
         sd_mount_generation() == generation && mbedtls_sha256_finish(&sha, digest->bytes) == 0;
    mbedtls_sha256_free(&sha);
    file.close();
    return ok;
}

struct FavouriteScan {
    firmware_favourites::Store *store = nullptr;
    firmware_favourites::DigestCache *cache = nullptr;
    catalogue_wait_ui::Screen *loading = nullptr;
    bool favourites_only = false;

    bool matches(const sdreadonly::CatalogEntry &entry) {
        loading->service();
        if (!store || !store->may_match_size(entry.size)) return false;
        const uint32_t generation = sd_mount_generation();
        fm1pkg::Digest digest;
        if (!cache || !cache->get(generation, entry, digest.bytes)) {
            if (!read_favourite_digest(entry, &digest, *loading)) return false;
            if (cache) cache->put(generation, entry, digest.bytes);
        }
        return store->has(entry.size, digest.bytes);
    }

    static bool include(void *context, const sdreadonly::CatalogEntry &entry) {
        auto &scan = *static_cast<FavouriteScan *>(context);
        scan.loading->service();
        return !scan.favourites_only || scan.matches(entry);
    }
};

void refresh_index_favourites(sdreadonly::SessionIndex &index, FavouriteScan &scan,
                              uint32_t changed_size = 0) {
    for (uint16_t i = 0; i < index.count(); ++i) {
        const auto candidate = index.entry(i);
        if (!changed_size || candidate.size == changed_size)
            index.set_favourite(i, scan.matches(candidate));
    }
}

void observe_index_category(void *opaque, const hub_catalog::HubEntry &entry) {
    auto &index = *static_cast<sdreadonly::SessionIndex *>(opaque);
    if (!index.may_match_size(entry.size)) return;
    char name[sizeof entry.pkg];
    if (!hub_security::safe_firmware_filename(entry.pkg, name, sizeof name)) return;
    index.observe_category(name, entry.size, firmware_category_ui::kind_icon(entry.kind));
}

bool toggle_favourite(FavouriteScan &scan, firmware_favourites::NvsBackend &backend,
                      const sdreadonly::CatalogEntry &entry) {
    using namespace firmware_favourites;
    if (!scan.store || !scan.store->ready()) {
        favourite_error("Favourite storage unavailable.");
        return false;
    }
    const uint32_t generation = sd_mount_generation();
    fm1pkg::Digest digest;
    // Never change the saved identity based only on cached browsing hints.
    if (scan.cache) scan.cache->forget(entry);
    if (!read_favourite_digest(entry, &digest, *scan.loading)) {
        favourite_error("Could not read selected firmware.");
        return false;
    }
    if (scan.cache) scan.cache->put(generation, entry, digest.bytes);
    const bool starred = scan.store->has(entry.size, digest.bytes);
    const Result result = starred ? scan.store->remove(backend, entry.size, digest.bytes)
                                  : scan.store->add(backend, entry.size, digest.bytes, entry.path);
    if (result == SAVED || result == REMOVED) return true;
    favourite_error(result == FULL ? "32 favourites saved. Remove one first."
                                   : "Could not change favourite.");
    return false;
}

bool select_fwsc(sdreadonly::CatalogEntry *selected, const char *preferred_path = nullptr) {
    if (!selected) return false;
    sdreadonly::FirmwareCatalogOwner catalog_owner;
    if (!catalog_owner) {
        ui::clear_log();
        ui::console("Install Firmware", ui::RED);
        ulog("Not enough memory to open the SD firmware browser.");
        ulog("No device operation was started.");
        ui::status("Any key: back");
        wait_back();
        return false;
    }
    sdreadonly::FirmwareCatalog &catalog = catalog_owner.get();
    catalogue_wait_ui::Screen loading;
    loading.begin("SD Firmware");
    const SdReadOnlyMountStatus mount = sd_mount_read_only_status();
    if (mount != SD_READ_ONLY_MOUNTED) {
        ui::clear_log();
        ui::console("Install Firmware", ui::RED);
        ulog(mount == SD_READ_ONLY_NO_CARD ? "No SD card found." : "SD card could not be mounted.");
        ui::status("Any key: back");
        wait_back();
        return false;
    }
    sdreadonly::CatalogOptions options;
    options.filters = sdreadonly::FILTER_FWSC;
    options.maximum_size = 2u * 1024u * 1024u;
    FavouriteScan scan;
    scan.loading = &loading;
    options.include_entry = FavouriteScan::include;
    options.include_context = &scan;

    firmware_favourites::NvsBackend backend;
    std::unique_ptr<firmware_favourites::Store> favourites(new (std::nothrow) firmware_favourites::Store);
    if (favourites && (!backend.begin() || !favourites->load(backend))) favourites.reset();
    std::unique_ptr<firmware_favourites::DigestCache> digest_cache(
        favourites ? new (std::nothrow) firmware_favourites::DigestCache : nullptr);
    scan.store = favourites.get();
    scan.cache = digest_cache.get();
    if (scan.cache) scan.cache->clear(sd_mount_generation());

    auto index = sdreadonly::make_session_index();
    uint32_t index_generation = 0;
    sdreadonly::CatalogPage page;
    const auto scan_live = [&](const sdreadonly::CatalogOptions &page_options) {
        sdreadonly::scan_firmware_catalog(&catalog, page_options);
    };
    const auto scan_page = [&](const sdreadonly::CatalogOptions &page_options) {
        if (index && index_generation != sd_mount_generation()) index->invalidate();
        if (!index) {
            loading.begin("SD Firmware");
            scan_live(page_options);
            return;
        }
        if (!index->ready()) {
            loading.begin("SD Firmware");
            const uint32_t generation = sd_mount_generation();
            if (!index->capture(catalog, page_options, scan_live)) {
                index.reset();  // The original live page is already valid.
                return;
            }
            refresh_index_favourites(*index, scan);
            const bool ok = hub::read_sd_category_entries(observe_index_category, index.get(),
                                catalogue_wait_ui::Screen::service_callback, &loading);
            if (!ok) index->clear_categories();
            if (sd_mount_generation() != generation) {
                index.reset();
                scan_live(page_options);
                return;
            }
            index_generation = generation;
        }
        index->load_page(catalog, page_options, scan.favourites_only);
    };
    page.first(catalog, options, scan_page, preferred_path);
    if (catalog.count() == 0) {
        ui::clear_log();
        ui::console("Install Firmware", ui::ORANGE);
        ulog("No FWSC packages found in:");
        ulog("/fm1/firmware, /fm1 or /");
        ulog("Names and extensions are only browsing hints.");
        ui::status("Any key: back");
        wait_back();
        return false;
    }

    bool favourite_rows[sdreadonly::MAX_CATALOG_ENTRIES] = {};
    ui_present::ListIcon category_rows[sdreadonly::MAX_CATALOG_ENTRIES];
    std::unique_ptr<firmware_category_ui::SdHints> category_hints;
    sd_firmware_browser_ui::CatalogView view{&catalog, sdreadonly::FILTER_FWSC,
                                             favourite_rows, false, category_rows, &page};
    const auto mark_categories = [&]() {
        // All rows in the filtered list are starred, so no lookup is needed.
        for (uint16_t i = 0; i < catalog.count(); ++i) category_rows[i] = ui_present::ICON_CATEGORY_CHIP;
        if (view.favourites_only || !catalog.count()) return;
        if (index && index->ready()) {
            for (uint16_t i = 0; i < catalog.count(); ++i)
                category_rows[i] = index->category(index->find(catalog.entry(i)));
            return;
        }
        if (!category_hints) category_hints.reset(new (std::nothrow) firmware_category_ui::SdHints);
        if (!category_hints) return;
        const uint32_t generation = sd_mount_generation();
        if (category_hints->copy(catalog, generation, category_rows)) return;
        category_hints->prepare(catalog, generation);
        const bool ok = hub::read_sd_category_hints(*category_hints,
                            catalogue_wait_ui::Screen::service_callback, &loading);
        category_hints->finish(ok);
        if (!category_hints->copy(catalog, sd_mount_generation(), category_rows))
            for (uint16_t i = 0; i < catalog.count(); ++i) category_rows[i] = ui_present::ICON_CATEGORY_CHIP;
    };
    const auto mark_rows = [&](uint32_t changed_size = 0) {
        for (uint16_t i = 0; i < catalog.count(); ++i) {
            if (changed_size && catalog.entry(i).size != changed_size) continue;
            favourite_rows[i] = view.favourites_only || (index && index->ready()
                ? index->favourite(index->find(catalog.entry(i))) : scan.matches(catalog.entry(i)));
        }
    };
    sd_firmware_browser_ui::State state = sd_firmware_browser_ui::initial_state(view);
    const auto rescan = [&](const char *path, bool filter_changed = false) {
        // Filter before paging, preserving the exact selected path if eligible.
        scan.favourites_only = view.favourites_only;
        bool moved_back = false;
        if (filter_changed) page.first(catalog, options, scan_page, path);
        else moved_back = page.refresh(catalog, options, scan_page);
        mark_rows();
        mark_categories();
        const uint16_t selection = filter_changed ? 0
            : moved_back ? catalog.count() - 1 : state.selection;
        state = sd_firmware_browser_ui::initial_state(view, selection);
        sd_firmware_browser_ui::restore_path(&state, view, path);
    };
    mark_rows();
    mark_categories();
    sd_firmware_browser_ui::restore_path(&state, view, preferred_path);
    ui::wait_released();
    for (;;) {
        view.session_index = index.get();
        sd_firmware_browser_ui::draw_browser(view.favourites_only ? "Favourites" : "SD Firmware",
                                             view, state,
                                             {"BACK", "OPTIONS", "OPEN"},
                                             view.favourites_only ? "No favourites" : "No FWSC packages");
        for (;;) {
            const int key = ui::read_navigation_key();
            if (!key) { delay(15); continue; }
            using namespace sd_firmware_browser_ui;
            const auto *current = entry(view, state.selection);
            if (key == 'i') {
                help_ui::run({"SD Firmware", "F: Favourite / Unfavourite.\n"
                    "5: Options, File Details and Favourites Only / Show All.\n"
                    "6: Open selected firmware.\n"
                    "Keep scrolling to see more files."});
                ui::wait_released();
                break;
            }
            if (key == '5' || key == 'f' || key == 'F') {
                const OptionAction action = key == '5'
                    ? show_options(current != nullptr, current && is_favourite(view, *current),
                                   view.favourites_only)
                    : OPTION_FAVOURITE;
                char path[sdreadonly::MAX_CATALOG_PATH] = {};
                if (current) snprintf(path, sizeof path, "%s", current->path);
                ui::wait_released();
                if (action == OPTION_DETAILS && current) {
                    if (show_file_details(*current, "File Details", true)) {
                        loading.begin("SD Firmware");
                        if (scan.cache) scan.cache->clear(sd_mount_generation());
                        if (category_hints) category_hints->invalidate();
                        if (index) index->invalidate();
                        rescan(path);
                    }
                } else if (action == OPTION_FAVOURITE && current) {
                    loading.begin("SD Firmware", "Updating favourite...");
                    const bool changed = toggle_favourite(scan, backend, *current);
                    if (changed && index && index->ready())
                        refresh_index_favourites(*index, scan, current->size);
                    if (!changed) loading.begin("SD Firmware");
                    if (view.favourites_only) rescan(path);
                    else mark_rows(current->size);
                } else if (action == OPTION_FILTER) {
                    if (!favourites) favourite_error("Favourite storage unavailable.");
                    else {
                        view.favourites_only = !view.favourites_only;
                        rescan(path, true);
                    }
                }
                ui::wait_released();
                break;
            }
            uint16_t selection = 0;
            const sd_firmware_browser_ui::Effect effect = sd_firmware_browser_ui::transition(
                &state, view, contextual_ui::map_key(key), &selection);
            if (effect == sd_firmware_browser_ui::EFFECT_PREVIOUS_PAGE ||
                effect == sd_firmware_browser_ui::EFFECT_NEXT_PAGE) {
                const bool previous = effect == sd_firmware_browser_ui::EFFECT_PREVIOUS_PAGE;
                char path[sdreadonly::MAX_CATALOG_PATH] = {};
                if (current) snprintf(path, sizeof path, "%s", current->path);
                const bool moved = page.move(catalog, options, scan_page, previous);
                mark_rows();
                mark_categories();
                const uint16_t row = moved ? (previous ? catalog.count() - 1 : 0) : state.selection;
                state = sd_firmware_browser_ui::initial_state(view, row);
                if (!moved) sd_firmware_browser_ui::restore_path(&state, view, path);
                break;
            }
            if (effect == sd_firmware_browser_ui::EFFECT_REDRAW) break;
            if (effect == sd_firmware_browser_ui::EFFECT_BACK) return false;
            if (effect == sd_firmware_browser_ui::EFFECT_SELECT) {
                *selected = catalog.entry(selection);
                return true;
            }
        }
    }
}

bool prepare_selected(const sdreadonly::CatalogEntry &selected,
                      sdreadonly::SdFileStream *stream,
                      fm1_ota_preflight::PackageReport *report,
                      fm1_fwsc_package::Package *package,
                      installation_log::Recorder *log) {
    if (!stream || !report || !package) return false;
    draw_preparation(fm1_fwsc_package::STAGE_START);
    const esp_reset_reason_t reset_reason = esp_reset_reason();
    ulog("Reset reason: %s (%d)", reset_reason_name(reset_reason), static_cast<int>(reset_reason));
    if (!stream->open(selected.path)) {
        *report = fm1_ota_preflight::PackageReport{};
        snprintf(report->filename, sizeof report->filename, "%s", selected.name);
        snprintf(report->reason, sizeof report->reason, "Selected file could not be opened read-only");
        return true;
    }
    if (stream->size != selected.size) {
        *report = fm1_ota_preflight::PackageReport{};
        snprintf(report->filename, sizeof report->filename, "%s", selected.name);
        snprintf(report->reason, sizeof report->reason, "Selected file size changed after browsing");
        stream->close();
        return true;
    }
    PreparationDiagnostics diagnostics;
    diagnostics.started_ms = millis();
    diagnostics.log = log;
    fm1_fwsc_package::Options options;
    options.cancel = preparation_cancel;
    options.yield = preparation_yield;
    options.checkpoint = preparation_checkpoint;
    options.checkpoint_context = &diagnostics;
    return fm1_ota_preflight::prepare_package(*stream, selected.name, report, &workspace,
                                              options, package);
}

void log_package(installation_log::Recorder *log,
                 const fm1_ota_preflight::PackageReport &package) {
    if (!log) return;
    log->flush();
    log->line(millis(), "Package validation", fm1_ota_preflight::package_status_name(package.status));
    log->line(millis(), "Package validation detail", package.reason);
    log->line(millis(), "Package SHA-256",
              package.package_sha256[0] ? package.package_sha256 : "not available");
    log->line(millis(), "Target firmware identity",
              package.format_identity[0] ? package.format_identity : "not available");
    log->line(millis(), "Target firmware version", "not available");
    const auto &evidence = package.loader_evidence;
    log->line(millis(), "Loader classification (diagnostic)",
              fm1_loader_classifier::kind_name(evidence.kind));
    if (evidence.kind != fm1_loader_classifier::UNAVAILABLE) {
        char checks[96];
        snprintf(checks, sizeof checks, "headers=%s body CRC=%s marker=%s official signature=%s",
                 evidence.header_checks_pass ? "pass" : "fail",
                 evidence.body_crc_pass ? "pass" : "fail",
                 evidence.felucca_marker ? "yes" : "no",
                 evidence.official_signature ? "yes" : "no");
        log->line(millis(), "Loader checks", checks);
    }
    if (evidence.flash_head_known) {
        char crc[5], digest[65] = {};
        snprintf(crc, sizeof crc, "%04X", static_cast<unsigned>(evidence.flash_head_crc16));
        for (size_t i = 0; i < sizeof evidence.flash_head_sha256.bytes; ++i)
            snprintf(digest + i * 2, sizeof digest - i * 2, "%02x",
                     static_cast<unsigned>(evidence.flash_head_sha256.bytes[i]));
        log->line(millis(), "Packaged flash-head CRC16", crc);
        log->line(millis(), "Packaged flash-head SHA-256", digest);
    }
}

void log_target(installation_log::Recorder *log,
                const fm1_ota_preflight::TargetReport &target) {
    if (!log) return;
    log->line(millis(), "FM-1 device identity",
              target.identity[0] ? target.identity : "not available");
    log->line(millis(), "Existing firmware identity or version",
              target.identity[0] ? target.identity : "not available");
    log->line(millis(), "OTA capability",
              fm1_ota_preflight::capability_status_name(target.capability));
    log->line(millis(), "Preflight target result",
              fm1_ota_preflight::target_status_name(target.status));
    log->line(millis(), "Preflight target detail", target.reason);
    if (target.capability == fm1_ota_preflight::CAPABILITY_VALID) {
        char build[65] = {};
        for (size_t i = 0; i < sizeof target.capability_data.build_hash; ++i)
            snprintf(build + i * 2, sizeof build - i * 2, "%02x", target.capability_data.build_hash[i]);
        log->line(millis(), "Existing firmware build SHA-256", build);
    } else {
        log->line(millis(), "Existing firmware build SHA-256", "not available");
    }
}

static constexpr uint8_t DETAIL_VISIBLE_LINES = installation_ui::DETAILS_VISIBLE_LINES;
static constexpr uint8_t DETAIL_MAX_LINES = 40;

struct DetailLines {
    uint8_t count = 0;
    char lines[DETAIL_MAX_LINES][96] = {};
};

void add_detail(DetailLines *details, const char *format, ...) {
    if (!details || details->count >= DETAIL_MAX_LINES) return;
    va_list args;
    va_start(args, format);
    vsnprintf(details->lines[details->count], sizeof details->lines[details->count], format, args);
    va_end(args);
    details->count++;
}

void show_details(const char *title, const DetailLines &details) {
    uint8_t scroll = 0;
    ui::wait_released();
    for (;;) {
        lcd.startWrite();
        lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
        char position[16];
        snprintf(position, sizeof position, "%u/%u", static_cast<unsigned>(scroll) + 1,
                 static_cast<unsigned>(details.count > DETAIL_VISIBLE_LINES
                                           ? details.count - DETAIL_VISIBLE_LINES + 1 : 1));
        ui_present::instrument_header(title, position);
        for (uint8_t row = 0; row < DETAIL_VISIBLE_LINES; ++row) {
            const uint8_t line = scroll + row;
            if (line >= details.count) break;
            ui_present::fitted_text(inspector_fonts::Barlow15, 8,
                                    installation_ui::DETAILS_Y + row * inspector_fonts::Barlow15.line_height,
                                    installation_ui::DETAILS_TEXT_WIDTH, details.lines[line], ui_present::COLOR_PALE_ORANGE,
                                    ui_present::COLOR_DARK_TEAL);
        }
        if (scroll > 0)
            lcd.fillTriangle(234, 27, 230, 32, 238, 32, ui_present::COLOR_PALE_ORANGE);
        if (scroll + DETAIL_VISIBLE_LINES < details.count)
            lcd.fillTriangle(234, 104, 230, 99, 238, 99, ui_present::COLOR_PALE_ORANGE);
        ui_present::instrument_action_bar({"BACK", nullptr, nullptr});
        lcd.endWrite();
        for (;;) {
            const contextual_ui::Input input = contextual_ui::map_key(ui::read_navigation_key());
            if (input == contextual_ui::INPUT_BACK || input == contextual_ui::INPUT_ACTION_LEFT) {
                ui::wait_released();
                return;
            }
            if (input == contextual_ui::INPUT_UP && scroll > 0) { --scroll; break; }
            if (input == contextual_ui::INPUT_DOWN && scroll + DETAIL_VISIBLE_LINES < details.count) {
                ++scroll;
                break;
            }
            delay(15);
        }
    }
}

DetailLines package_details(const fm1_ota_preflight::PackageReport &package) {
    DetailLines details;
    char size[24];
    inspection_presenter::format_size(package.file_size, size, sizeof size);
    add_detail(&details, "File: %s", package.filename);
    add_detail(&details, "Size: %s", size);
    add_detail(&details, "Identity: %s", package.format_identity[0] ? package.format_identity : "unknown");
    add_detail(&details, "Package class: %s", package.package_class[0] ? package.package_class : "unsupported");
    add_detail(&details, "Validation: %s", fm1_ota_preflight::package_status_name(package.status));
    add_detail(&details, "Logical bytes: %lu", static_cast<unsigned long>(package.logical_size));
    add_detail(&details, "Application: %lu bytes", static_cast<unsigned long>(package.application_size));
    add_detail(&details, "Updater: %lu bytes", static_cast<unsigned long>(package.loader_size));
    add_detail(&details, "Components: %u", static_cast<unsigned>(package.component_count));
    for (uint8_t i = 0; i < package.component_count && details.count < DETAIL_MAX_LINES - 6; ++i) {
        const fm1_ota_preflight::ComponentSummary &component = package.components[i];
        add_detail(&details, "%s T%u %luB %s%s", component.name,
                   static_cast<unsigned>(component.type), static_cast<unsigned long>(component.size),
                   component.encrypted ? "ENC" : (component.crc_verified ? "CRC OK" : "CRC FAIL"),
                   component.opaque_preserved ? " PRESERVED" : "");
    }
    add_detail(&details, "Package SHA-256:");
    add_detail(&details, "%.32s", package.package_sha256[0] ? package.package_sha256 : "not available");
    if (package.package_sha256[0]) add_detail(&details, "%s", package.package_sha256 + 32);
    add_detail(&details, "Updater SHA-256:");
    add_detail(&details, "%.32s", package.loader_sha256[0] ? package.loader_sha256 : "not available");
    if (package.loader_sha256[0]) add_detail(&details, "%s", package.loader_sha256 + 32);
    add_detail(&details, "Result: %s", package.reason);
    return details;
}

fm1_ota_preflight::CapabilityStatus capability_status(host::MidiCapabilityStatus status) {
    switch (status) {
        case host::MIDI_CAPABILITY_OK: return fm1_ota_preflight::CAPABILITY_VALID;
        case host::MIDI_CAPABILITY_TIMED_OUT: return fm1_ota_preflight::CAPABILITY_TIMED_OUT;
        case host::MIDI_CAPABILITY_MALFORMED: return fm1_ota_preflight::CAPABILITY_MALFORMED;
        case host::MIDI_CAPABILITY_UNSUPPORTED: return fm1_ota_preflight::CAPABILITY_UNSUPPORTED;
        case host::MIDI_CAPABILITY_TRANSPORT_FAILED: return fm1_ota_preflight::CAPABILITY_TRANSPORT_FAILED;
        case host::MIDI_CAPABILITY_RESCUE_LOADER: return fm1_ota_preflight::CAPABILITY_RESCUE_LOADER;
        default: return fm1_ota_preflight::CAPABILITY_NOT_QUERIED;
    }
}

fm1_ota_preflight::TargetReport identify_target() {
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    ui_present::instrument_header("Checking FM-1");
    ui_present::text_center(inspector_fonts::BarlowMedium18, 120, 35,
                            "Connect the powered-on FM-1", ui_present::COLOR_PALE_ORANGE,
                            ui_present::COLOR_DARK_TEAL);
    ui_present::text_center(inspector_fonts::Barlow15, 120, 62,
                            "Checking your FM-1",
                            ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);
    lcd.fillRect(12, 87, 216, 9, ui_present::COLOR_TEAL_DIVIDER);
    lcd.fillRect(12, 87, 48, 9, ui_present::COLOR_INSTRUMENT_SELECTED);
    ui_present::instrument_action_bar({});
    lcd.endWrite();
    usbkey::bus_float();
    char identity[fm1_ota_preflight::TARGET_IDENTITY_SIZE] = {};
    char error[96] = {};
    uint16_t vid = 0;
    uint16_t pid = 0;
    host::MidiCapabilityDiagnostic diagnostic;
    const bool identified = host::midi_identity(12000, identity, sizeof identity, &diagnostic,
                                                &vid, &pid, ulog, error, sizeof error);
    fm1_ota_preflight::TargetReport target = fm1_ota_preflight::assess_target(
        vid, pid, identified ? identity : "", capability_status(diagnostic.status),
        diagnostic.status == host::MIDI_CAPABILITY_OK ? &diagnostic.capability : nullptr,
        diagnostic.status == host::MIDI_CAPABILITY_RESCUE_LOADER
            ? &diagnostic.bootloader : nullptr);
    if (!identified && error[0]) snprintf(target.reason, sizeof target.reason, "%s", error);
    return target;
}

DetailLines installation_details(const fm1_ota_preflight::PackageReport &package,
                                 const fm1_ota_preflight::TargetReport &target,
                                 const official_legacy_ota::Selection &selection,
                                 bool selected, bool ready) {
    if (!ready) {
        DetailLines details;
        if (installation_ui::connection_timed_out(target.identity_valid, target.vid,
                                                   target.pid, target.reason)) {
            char firmware_name[96];
            package_display_name(package, firmware_name, sizeof firmware_name);
            char message[installation_ui::TIMEOUT_DETAILS_CAPACITY];
            installation_ui::format_timeout_details(firmware_name, message, sizeof message);
            help_ui::WrappedText wrapped;
            help_ui::wrap_text(inspector_fonts::Barlow15, message,
                               installation_ui::DETAILS_TEXT_WIDTH, &wrapped);
            for (uint8_t row = 0; row < wrapped.count; ++row)
                add_detail(&details, "%s", wrapped.lines[row]);
            return details;
        }
        const auto failure = installation_ui::preparation_failure(
            target.identity_valid, fm1_ota_preflight::preparation_ready(package, target));
        add_detail(&details, "%s", failure.status);
        // The confirmation screen already points to Details; avoid a circular instruction.
        add_detail(&details, "%s", target.identity_valid &&
                   fm1_ota_preflight::preparation_ready(package, target)
                   ? "See Operation Logs." : failure.guidance);
        add_detail(&details, "Installation not started");
        add_detail(&details, "%s", installation_ui::NO_CHANGES);
        return details;
    }
    DetailLines details = package_details(package);
    add_detail(&details, "USB: %04X:%04X", target.vid, target.pid);
    add_detail(&details, "Device: %s", target.identity[0] ? target.identity : "not identified");
    add_detail(&details, "Capability: %s", fm1_ota_preflight::capability_status_name(target.capability));
    add_detail(&details, "Target check: %s", fm1_ota_preflight::target_status_name(target.status));
    add_detail(&details, "Install mode: %s", selected ? official_legacy_ota::mode_name(selection.mode) : "BLOCKED");
    add_detail(&details, "Compatibility: %s",
               selected ? selection.reason : selection.reason[0] ? selection.reason : target.reason);
    return details;
}

void draw_confirmation(const fm1_ota_preflight::PackageReport &package,
                       const fm1_ota_preflight::TargetReport &target,
                       bool ready, bool armed) {
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    const auto failure = installation_ui::preparation_failure(
        target.identity_valid, fm1_ota_preflight::preparation_ready(package, target));
    const bool timed_out = !ready && installation_ui::connection_timed_out(
        target.identity_valid, target.vid, target.pid, target.reason);
    ui_present::instrument_header(ready ? "Confirm Installation" :
                                 timed_out ? installation_ui::TIMEOUT_HEADER : failure.header);
    if (timed_out) {
        const char *const lines[] = {installation_ui::TIMEOUT_STATUS,
                                    installation_ui::TIMEOUT_GUIDANCE};
        const int ys[] = {installation_ui::TIMEOUT_STATUS_Y, installation_ui::TIMEOUT_GUIDANCE_Y};
        for (uint8_t row = 0; row < 2; ++row) {
            const int x = (contextual_ui::SCREEN_WIDTH -
                           ui_type::text_width(inspector_fonts::BarlowMedium18, lines[row])) / 2;
            ui_present::fitted_text(inspector_fonts::BarlowMedium18, x, ys[row],
                                    contextual_ui::SCREEN_WIDTH - x - installation_ui::BODY_X,
                                    lines[row], ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);
        }
        ui_present::instrument_action_bar(installation_ui::confirmation_actions(false));
        lcd.endWrite();
        return;
    }
    char firmware_name[96];
    installation_ui::filename_display_name(package.filename, firmware_name, sizeof firmware_name);
    ui_present::fitted_text(inspector_fonts::BarlowMedium18, 8, 27, 224,
                            firmware_name,
                            ui_present::COLOR_PALE_ORANGE, ui_present::COLOR_DARK_TEAL);
    if (!ready) {
        ui_present::fitted_text(inspector_fonts::Barlow15, 8, 53, 224, failure.guidance,
                                ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);
        ui_present::fitted_text(inspector_fonts::Barlow15, 8, 79, 224, installation_ui::NO_CHANGES,
                                ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);
    } else {
        char device[64];
        snprintf(device, sizeof device, "Device: %s", target.identity);
        ui_present::fitted_text(inspector_fonts::Barlow15, 8, 50, 224, device,
                                ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);
        ui_present::fitted_text(inspector_fonts::Barlow15, 8, 68, 224, "Firmware file checked",
                                ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);
        ui_present::fitted_text(inspector_fonts::Barlow15, 8, 90, 224,
                                installation_ui::confirmation_warning(armed),
                                ui_present::COLOR_WARNING, ui_present::COLOR_DARK_TEAL);
    }
    ui_present::instrument_action_bar(installation_ui::confirmation_actions(ready));
    lcd.endWrite();
}

void draw_warning_text(const char *text, int y, uint16_t color) {
    help_ui::WrappedText wrapped;
    if (!help_ui::wrap_text(inspector_fonts::Barlow15, text, 224, &wrapped)) return;
    const ui_type::Rect clip = {8, static_cast<int16_t>(y), 224, 40};
    for (uint8_t row = 0; row < wrapped.count && row < 2; ++row) {
        const int x = 120 - ui_type::text_width(inspector_fonts::Barlow15,
                                                wrapped.lines[row]) / 2;
        ui_present::text(inspector_fonts::Barlow15, x,
                         y + row * inspector_fonts::Barlow15.line_height,
                         wrapped.lines[row], color, ui_present::COLOR_DARK_TEAL, 0, &clip);
    }
}

void draw_compatibility_warning(const installation_ui::FirmwareWarning &warning) {
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    ui_present::instrument_header("Firmware Warning", "WARNING");
    draw_warning_text(warning.headline, 31, ui_present::COLOR_WARNING);
    draw_warning_text(warning.guidance, 69, ui_present::COLOR_PALE_TEAL);
    ui_present::instrument_action_bar(installation_ui::warning_actions());
    lcd.endWrite();
}

struct ProgressUi {
    installation_ui::ProgressState presentation;
    installation_log::Recorder *log = nullptr;
    official_legacy_ota::Stage logged_stage = official_legacy_ota::STAGE_DONE;
    uint8_t logged_milestone = 255;
    bool drawn = false;
    bool completion_established = false;
};

void draw_progress_bar(const installation_ui::ProgressPresentation &view, uint8_t phase) {
    lcd.fillRect(installation_ui::PROGRESS_X, installation_ui::PROGRESS_Y,
                 installation_ui::PROGRESS_WIDTH, installation_ui::PROGRESS_HEIGHT,
                 ui_present::COLOR_TEAL_DIVIDER);
    if (view.mode == installation_ui::PROGRESS_MEASURED) {
        lcd.fillRect(installation_ui::PROGRESS_X, installation_ui::PROGRESS_Y,
                     installation_ui::measured_progress_width(view.percent),
                     installation_ui::PROGRESS_HEIGHT, ui_present::COLOR_INSTRUMENT_SELECTED);
    }
    if (view.mode == installation_ui::PROGRESS_INDETERMINATE) {
        lcd.fillRect(installation_ui::indeterminate_progress_x(phase),
                     installation_ui::PROGRESS_Y, 48, installation_ui::PROGRESS_HEIGHT,
                     ui_present::COLOR_INSTRUMENT_SELECTED);
    } else if (view.mode == installation_ui::PROGRESS_WAITING) {
        const int scanner_x = installation_ui::scanner_progress_x(phase);
        lcd.fillRect(scanner_x, installation_ui::PROGRESS_Y,
                     installation_ui::SCANNER_WIDTH, installation_ui::PROGRESS_HEIGHT,
                     ui_present::COLOR_WARNING);
        lcd.fillRect(scanner_x + 12, installation_ui::PROGRESS_Y, 16,
                     installation_ui::PROGRESS_HEIGHT, ui_present::COLOR_PALE_ORANGE);
    }
}

void draw_elapsed(const ProgressUi *state, uint32_t now_ms) {
    if (!state) return;
    char elapsed[24];
    installation_ui::format_elapsed(
        installation_ui::elapsed_installation_ms(state->presentation, now_ms),
        elapsed, sizeof elapsed);
    lcd.fillRect(0, 58, 240, 24, ui_present::COLOR_DARK_TEAL);
    ui_present::text_center(inspector_fonts::Barlow15, 120, 62, elapsed,
                            ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);
}

void draw_progress_screen(ProgressUi *state) {
    if (!state) return;
    const installation_ui::ProgressPresentation view =
        installation_ui::progress_presentation(state->presentation.stage,
                                               state->presentation.percent,
                                               state->presentation.waiting);
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    ui_present::instrument_header(view.title);
    ui_present::text_center(inspector_fonts::BarlowMedium18, 120, 31, view.status,
                            ui_present::COLOR_PALE_ORANGE, ui_present::COLOR_DARK_TEAL);
    if (view.show_percent) {
        char percent[8];
        snprintf(percent, sizeof percent, "%u%%", static_cast<unsigned>(view.percent));
        ui_present::text_center(inspector_fonts::BarlowMedium18, 120, 59, percent,
                                ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);
    } else if (view.mode == installation_ui::PROGRESS_WAITING) {
        draw_elapsed(state, millis());
    } else {
        ui_present::text_center(inspector_fonts::Barlow15, 120, 62, view.detail,
                                ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);
    }
    draw_progress_bar(view, state->presentation.animation_phase);
    ui_present::instrument_action_bar(installation_ui::critical_actions());
    const bool low_battery = battery_monitor::active_write_warning(millis());
    ui_present::text_center(inspector_fonts::Barlow15, 120, 111,
                            low_battery ? "LOW BATTERY - DO NOT DISCONNECT" : "DO NOT DISCONNECT",
                            low_battery ? ui_present::COLOR_WARNING : ui_present::COLOR_BAR_TEXT,
                            ui_present::COLOR_DARK_ORANGE);
    lcd.endWrite();
    state->drawn = true;
}

void installation_progress(void *context, official_legacy_ota::Stage stage, uint8_t percent) {
    ProgressUi *state = static_cast<ProgressUi *>(context);
    if (!state) return;
    const installation_ui::ProgressRefresh refresh = installation_ui::observe_progress(
        &state->presentation, stage, percent, millis());
    if (state->log) {
        if (stage != state->logged_stage) {
            state->logged_stage = stage;
            state->logged_milestone = 255;
            const installation_ui::ProgressPresentation stage_view =
                installation_ui::progress_presentation(stage, percent, false);
            char event[128];
            snprintf(event, sizeof event, "installation stage: %s", stage_view.status);
            state->log->queue(millis(), event);
        }
        if ((stage == official_legacy_ota::STAGE_LOADER ||
             stage == official_legacy_ota::STAGE_APPLICATION) && percent <= 100) {
            const uint8_t milestone = static_cast<uint8_t>((percent / 10) * 10);
            if (milestone != state->logged_milestone) {
                state->logged_milestone = milestone;
                char event[96];
                snprintf(event, sizeof event, "significant progress: %u%%",
                         static_cast<unsigned>(milestone));
                state->log->queue(millis(), event);
            }
        }
    }
    if (stage == official_legacy_ota::STAGE_VERIFY || stage == official_legacy_ota::STAGE_DONE)
        state->completion_established = true;
    const bool battery_changed = battery_monitor::refresh(millis());
    if (!state->drawn || refresh == installation_ui::PROGRESS_REFRESH_SCREEN || battery_changed) {
        draw_progress_screen(state);
        return;
    }
    if (refresh == installation_ui::PROGRESS_REFRESH_NONE) return;
    const installation_ui::ProgressPresentation view =
        installation_ui::progress_presentation(state->presentation.stage,
                                               state->presentation.percent,
                                               state->presentation.waiting);
    lcd.startWrite();
    if (view.mode == installation_ui::PROGRESS_MEASURED) {
        lcd.fillRect(0, 58, 240, 24, ui_present::COLOR_DARK_TEAL);
        char value[8];
        snprintf(value, sizeof value, "%u%%", static_cast<unsigned>(view.percent));
        ui_present::text_center(inspector_fonts::BarlowMedium18, 120, 59, value,
                                ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);
    }
    draw_progress_bar(view, state->presentation.animation_phase);
    lcd.endWrite();
}

void installation_transport_event(void *context,
                                  official_legacy_ota_transport::Event event,
                                  uint32_t now_ms) {
    ProgressUi *state = static_cast<ProgressUi *>(context);
    if (state && state->log)
        state->log->queue(now_ms, official_legacy_ota_transport::event_text(event));
}

void installation_log_service(void *context) {
    ProgressUi *state = static_cast<ProgressUi *>(context);
    if (state && state->log) state->log->flush();
}

bool installation_cancel(void *context) {
    ProgressUi *state = static_cast<ProgressUi *>(context);
    if (!state) return false;
    const uint32_t now = millis();
    const installation_ui::ProgressRefresh refresh =
        installation_ui::service_progress(&state->presentation, now);
    if (state->drawn && refresh == installation_ui::PROGRESS_REFRESH_SCREEN) {
        draw_progress_screen(state);
    } else if (state->drawn && refresh != installation_ui::PROGRESS_REFRESH_NONE) {
        const installation_ui::ProgressPresentation view =
            installation_ui::progress_presentation(state->presentation.stage,
                                                   state->presentation.percent,
                                                   state->presentation.waiting);
        lcd.startWrite();
        if (refresh == installation_ui::PROGRESS_REFRESH_BAR ||
            refresh == installation_ui::PROGRESS_REFRESH_BAR_AND_DETAIL)
            draw_progress_bar(view, state->presentation.animation_phase);
        if (refresh == installation_ui::PROGRESS_REFRESH_DETAIL ||
            refresh == installation_ui::PROGRESS_REFRESH_BAR_AND_DETAIL)
            draw_elapsed(state, now);
        lcd.endWrite();
    }
    const int key = ui::read_key();
    const bool safe_pre_activation = !state->drawn ||
                                     state->presentation.stage == official_legacy_ota::STAGE_IDENTIFY ||
                                     state->presentation.stage == official_legacy_ota::STAGE_AUTHORIZE;
    return safe_pre_activation && key == 27;
}

void draw_result_icon(installation_ui::ResultKind kind) {
    const uint16_t color = kind == installation_ui::RESULT_VERIFIED
                               ? ui_present::COLOR_INSTRUMENT_SELECTED
                               : kind == installation_ui::RESULT_COMPLETED_UNVERIFIED
                                     ? ui_present::COLOR_WARNING : ui_present::COLOR_ERROR;
    lcd.drawCircle(120, 41, 13, color);
    if (kind == installation_ui::RESULT_VERIFIED) {
        lcd.drawWideLine(112, 41, 117, 46, 3, color);
        lcd.drawWideLine(117, 46, 128, 34, 3, color);
    } else if (kind == installation_ui::RESULT_COMPLETED_UNVERIFIED) {
        lcd.drawFastVLine(120, 33, 11, color);
        lcd.fillCircle(120, 49, 2, color);
    } else {
        lcd.drawWideLine(113, 34, 127, 48, 3, color);
        lcd.drawWideLine(113, 48, 127, 34, 3, color);
    }
}

void show_result(official_legacy_ota_transport::Result result,
                 const official_legacy_ota::Session &session,
                 bool completion_established,
                 const fm1_ota_preflight::PackageReport &package) {
    const installation_ui::ResultPresentation view = installation_ui::result_presentation(
        result, session.failure(), completion_established);
    const bool completion = installation_ui::is_completion_result(view);
    const uint8_t headline_index = completion ? claim_completion_headline() : 0;
    char firmware_name[96];
    if (completion) package_display_name(package, firmware_name, sizeof firmware_name);
    DetailLines details;
    add_detail(&details, "Transport result: %s", official_legacy_ota_transport::result_text(result));
    add_detail(&details, "Session state: %s", session.failure_text());
    add_detail(&details, "Protocol mode: %s", official_legacy_ota::mode_name(session.mode()));
    add_detail(&details, "Completion established: %s", completion_established ? "yes" : "no");
    add_detail(&details, "Expected firmware identity: %s",
               session.expected_identity()[0] ? session.expected_identity() : "not available");
    add_detail(&details, "Received firmware identity: %s",
               session.final_identity_valid() ? session.final_identity() : "not available");
    for (;;) {
        lcd.startWrite();
        lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
        if (completion) {
            ui_present::instrument_header(
                "Installation Complete",
                view.kind == installation_ui::RESULT_COMPLETED_UNVERIFIED
                    ? "Check firmware" : nullptr,
                view.kind == installation_ui::RESULT_COMPLETED_UNVERIFIED
                    ? ui_present::COLOR_WARNING : ui_present::COLOR_BAR_TEXT);
            ui_present::text_center(
                inspector_fonts::BarlowMedium18, 120,
                installation_ui::COMPLETION_HEADLINE_Y,
                installation_ui::completion_headline(headline_index),
                ui_present::COLOR_PALE_ORANGE, ui_present::COLOR_DARK_TEAL);
            ui_present::text_center(
                inspector_fonts::Barlow15, 120,
                installation_ui::COMPLETION_LEAD_IN_Y, "Have fun with",
                ui_present::COLOR_PALE_TEAL, ui_present::COLOR_DARK_TEAL);
            help_ui::WrappedText wrapped_name;
            help_ui::wrap_text(inspector_fonts::Barlow15, firmware_name,
                               installation_ui::COMPLETION_TEXT_WIDTH, &wrapped_name);
            const ui_type::Rect name_clip = {
                installation_ui::COMPLETION_TEXT_X,
                installation_ui::COMPLETION_NAME_Y,
                installation_ui::COMPLETION_TEXT_WIDTH,
                static_cast<int16_t>(installation_ui::COMPLETION_NAME_MAX_LINES *
                                     inspector_fonts::Barlow15.line_height)};
            for (uint8_t row = 0;
                 row < wrapped_name.count &&
                 row < installation_ui::COMPLETION_NAME_MAX_LINES; ++row) {
                const int x = 120 - ui_type::text_width(inspector_fonts::Barlow15,
                                                        wrapped_name.lines[row]) / 2;
                ui_present::text(
                    inspector_fonts::Barlow15, x,
                    installation_ui::COMPLETION_NAME_Y +
                        row * inspector_fonts::Barlow15.line_height,
                    wrapped_name.lines[row], ui_present::COLOR_PALE_TEAL,
                    ui_present::COLOR_DARK_TEAL, 0, &name_clip);
            }
            ui_present::instrument_action_bar(installation_ui::completion_actions());
        } else {
            ui_present::instrument_header(view.header);
            draw_result_icon(view.kind);
            ui_present::text_center(inspector_fonts::BarlowMedium18, 120, 57, view.status,
                                    ui_present::COLOR_ERROR, ui_present::COLOR_DARK_TEAL);
            help_ui::WrappedText wrapped;
            help_ui::wrap_text(inspector_fonts::Barlow15, view.explanation, 224, &wrapped);
            const ui_type::Rect explanation_clip = {8, 74, 224, 34};
            for (uint8_t row = 0; row < wrapped.count && row < 2; ++row) {
                const int x = 120 - ui_type::text_width(inspector_fonts::Barlow15,
                                                        wrapped.lines[row]) / 2;
                ui_present::text(inspector_fonts::Barlow15, x,
                                 74 + row * inspector_fonts::Barlow15.line_height,
                                 wrapped.lines[row], ui_present::COLOR_PALE_TEAL,
                                 ui_present::COLOR_DARK_TEAL, 0, &explanation_clip);
            }
            ui_present::instrument_action_bar(installation_ui::result_actions());
        }
        lcd.endWrite();
        ui::wait_released();
        for (;;) {
            const contextual_ui::Input input = contextual_ui::map_key(ui::read_key());
            if (!completion && input == contextual_ui::INPUT_ACTION_CENTER) {
                show_details("Details", details);
                break;
            }
            if (input == contextual_ui::INPUT_ACTION_RIGHT || input == contextual_ui::INPUT_SELECT) {
                ui::wait_released();
                return;
            }
            delay(15);
        }
    }
}

void draw_validation_failed(const fm1_ota_preflight::PackageReport &package) {
    lcd.startWrite();
    lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
    ui_present::instrument_header("File Check Failed");
    ui_present::instrument_body_line(32, "Firmware file check failed.",
                                     ui_present::COLOR_ERROR);
    ui_present::instrument_body_line(58, package.reason, ui_present::COLOR_PALE_TEAL);
    ui_present::instrument_action_bar({"BACK", "DETAILS", nullptr});
    lcd.endWrite();
}

// True only when BACK acknowledges the pre-write USB connection timeout.
bool installation_confirmation(const fm1_ota_preflight::PackageReport &package_report,
                               const fm1_fwsc_package::Package &package,
                                const fm1_ota_preflight::TargetReport &target,
                                installation_log::Recorder *log) {
    official_legacy_ota::SessionConfig config;
    official_legacy_ota::Selection selection;
    bool selected = fm1_ota_preflight::select_installation(package, target, false,
                                                           &config, &selection);
    bool ready = fm1_ota_preflight::preparation_ready(package_report, target) && selected;
    if (log) {
        log_target(log, target);
        log->line(millis(), "Preflight installation selection", selected ? "selected" : "blocked");
        log->line(millis(), "Preflight installation detail",
                  selection.reason[0] ? selection.reason : target.reason);
        log->line(millis(), "Installation mode",
                  selected ? official_legacy_ota::mode_name(selection.mode) : "BLOCKED");
    }
    const installation_ui::FirmwareWarning warning =
        installation_ui::jamesos_to_shrub_warning(target.identity,
                                                  package_report.format_identity);
    if (warning.visible && ready) {
        if (log) log->line(millis(), "Compatibility warning",
                           "JamesOS to Shrub; install Felucca first");
        draw_compatibility_warning(warning);
        ui::wait_released();
        for (;;) {
            const int key = ui::read_key();
            if (!key) { delay(15); continue; }
            const installation_ui::WarningEffect effect = installation_ui::warning_effect(key);
            if (effect == installation_ui::WARNING_EFFECT_BACK) {
                if (log) log->finish(millis(), "cancelled at compatibility warning");
                ui::wait_released();
                return false;
            }
            if (effect == installation_ui::WARNING_EFFECT_CONTINUE) {
                if (log) log->line(millis(), "Compatibility warning", "user continued");
                ui::wait_released();
                break;
            }
        }
    }
    bool armed = false;
    DetailLines details = installation_details(package_report, target, selection, selected, ready);
    draw_confirmation(package_report, target, ready, armed);
    ui::wait_released();
    for (;;) {
        const int key = ui::read_key();
        if (!key) { delay(15); continue; }
        const installation_ui::ConfirmationEffect effect =
            installation_ui::confirmation_effect(key, ready, armed);
        if (effect == installation_ui::CONFIRM_EFFECT_BACK) {
            if (log) log->finish(millis(), ready ? "cancelled before installation start"
                                                   : "blocked by preflight");
            ui::wait_released();
            return !ready && installation_ui::connection_timed_out(
                target.identity_valid, target.vid, target.pid, target.reason);
        }
        if (effect == installation_ui::CONFIRM_EFFECT_DETAILS) {
            show_details("Details", details);
            draw_confirmation(package_report, target, ready, armed);
            continue;
        }
        if (effect == installation_ui::CONFIRM_EFFECT_ARM) {
            if (selection.confirmation_required &&
                !fm1_ota_preflight::select_installation(package, target, true,
                                                        &config, &selection)) {
                selected = false;
                ready = false;
            }
            if (selection.mode == official_legacy_ota::MODE_MIGRATION) {
                selected = false;
                ready = false;
                snprintf(selection.reason, sizeof selection.reason,
                         "migration selection did not resolve to an executable protocol");
            }
            armed = ready;
            details = installation_details(package_report, target, selection, selected, ready);
            draw_confirmation(package_report, target, ready, armed);
            ui::wait_released();
            continue;
        }
        if (effect == installation_ui::CONFIRM_EFFECT_INSTALL) {
            ui::wait_released();
            if (!battery_protection::allow_start(battery_protection::OPERATION_OTA_INSTALL)) {
                if (log) log->line(millis(), "Battery protection", "installation start not authorized");
                draw_confirmation(package_report, target, ready, armed);
                ui::wait_released();
                continue;
            }
            official_legacy_ota::Session session;
            ProgressUi progress;
            progress.log = log;
            if (log) {
                log->line(millis(), "Battery protection", "installation start authorized");
                log->line(millis(), "Installation", "OTA transport starting");
                // Preflight and target diagnostics must not consume the callback
                // queue needed by the synchronous transfer. This is a safe UI
                // boundary before USB-MIDI communication starts.
                log->flush();
            }
            const official_legacy_ota_transport::Result result =
                official_legacy_ota_hardware::run(&session, package, config, selection, 12000,
                                                   installation_cancel, &progress,
                                                   installation_progress, &progress,
                                                   installation_transport_event, &progress,
                                                   installation_log_service, &progress);
            if (result == official_legacy_ota_transport::RESULT_COMPLETE)
                remember_verified_installation(package_report, session, log);
            if (log) {
                log->flush();
                log->line(millis(), "Transport result",
                          official_legacy_ota_transport::result_text(result));
                log->line(millis(), "Protocol result", session.failure_text());
                log->line(millis(), "Expected firmware identity",
                          session.expected_identity()[0] ? session.expected_identity()
                                                         : "not available");
                log->line(millis(), "Received firmware identity",
                          session.final_identity_valid() ? session.final_identity()
                                                         : "not available");
                const installation_ui::ResultPresentation result_view =
                    installation_ui::result_presentation(result, session.failure(),
                                                         progress.completion_established);
                log->line(millis(), "Installation verification", result_view.status);
                log->finish(millis(), result_view.status);
            }
            if (result != official_legacy_ota_transport::RESULT_INVALID_ARGUMENT ||
                official_legacy_ota_hardware::enabled()) {
                ui::wait_released();
                show_result(result, session, progress.completion_established, package_report);
                return false;
            }
            ui::clear_log();
            ui::console("Installation Locked", ui::ORANGE);
            ulog("Mode: %s", official_legacy_ota::mode_name(selection.mode));
            ulog("Installation engine is integrated but hardware activation remains disabled.");
            ulog("No firmware data was sent or written.");
            ui::status("Any key: restart Advanced");
            wait_back();
            return false;
        }
    }
}

void run_selected(const sdreadonly::CatalogEntry &selected, modes::Mode return_mode,
                  Source source) {
    const uint32_t started_ms = millis();
    battery_monitor::refresh(started_ms, true);
    const battery_policy::Reading &reading = battery_monitor::current();
    installation_log::Metadata metadata;
    metadata.application_version = APP_VERSION;
    metadata.operation_type = "FWSC firmware installation";
    metadata.source = source == SOURCE_FIRMWARE_HUB ? installation_log::SOURCE_FIRMWARE_HUB
                                                    : installation_log::SOURCE_SD_CARD;
    metadata.firmware_filename = selected.name;
    metadata.battery.known = reading.known;
    metadata.battery.percent = reading.percent;
    metadata.battery.charging_known = reading.charging_known;
    metadata.battery.charging = reading.charging;
    static installation_log::Recorder log;
    if (installation_log_sd::begin_attempt(&log, started_ms, metadata))
        installation_log::activate(&log);
    sdreadonly::SdFileStream stream;
    fm1_ota_preflight::PackageReport package;
    fm1_fwsc_package::Package prepared_package;
    if (!prepare_selected(selected, &stream, &package, &prepared_package, &log)) {
        log.finish(millis(), "package preparation cancelled or failed internally");
        stream.close();
        return;
    }
    log_package(&log, package);
    if (package.status == fm1_ota_preflight::PACKAGE_PREPARED_CANDIDATE) {
        const bool connection_timeout = installation_confirmation(
            package, prepared_package, identify_target(), &log);
        return_mode = modes::installation_return_mode(return_mode, connection_timeout);
    } else {
        log.finish(millis(), "blocked by package validation");
        DetailLines details = package_details(package);
        draw_validation_failed(package);
        ui::wait_released();
        for (;;) {
            const contextual_ui::Input input = contextual_ui::map_key(ui::read_key());
            if (input == contextual_ui::INPUT_ACTION_CENTER) {
                show_details("File Details", details);
                draw_validation_failed(package);
                continue;
            }
            if (input == contextual_ui::INPUT_ACTION_LEFT || input == contextual_ui::INPUT_BACK) break;
            delay(15);
        }
    }
    stream.close();
    static_assert(modes::RETRY_PATH_CAPACITY == sdreadonly::MAX_CATALOG_PATH,
                  "retry path must hold a full SD catalogue path");
    modes::restart_into(return_mode, return_mode == modes::SD_FIRMWARE_RETRY
                                        ? selected.path : nullptr);
}

}  // namespace

void run() {
    sdreadonly::CatalogEntry selected;
    if (!select_fwsc(&selected)) return;
    run_selected(selected, modes::ADVANCED, SOURCE_SD_CARD);
}

void run_from_home(const char *preferred_path) {
    sdreadonly::CatalogEntry selected;
    if (!select_fwsc(&selected, preferred_path)) return;
    run_selected(selected, modes::GUIDED, SOURCE_SD_CARD);
}

void run_path(const char *path) {
    run_path(path, SOURCE_SD_CARD);
}

void run_path(const char *path, Source source) {
    sdreadonly::CatalogEntry selected;
    const char *base = path ? strrchr(path, '/') : nullptr;
    base = base ? base + 1 : path;
    if (firmware_dispatch::classify_path(path) != firmware_dispatch::PATH_GENERIC_OTA ||
        !base || !base[0] ||
        strlen(path) >= sizeof selected.path || strlen(base) >= sizeof selected.name) {
        ui::clear_log();
        ui::console("Install Firmware", ui::RED);
        ulog("Selected FWSC path is invalid or too long.");
        ui::status("Any key: back");
        wait_back();
        return;
    }
    sdreadonly::SdFileStream probe;
    if (!probe.open(path)) {
        ui::clear_log();
        ui::console("Install Firmware", ui::RED);
        ulog("Selected FWSC could not be opened read-only.");
        ui::status("Any key: back");
        wait_back();
        return;
    }
    snprintf(selected.path, sizeof selected.path, "%s", path);
    snprintf(selected.name, sizeof selected.name, "%s", base);
    selected.size = probe.size;
    selected.extension = sdreadonly::EXTENSION_FWSC;
    probe.close();
    run_selected(selected, source == SOURCE_FIRMWARE_HUB ? modes::FIRMWARE_HUB
                                                         : modes::GUIDED, source);
}

}  // namespace fm1_installation_ui