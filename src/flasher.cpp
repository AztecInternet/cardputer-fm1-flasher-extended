#include "flasher.h"

#include <M5Cardputer.h>
#include <memory>
#include <new>
#include <stdio.h>
#include <string.h>

#include "backup_recovery_ui.h"
#include "battery_monitor.h"
#include "battery_protection.h"
#include "engine.h"
#include "firmware_catalog_owner.h"
#include "firmware_dispatch.h"
#include "fm1_installation_ui.h"
#include "fw_file.h"
#include "inspector_fonts.h"
#include "modes.h"
#include "operation_log_support.h"
#include "sd_firmware_browser_ui.h"
#include "sd_readonly.h"
#include "sd_session_index.h"
#include "sdcard.h"
#include "ui.h"
#include "writer.h"

namespace flasher {

static constexpr uint32_t KEY_TIMEOUT_MS = 60000;
static backup_recovery_ui::Operation progress_operation =
    backup_recovery_ui::OPERATION_RAW_INSTALL;
static installation_log::Recorder operation_log;

struct SdStream : fw::Stream {
    File f;
    bool open(const char *path) {
        f = SD.open(path, FILE_READ);
        if (!f) return false;
        size = (uint32_t)f.size();
        return true;
    }
    void close() {
        if (f) f.close();
    }
    bool read_at(uint32_t offset, uint8_t *buf, size_t len) override {
        if (!f || offset > size || len > size - offset) return false;
        if (!f.seek(offset)) return false;
        return f.read(buf, len) == (int)len;
    }
};

static void scan_sd(sdreadonly::FirmwareCatalog &catalog,
                    const sdreadonly::CatalogOptions &options) {
    catalog.clear();
    if (!sd_ready()) return;
    sdreadonly::scan_firmware_catalog(&catalog, options);
}

static bool key_poll(const usbkey::KeyStats *) {
    static uint32_t last_yield;
    uint32_t now = millis();
    if (now - last_yield > 500) {
        last_yield = now;
        vTaskDelay(1);
    }
    return ui::any_key_cancel();
}

static void calibrating(bool) { ui::console("Calibrating", TFT_YELLOW); }
static bool g0_cancel() { return ui::g0_pressed(); }
static void backup_progress(engine::BackupStage stage, uint32_t done, uint32_t total) {
    backup_recovery_ui::draw_progress(backup_recovery_ui::progress_presentation(
        progress_operation,
        stage == engine::BACKUP_VERIFYING_SD
            ? backup_recovery_ui::STAGE_VERIFYING_BACKUP
            : backup_recovery_ui::STAGE_READING_AND_SAVING_BACKUP,
        done, total));
}
static void compare_progress(uint32_t done, uint32_t total) {
    backup_recovery_ui::draw_progress(backup_recovery_ui::progress_presentation(
        progress_operation, backup_recovery_ui::STAGE_PREPARING_RECOVERY, done, total));
}
static void write_progress(uint32_t done, uint32_t total) {
    backup_recovery_ui::draw_progress(backup_recovery_ui::progress_presentation(
        progress_operation, backup_recovery_ui::STAGE_ERASING_WRITING_VERIFYING,
        done, total), battery_monitor::active_write_warning(millis()));
}

static int wait_choice(const char *keys) {
    ui::wait_released();
    uint32_t last_ping = millis();
    for (;;) {
        int k = ui::read_key();
        if (k && strchr(keys, k)) return k;
        delay(20);
        if (millis() - last_ping > 1000) {
            last_ping = millis();
            if (!engine::keepalive()) return 0;
        }
    }
}

static bool wait_result(const backup_recovery_ui::ResultPresentation &result,
                        const char *detail1 = nullptr, const char *detail2 = nullptr,
                        bool keepalive = true) {
    char diagnostics[384] = {};
    ui::copy_log_text(diagnostics, sizeof diagnostics);
    const backup_recovery_ui::DetailsText details = backup_recovery_ui::details_text(
        result, detail1, detail2, diagnostics);
    backup_recovery_ui::draw_result(result, detail1, detail2);
    ui::wait_released();
    uint32_t last_ping = millis();
    for (;;) {
        const backup_recovery_ui::ResultEffect effect =
            backup_recovery_ui::result_effect(ui::read_key(), result);
        if (effect == backup_recovery_ui::RESULT_EFFECT_ACKNOWLEDGE) {
            ui::wait_released();
            return true;
        }
        if (effect == backup_recovery_ui::RESULT_EFFECT_DETAILS) {
            backup_recovery_ui::DetailsViewport viewport;
            backup_recovery_ui::draw_details(result.header, details, viewport);
            ui::wait_released();
            for (;;) {
                const int key = ui::read_navigation_key();
                const contextual_ui::Input input = contextual_ui::map_key(key);
                if (backup_recovery_ui::details_back_requested(key)) break;
                if ((input == contextual_ui::INPUT_UP || input == contextual_ui::INPUT_DOWN) &&
                    backup_recovery_ui::scroll_details(
                        &viewport, input == contextual_ui::INPUT_UP ? -1 : 1,
                        backup_recovery_ui::details_line_count(
                            inspector_fonts::Barlow15, details))) {
                    backup_recovery_ui::draw_details(result.header, details, viewport);
                }
                delay(20);
                if (keepalive && millis() - last_ping > 1000) {
                    last_ping = millis();
                    if (!engine::keepalive()) return false;
                }
            }
            backup_recovery_ui::draw_result(result, detail1, detail2);
            ui::wait_released();
        }
        delay(20);
        if (keepalive && millis() - last_ping > 1000) {
            last_ping = millis();
            if (!engine::keepalive()) return false;
        }
    }
}

struct FlashSourceCtx {
    SdStream *stream;
    const fw::PackageInfo *pkg;
};

static bool flash_read_sector(void *ctx_ptr, uint32_t addr, uint8_t out[writer::SECTOR], char *err, size_t errlen) {
    FlashSourceCtx *c = (FlashSourceCtx *)ctx_ptr;
    if (!fw::read_flash_bytes(*c->stream, *c->pkg, addr, out, writer::SECTOR)) {
        snprintf(err, errlen, "SD read failed at 0x%05lX", (unsigned long)addr);
        return false;
    }
    return true;
}

static void flash_selected(const sdreadonly::CatalogEntry &entry) {
    char err[128] = {};
    SdStream stream;
    operation_log_support::begin(&operation_log,
                                 "Raw BIN installation with mandatory pre-installation backup",
                                 nullptr, entry.name);
    ui::clear_log();
    ui::console("Checking file", TFT_CYAN);
    ulog("%s (%lu B)", entry.name, (unsigned long)entry.size);
    if (!stream.open(entry.path)) {
        ui::console("Open failed", TFT_RED);
        ulog("Cannot open %s", entry.path);
        ui::status("Any key: back");
        ui::wait_released();
        while (!ui::read_key()) delay(20);
        operation_log_support::finish(&operation_log, "input file could not be opened");
        return;
    }

    fw::PackageInfo pkg;
    ui::status("Verifying package CRC...");
    if (!fw::inspect(stream, entry.name, &pkg, err, sizeof(err))) {
        stream.close();
        ui::console("Invalid file", TFT_RED);
        ulog("%s", err);
        ui::status("Any key: back");
        ui::wait_released();
        while (!ui::read_key()) delay(20);
        operation_log.line(millis(), "Error", err);
        operation_log_support::finish(&operation_log, "input validation failed");
        return;
    }
    if (pkg.kind != fw::KIND_BIN_APP) {
        stream.close();
        ui::console("Unsupported raw file", TFT_RED);
        ulog("FWSC packages must use the generic OTA installer.");
        ui::status("Any key: back");
        ui::wait_released();
        while (!ui::read_key()) delay(20);
        operation_log_support::finish(&operation_log, "unsupported raw input type");
        return;
    }

    ulog("ID: %s", pkg.identity);
    ulog("Payload: %lu KiB", (unsigned long)(pkg.flash_len / 1024));
    ulog("Connect FM-1 via USB-C.");
    ulog("Ensure FM-1 battery is sufficiently charged.");
    ulog("Unit OFF: switch ON when ready.");
    ulog("Unit ON:  auto MIDI soft-key.");
    ui::status("ENTER connect  ESC cancel");
    ui::wait_released();
    int k = 0;
    while (!(k = ui::read_key()) || !strchr("\n\x1b", k)) delay(20);
    if (k == 27) {
        stream.close();
        operation_log_support::finish(&operation_log, "cancelled before device connection");
        return;
    }

    // Connect: try USB_KEY first; if D+ is already high, fall back to USB-MIDI soft key!
    ui::clear_log();
    ui::console("Connecting", TFT_YELLOW);
    ulog("Switch FM-1 ON (or leave ON for MIDI)...");
    usbkey::KeyStats ks;
    engine::EnterResult er = engine::enter_download_mode({key_poll, calibrating, g0_cancel}, KEY_TIMEOUT_MS, &ks);
    jl::Info info;
    engine::ConnectResult cr = engine::CONN_NO_DEVICE;

    if (er == engine::ENTER_ALREADY_ON) {
        ulog("Unit is ON: trying USB-MIDI soft key...");
        ui::status("Sending MIDI soft key...");
        cr = engine::connect_midi(&info, err, sizeof(err));
    } else if (er == engine::ENTER_OK) {
        ui::status("Connecting USB Host...");
        cr = engine::connect(&info, err, sizeof(err));
    } else {
        stream.close();
        ui::console(er == engine::ENTER_CANCELLED ? "Cancelled" : "No answer", TFT_RED);
        ui::status("Any key: back");
        ui::wait_released();
        while (!ui::read_key()) delay(20);
        operation_log_support::finish(&operation_log,
            er == engine::ENTER_CANCELLED ? "cancelled during connection" : "device did not enter download mode");
        return;
    }

    if (cr != engine::CONN_OK) {
        stream.close();
        ui::console("Connect failed", TFT_RED);
        ulog("%s", err);
        ui::status("Any key: restart Cardputer");
        ui::wait_released();
        while (!ui::read_key()) delay(20);
        operation_log.line(millis(), "Error", err);
        operation_log_support::finish(&operation_log, "device connection failed");
        modes::restart_into(modes::GUIDED);
    }

    ui::console("Connected", TFT_GREEN);
    operation_log_support::device(&operation_log, info);
    ulog("%s | Flash %06lX %s", engine::unit.name, (unsigned long)info.flash_id,
         engine::flash_chip_name(info.flash_id));
    ulog("Chip key: %04X", info.chip_key);

    if (!engine::fm1_operation_allowed(engine::unit.model)) {
        stream.close();
        ui::console("Unsupported device", TFT_RED);
        ulog(engine::unit.model == engine::MODEL_SMK37 ? "SMK-37 is detected but raw installation is not supported."
                                                      : "Only a verified FM-1 can use raw installation.");
        ulog("Nothing written.");
        ui::status("Any key: restart");
        wait_choice("\n\x1b");
        operation_log_support::finish(&operation_log, "blocked: device is not a verified FM-1");
        modes::restart_into(modes::GUIDED);
    }

    if (!fw::verify_app_area(stream, pkg, info.chip_key, err, sizeof(err))) {
        stream.close();
        ui::console("Key mismatch", TFT_RED);
        ulog("%s", err);
        ui::status("Any key: restart");
        wait_choice("\n\x1b");
        operation_log.line(millis(), "Error", err);
        operation_log_support::finish(&operation_log, "blocked: firmware key verification failed");
        modes::restart_into(modes::GUIDED);
    }
    ulog("App CRC16 OK for key %04X!", info.chip_key);

    // Mandatory backup before writing
    engine::BackupResult backup_result;
    bool smk37_marks = false;
    progress_operation = backup_recovery_ui::OPERATION_RAW_INSTALL_BACKUP;
    backup_recovery_ui::draw_progress(backup_recovery_ui::progress_presentation(
        progress_operation, backup_recovery_ui::STAGE_READING_AND_SAVING_BACKUP, 0, 1));
    engine::BackupRequest backup_request;
    backup_request.reason = "Before Raw BIN installation";
    if (!engine::backup(info, backup_request, &backup_result, &smk37_marks, backup_progress)) {
        operation_log.flush();
        operation_log.line(millis(), "Mandatory backup", "failed; installation not started");
        stream.close();
        ulog("Nothing written.");
        const auto result = backup_recovery_ui::result_presentation(
            progress_operation, backup_recovery_ui::OUTCOME_BACKUP_FAILED,
            false, false, false);
        wait_result(result, "No verified backup file was created.");
        operation_log_support::finish(&operation_log, "mandatory pre-installation backup failed");
        modes::restart_into(modes::GUIDED);
    }
    const char *bak = backup_result.binary_path;
    operation_log.flush();
    operation_log.line(millis(), "Backup filename", bak);
    operation_log.line(millis(), "Backup verification", "device CRC32 and SD readback verified");
    operation_log.line(millis(), "Backup information file",
                       backup_result.metadata_written
                           ? backup_result.metadata_path : "could not be saved");
    if (!engine::backup_identity_safe(engine::unit.model, smk37_marks)) {
        stream.close();
        ui::console("Device mismatch", TFT_RED);
        ulog("SMK-37 calibration data was found during backup.");
        ulog("Nothing written.");
        ui::status("Any key: restart");
        wait_choice("\n\x1b");
        operation_log_support::finish(&operation_log, "blocked: backup revealed device identity mismatch");
        modes::restart_into(modes::GUIDED);
    }
    char backup_line[backup_metadata::PATH_SIZE];
    snprintf(backup_line, sizeof backup_line, "%s", bak);
    const auto backup_presentation = backup_recovery_ui::result_presentation(
        progress_operation, backup_recovery_ui::OUTCOME_SUCCESS,
        true, true, false, true, true);
    if (!wait_result(backup_presentation, backup_line,
            backup_result.metadata_written
                ? "CRC32 and SD readback verified. Information file saved."
                : "Backup verified. Information file could not be saved.")) {
        stream.close();
        operation_log_support::finish(&operation_log, "session lost after verified backup");
        modes::restart_into(modes::GUIDED);
    }

    FlashSourceCtx sctx{&stream, &pkg};
    uint32_t hi = writer::BOOT_AREA + pkg.flash_len;
    if (hi > writer::END) hi = writer::END;
    writer::Source src{
        entry.name,
        writer::BOOT_AREA,
        hi,
        0,
        0,
        flash_read_sector,
        &sctx,
    };

    progress_operation = backup_recovery_ui::OPERATION_RAW_INSTALL;
    backup_recovery_ui::draw_progress(backup_recovery_ui::progress_presentation(
        progress_operation, backup_recovery_ui::STAGE_PREPARING_RECOVERY, 0, writer::SECTORS));
    writer::Plan plan;
    if (!writer::plan_source(src, &plan, compare_progress, err, sizeof(err))) {
        stream.close();
        ulog("%s", err);
        const auto result = backup_recovery_ui::result_presentation(
            progress_operation, backup_recovery_ui::OUTCOME_RECOVERY_FAILED,
            true, false, false);
        wait_result(result, backup_line, err);
        operation_log.line(millis(), "Error", err);
        operation_log_support::finish(&operation_log, "installation planning failed");
        modes::restart_into(modes::GUIDED);
    }

    if (!plan.to_write && !plan.to_erase) {
        stream.close();
        ulog("Flash already matches %s.", entry.name);
        backup_recovery_ui::draw_progress(backup_recovery_ui::progress_presentation(
            progress_operation, backup_recovery_ui::STAGE_RESTARTING_DEVICE, 0, 0));
        const bool restarted = jl::restart(err, sizeof(err));
        operation_log.line(millis(), "Installation verification", "firmware already matched");
        operation_log.line(millis(), "Restart command", restarted ? "sent" : err);
        operation_log_support::finish(&operation_log, restarted ? "no change; restart sent"
                                                                  : "no change; restart failed");
        const auto result = backup_recovery_ui::result_presentation(
            progress_operation, restarted ? backup_recovery_ui::OUTCOME_NO_CHANGE
                                          : backup_recovery_ui::OUTCOME_RESTART_FAILED,
            true, true, restarted);
        char no_change_backup[72];
        snprintf(no_change_backup, sizeof no_change_backup, "Backup: %s", bak + 5);
        wait_result(result, no_change_backup,
                    restarted ? "Firmware already matched; restart was sent." : err,
                    false);
        modes::restart_into(modes::GUIDED);
    }

    ui::clear_log();
    ui::console("Ready to flash", TFT_ORANGE);
    ulog("File: %s", entry.name);
    ulog("Backup: %s", bak);
    ulog("Write: %lu, Erase: %lu sectors", (unsigned long)plan.to_write, (unsigned long)plan.to_erase);
    ulog("Kept: Boot 0x0000-0x3FFF & 0xFF000-");
    ui::status("ENTER / Y flash now   ESC cancel");
    int ch = wait_choice("\ny\x1b");
    if (ch != '\n' && ch != 'y') {
        stream.close();
        ulog("Cancelled: nothing written.");
        backup_recovery_ui::draw_progress(backup_recovery_ui::progress_presentation(
            progress_operation, backup_recovery_ui::STAGE_RESTARTING_DEVICE, 0, 0));
        const bool restarted = jl::restart(err, sizeof(err));
        operation_log.line(millis(), "Cancellation", "cancelled before writing");
        operation_log.line(millis(), "Restart command", restarted ? "sent" : err);
        operation_log_support::finish(&operation_log, "cancelled; nothing written");
        const auto result = backup_recovery_ui::result_presentation(
            progress_operation, backup_recovery_ui::OUTCOME_CANCELLED,
            true, true, restarted);
        wait_result(result, backup_line, restarted ? "Device restart command was sent." : err,
                    !restarted);
        modes::restart_into(modes::GUIDED);
    }
    if (!battery_protection::allow_start(battery_protection::OPERATION_RAW_INSTALL)) {
        stream.close();
        ulog("Cancelled: nothing written.");
        backup_recovery_ui::draw_progress(backup_recovery_ui::progress_presentation(
            progress_operation, backup_recovery_ui::STAGE_RESTARTING_DEVICE, 0, 0));
        const bool restarted = jl::restart(err, sizeof(err));
        operation_log.line(millis(), "Cancellation", "battery protection did not authorize writing");
        operation_log.line(millis(), "Restart command", restarted ? "sent" : err);
        operation_log_support::finish(&operation_log, "cancelled; nothing written");
        const auto result = backup_recovery_ui::result_presentation(
            progress_operation, backup_recovery_ui::OUTCOME_CANCELLED,
            true, true, restarted);
        wait_result(result, backup_line, restarted ? "Device restart command was sent." : err,
                    !restarted);
        modes::restart_into(modes::GUIDED);
    }

    progress_operation = backup_recovery_ui::OPERATION_RAW_INSTALL;
    backup_recovery_ui::draw_progress(backup_recovery_ui::progress_presentation(
        progress_operation, backup_recovery_ui::STAGE_ERASING_WRITING_VERIFYING,
        0, plan.to_write + plan.to_erase));
    uint32_t t0 = millis();
    if (!writer::apply_source(src, plan, ulog, write_progress, err, sizeof(err))) {
        operation_log.flush();
        operation_log.line(millis(), "Error", err);
        operation_log.line(millis(), "Installation verification", "failed");
        operation_log_support::finish(&operation_log, "raw BIN installation failed");
        stream.close();
        ulog("%s", err);
        ulog("Do NOT switch unit off!");
        const auto result = backup_recovery_ui::result_presentation(
            progress_operation, backup_recovery_ui::recovery_failure_outcome(err),
            true, false, false);
        wait_result(result, backup_line, err);
        modes::restart_into(modes::GUIDED);
    }
    stream.close();
    backup_recovery_ui::draw_progress(backup_recovery_ui::progress_presentation(
        progress_operation, backup_recovery_ui::STAGE_RESTARTING_DEVICE, 0, 0));
    const bool restarted = jl::restart(err, sizeof(err));
    operation_log.flush();
    operation_log.line(millis(), "Installation verification", "writer verification completed");
    operation_log.line(millis(), "Restart command", restarted ? "sent" : err);
    operation_log_support::finish(&operation_log, restarted ? "raw BIN installation verified; restart sent"
                                                            : "raw BIN installation verified; restart failed");
    ulog("Done in %lu s. Unit restarted.", (unsigned long)((millis() - t0) / 1000));
    const auto result = backup_recovery_ui::result_presentation(
        progress_operation, restarted ? backup_recovery_ui::OUTCOME_SUCCESS
                                      : backup_recovery_ui::OUTCOME_RESTART_FAILED,
        true, true, restarted);
    wait_result(result, backup_line,
                restarted ? "Firmware verified and device restart was sent." : err,
                !restarted);
    modes::restart_into(modes::GUIDED);
}

void flash_path(const char *path) {
    flash_path(path, SOURCE_SD_CARD);
}

void flash_path(const char *path, FirmwareSource source) {
    const firmware_dispatch::PathKind kind = firmware_dispatch::classify_path(path);
    if (kind == firmware_dispatch::PATH_GENERIC_OTA) {
        fm1_installation_ui::run_path(
            path, source == SOURCE_FIRMWARE_HUB ? fm1_installation_ui::SOURCE_FIRMWARE_HUB
                                                : fm1_installation_ui::SOURCE_SD_CARD);
        return;
    }
    if (kind != firmware_dispatch::PATH_RAW_BIN) {
        ui::clear_log();
        ui::console("Unsupported file", TFT_RED);
        ulog("Only FWSC and BIN firmware files are supported.");
        ui::status("Any key: back");
        ui::wait_released();
        while (!ui::read_key()) delay(20);
        return;
    }
    if (!sd_ready()) return;
    File f = SD.open(path, FILE_READ);
    if (!f) return;
    sdreadonly::CatalogEntry e{};
    snprintf(e.path, sizeof(e.path), "%s", path);
    const char *base = strrchr(path, '/');
    snprintf(e.name, sizeof(e.name), "%s", base ? base + 1 : path);
    e.size = (uint32_t)f.size();
    e.extension = sdreadonly::EXTENSION_BIN;
    f.close();
    flash_selected(e);
}

void run() {
    sdreadonly::FirmwareCatalogOwner catalog_owner;
    if (!catalog_owner) {
        ui::clear_log();
        ui::console("Advanced Raw BIN", ui::RED);
        ulog("Not enough memory to open the SD firmware browser.");
        ulog("No device operation was started.");
        ui::status("Any key: back");
        ui::wait_released();
        while (!ui::read_key()) delay(20);
        return;
    }
    sdreadonly::FirmwareCatalog &catalog = catalog_owner.get();
    sdreadonly::CatalogOptions options;
    options.filters = sdreadonly::FILTER_BIN;
    options.maximum_size = UINT32_MAX;
    sdreadonly::CatalogPage page;
    auto index = sdreadonly::make_session_index();
    uint32_t index_generation = 0;
    const auto scan_live = [&](const sdreadonly::CatalogOptions &page_options) {
        scan_sd(catalog, page_options);
    };
    const auto scan_page = [&](const sdreadonly::CatalogOptions &page_options) {
        if (index && index_generation != sd_mount_generation()) index->invalidate();
        if (!index) { scan_live(page_options); return; }
        if (!index->ready()) {
            if (!index->capture(catalog, page_options, scan_live) || !sd_ok) {
                index.reset();
                return;
            }
            index_generation = sd_mount_generation();
        }
        index->load_page(catalog, page_options);
    };
    page.first(catalog, options, scan_page);
    sd_firmware_browser_ui::CatalogView view{&catalog, sdreadonly::FILTER_BIN,
                                            nullptr, false, nullptr, &page};
    sd_firmware_browser_ui::State state = sd_firmware_browser_ui::initial_state(view);
    const auto refresh = [&](const char *path) {
        if (index) index->invalidate();
        const bool moved_back = page.refresh(catalog, options, scan_page);
        state = sd_firmware_browser_ui::initial_state(view,
                    moved_back ? catalog.count() - 1 : state.selection);
        sd_firmware_browser_ui::restore_path(&state, view, path);
    };
    const auto draw = [&]() {
        view.session_index = index.get();
        sd_firmware_browser_ui::draw_browser("Advanced Raw BIN", view, state,
                                             {"BACK", "DETAILS", "OPEN"},
                                             sd_ok ? "No BIN files" : "No SD card");
    };
    draw();
    ui::wait_released();

    for (;;) {
        const int k = ui::read_navigation_key();
        if (!k) {
            delay(15);
            continue;
        }
        if (k == 'r') {
            char selected_path[sdreadonly::MAX_CATALOG_PATH] = {};
            const sdreadonly::CatalogEntry *selected = sd_firmware_browser_ui::entry(view, state.selection);
            if (selected) snprintf(selected_path, sizeof selected_path, "%s", selected->path);
            refresh(selected_path);
            draw();
            ui::wait_released();
            continue;
        }
        uint16_t selected = 0;
        const sd_firmware_browser_ui::Effect effect = sd_firmware_browser_ui::transition(
            &state, view, contextual_ui::map_key(k), &selected);
        if (effect == sd_firmware_browser_ui::EFFECT_PREVIOUS_PAGE ||
            effect == sd_firmware_browser_ui::EFFECT_NEXT_PAGE) {
            const bool previous = effect == sd_firmware_browser_ui::EFFECT_PREVIOUS_PAGE;
            char path[sdreadonly::MAX_CATALOG_PATH] = {};
            const auto *current = sd_firmware_browser_ui::entry(view, state.selection);
            if (current) snprintf(path, sizeof path, "%s", current->path);
            const bool moved = page.move(catalog, options, scan_page, previous);
            state = sd_firmware_browser_ui::initial_state(view,
                moved ? (previous ? catalog.count() - 1 : 0) : state.selection);
            if (!moved) sd_firmware_browser_ui::restore_path(&state, view, path);
            draw();
            continue;
        }
        if (effect == sd_firmware_browser_ui::EFFECT_BACK) {
            ui::wait_released();
            return;
        }
        if (effect == sd_firmware_browser_ui::EFFECT_REDRAW) {
            draw();
        } else if (effect == sd_firmware_browser_ui::EFFECT_DETAILS) {
            sd_firmware_browser_ui::show_file_details(catalog.entry(selected), "Raw BIN Details");
            draw();
            ui::wait_released();
        } else if (effect == sd_firmware_browser_ui::EFFECT_SELECT) {
            const sdreadonly::CatalogEntry selected_entry = catalog.entry(selected);
            ui::wait_released();
            const bool rebuild_index = index != nullptr;
            index.reset();  // The optional browsing allocation is never held during a write.
            flash_path(selected_entry.path);
            if (rebuild_index) index = sdreadonly::make_session_index();
            refresh(selected_entry.path);
            draw();
            ui::wait_released();
        }
    }
}

}  // namespace flasher
