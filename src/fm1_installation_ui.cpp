#include "fm1_installation_ui.h"

#include <Arduino.h>
#include <esp_system.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <stdio.h>
#include <string.h>

#include "firmware_dispatch.h"
#include "fm1_ota_preflight.h"
#include "inspection_presenter.h"
#include "inspector_fonts.h"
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

static sdreadonly::FirmwareCatalog catalog;
static fm1_ota_preflight::Workspace workspace;

struct PreparationDiagnostics {
    uint32_t started_ms = 0;
    fm1_fwsc_package::Stage last_stage = fm1_fwsc_package::STAGE_COMPLETE;
};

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
    return ui::read_key() == 27;
}

void preparation_yield(void *) {
    delay(0);
}

void preparation_checkpoint(void *context, fm1_fwsc_package::Stage stage,
                            uint32_t processed, uint32_t total) {
    PreparationDiagnostics &diagnostics = *static_cast<PreparationDiagnostics *>(context);
    if (stage == diagnostics.last_stage) return;
    diagnostics.last_stage = stage;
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

void show_file_details(const sdreadonly::CatalogEntry &entry) {
    static constexpr int TEXT_WIDTH = 224;
    static constexpr int TEXT_Y = 29;
    const uint16_t filename_lines = ui_type::wrapped_line_count(
        inspector_fonts::BarlowMedium18, entry.name, TEXT_WIDTH);
    const uint16_t line_count = filename_lines + 2;
    sd_firmware_browser_ui::DetailState state;
    char size[24];
    inspection_presenter::format_size(entry.size, size, sizeof size);

    for (;;) {
        lcd.startWrite();
        lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
        char position[16];
        snprintf(position, sizeof position, "%u/%u", static_cast<unsigned>(state.scroll) + 1,
                 static_cast<unsigned>(sd_firmware_browser_ui::maximum_detail_scroll(line_count)) + 1);
        ui_present::instrument_header("File Details", position);
        for (uint8_t row = 0; row < sd_firmware_browser_ui::DETAIL_VISIBLE_LINES; ++row) {
            const uint16_t line = state.scroll + row;
            if (line >= line_count) break;
            char text[sdreadonly::MAX_CATALOG_NAME + 16];
            if (line < filename_lines) {
                ui_type::wrapped_line_at(inspector_fonts::BarlowMedium18, entry.name,
                                         TEXT_WIDTH, line, text, sizeof text);
            } else if (line == filename_lines) {
                snprintf(text, sizeof text, "Size: %s", size);
            } else {
                snprintf(text, sizeof text, "Type: %s",
                         sd_firmware_browser_ui::file_type_hint(entry.extension));
            }
            ui_present::instrument_body_line(TEXT_Y + row * inspector_fonts::BarlowMedium18.line_height,
                                             text);
        }
        if (state.scroll > 0)
            lcd.fillTriangle(238, 27, 236, 32, 239, 32, ui_present::COLOR_PALE_ORANGE);
        if (state.scroll < sd_firmware_browser_ui::maximum_detail_scroll(line_count))
            lcd.fillTriangle(238, 105, 236, 100, 239, 100, ui_present::COLOR_PALE_ORANGE);
        ui_present::instrument_action_bar({"BACK", nullptr, nullptr});
        lcd.endWrite();
        ui::wait_released();
        for (;;) {
            const int key = ui::read_key();
            if (!key) { delay(15); continue; }
            const sd_firmware_browser_ui::DetailEffect effect =
                sd_firmware_browser_ui::detail_transition(&state, line_count,
                                                          contextual_ui::map_key(key));
            if (effect == sd_firmware_browser_ui::DETAIL_EFFECT_REDRAW) break;
            if (effect == sd_firmware_browser_ui::DETAIL_EFFECT_BACK) {
                ui::wait_released();
                return;
            }
        }
    }
}

bool select_fwsc(sdreadonly::CatalogEntry *selected) {
    if (!selected) return false;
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
    sdreadonly::scan_firmware_catalog(&catalog, options);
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

    sd_firmware_browser_ui::State state = sd_firmware_browser_ui::initial_state(catalog.count());
    for (;;) {
        lcd.startWrite();
        lcd.fillScreen(ui_present::COLOR_DARK_TEAL);
        char position[16];
        snprintf(position, sizeof position, "%u/%u", static_cast<unsigned>(state.selection) + 1,
                 static_cast<unsigned>(catalog.count()));
        ui_present::instrument_header("SD Firmware", position);
        for (uint8_t row = 0; row < sd_firmware_browser_ui::VISIBLE_ROWS; ++row) {
            const uint16_t i = state.first_visible + row;
            if (i >= catalog.count()) break;
            const int y = sd_firmware_browser_ui::LIST_Y +
                          row * (sd_firmware_browser_ui::ROW_HEIGHT + sd_firmware_browser_ui::ROW_GAP);
            ui_present::list_row(sd_firmware_browser_ui::LIST_X, y,
                                 sd_firmware_browser_ui::ROW_WIDTH,
                                 sd_firmware_browser_ui::ROW_HEIGHT,
                                 catalog.entry(i).name, i == state.selection,
                                 ui_present::ICON_FIRMWARE);
        }
        if (state.first_visible > 0)
            lcd.fillTriangle(238, 27, 236, 32, 239, 32, ui_present::COLOR_PALE_ORANGE);
        if (state.first_visible + sd_firmware_browser_ui::VISIBLE_ROWS < catalog.count())
            lcd.fillTriangle(238, 105, 236, 100, 239, 100, ui_present::COLOR_PALE_ORANGE);
        ui_present::instrument_action_bar({"BACK", "DETAILS", "OPEN"});
        lcd.endWrite();
        ui::wait_released();
        for (;;) {
            const int key = ui::read_key();
            if (!key) { delay(15); continue; }
            uint16_t selection = 0;
            const sd_firmware_browser_ui::Effect effect = sd_firmware_browser_ui::transition(
                &state, catalog.count(), contextual_ui::map_key(key), &selection);
            if (effect == sd_firmware_browser_ui::EFFECT_REDRAW) break;
            if (effect == sd_firmware_browser_ui::EFFECT_BACK) return false;
            if (effect == sd_firmware_browser_ui::EFFECT_DETAILS) {
                show_file_details(catalog.entry(selection));
                break;
            }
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
                      fm1_fwsc_package::Package *package) {
    if (!stream || !report || !package) return false;
    ui::clear_log();
    ui::console("Preparing Firmware", ui::YELLOW);
    ulog("Opening %s", selected.name);
    const esp_reset_reason_t reset_reason = esp_reset_reason();
    ulog("Reset reason: %s (%d)", reset_reason_name(reset_reason), static_cast<int>(reset_reason));
    ui::status("Validating actual file... ESC cancel");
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
    fm1_fwsc_package::Options options;
    options.cancel = preparation_cancel;
    options.yield = preparation_yield;
    options.checkpoint = preparation_checkpoint;
    options.checkpoint_context = &diagnostics;
    return fm1_ota_preflight::prepare_package(*stream, selected.name, report, &workspace,
                                              options, package);
}

bool wait_continue(const char *status) {
    ui::status("%s", status);
    ui::wait_released();
    for (;;) {
        const int key = ui::read_key();
        if (!key) { delay(15); continue; }
        if (key == 27) return false;
        if (key == '\n' || key == '/' || key == ui_key::RIGHT) return true;
    }
}

bool review_package(const fm1_ota_preflight::PackageReport &package) {
    ui::clear_log();
    ui::console("Package Validation",
                package.status == fm1_ota_preflight::PACKAGE_PREPARED_CANDIDATE ? ui::GREEN : ui::RED);
    char size[24];
    inspection_presenter::format_size(package.file_size, size, sizeof size);
    ulog("File: %s", package.filename);
    ulog("Size: %s", size);
    ulog("FWSC: %s", package.format_identity[0] ? package.format_identity : "unknown");
    ulog("Class: %s", package.package_class[0] ? package.package_class : "unsupported");
    ulog("Logical: %lu bytes", static_cast<unsigned long>(package.logical_size));
    ulog("Validation: %s", fm1_ota_preflight::package_status_name(package.status));
    ulog("Application: %lu bytes", static_cast<unsigned long>(package.application_size));
    ulog("Loader: %lu bytes", static_cast<unsigned long>(package.loader_size));
    if (!wait_continue("ENTER details  ESC cancel")) return false;

    static constexpr uint8_t COMPONENTS_PER_PAGE = 7;
    for (uint8_t first = 0; first < package.component_count; first += COMPONENTS_PER_PAGE) {
        ui::clear_log();
        ui::console("FWSC Components", ui::CYAN);
        ulog("Components: %u", package.component_count);
        const uint8_t end = package.component_count - first < COMPONENTS_PER_PAGE
                                ? package.component_count : first + COMPONENTS_PER_PAGE;
        for (uint8_t i = first; i < end; ++i) {
            const fm1_ota_preflight::ComponentSummary &component = package.components[i];
            ulog("%s T%u %luB %s%s", component.name,
                 static_cast<unsigned>(component.type), static_cast<unsigned long>(component.size),
                 component.encrypted ? "ENC" : (component.crc_verified ? "CRC OK" : "CRC FAIL"),
                 component.opaque_preserved ? " PRESERVED" : "");
        }
        if (!wait_continue(end < package.component_count
                               ? "ENTER more parts  ESC cancel"
                               : "ENTER hashes  ESC cancel")) return false;
    }

    ui::clear_log();
    ui::console("Package Hashes",
                package.status == fm1_ota_preflight::PACKAGE_PREPARED_CANDIDATE ? ui::GREEN : ui::RED);
    ulog("SHA-256:");
    ulog("%.32s", package.package_sha256[0] ? package.package_sha256 : "not available");
    if (package.package_sha256[0]) ulog("%s", package.package_sha256 + 32);
    ulog("Loader SHA-256:");
    ulog("%.32s", package.loader_sha256[0] ? package.loader_sha256 : "not available");
    if (package.loader_sha256[0]) ulog("%s", package.loader_sha256 + 32);
    ulog("Result: %s", package.reason);
    if (package.status != fm1_ota_preflight::PACKAGE_PREPARED_CANDIDATE) {
        ui::status("Any key: back");
        wait_back();
        return false;
    }
    return wait_continue("ENTER identify FM-1  ESC cancel");
}

fm1_ota_preflight::CapabilityStatus capability_status(host::MidiCapabilityStatus status) {
    switch (status) {
        case host::MIDI_CAPABILITY_OK: return fm1_ota_preflight::CAPABILITY_VALID;
        case host::MIDI_CAPABILITY_TIMED_OUT: return fm1_ota_preflight::CAPABILITY_TIMED_OUT;
        case host::MIDI_CAPABILITY_MALFORMED: return fm1_ota_preflight::CAPABILITY_MALFORMED;
        case host::MIDI_CAPABILITY_UNSUPPORTED: return fm1_ota_preflight::CAPABILITY_UNSUPPORTED;
        case host::MIDI_CAPABILITY_TRANSPORT_FAILED: return fm1_ota_preflight::CAPABILITY_TRANSPORT_FAILED;
        default: return fm1_ota_preflight::CAPABILITY_NOT_QUERIED;
    }
}

fm1_ota_preflight::TargetReport identify_target() {
    ui::clear_log();
    ui::console("Identify FM-1", ui::YELLOW);
    ulog("Read-only USB-MIDI commands 0x11 and 0x31.");
    ulog("Connect the powered-on original FM-1.");
    ui::status("Waiting for USB-MIDI...");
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
        diagnostic.status == host::MIDI_CAPABILITY_OK ? &diagnostic.capability : nullptr);
    if (!identified && error[0]) snprintf(target.reason, sizeof target.reason, "%s", error);
    return target;
}

bool review_summary(const fm1_ota_preflight::PackageReport &package,
                     const fm1_ota_preflight::TargetReport &target,
                     const official_legacy_ota::Selection &selection,
                     bool selected) {
    ui::clear_log();
    ui::console("Installation 1/3", ui::ORANGE);
    ulog("Firmware: %s", package.format_identity);
    ulog("Package class: %s", package.package_class);
    ulog("Package SHA-256:");
    ulog("%.32s", package.package_sha256);
    ulog("%s", package.package_sha256 + 32);
    if (!wait_continue("ENTER next  ESC cancel")) return false;

    ui::clear_log();
    ui::console("Installation 2/3", ui::ORANGE);
    ulog("Loader SHA-256:");
    ulog("%.32s", package.loader_sha256);
    ulog("%s", package.loader_sha256 + 32);
    ulog("USB: %04X:%04X", target.vid, target.pid);
    ulog("Identity: %s", target.identity[0] ? target.identity : "not identified");
    ulog("Capability: %s", fm1_ota_preflight::capability_status_name(target.capability));
    if (!wait_continue("ENTER next  ESC cancel")) return false;

    ui::clear_log();
    ui::console("Installation 3/3",
                fm1_ota_preflight::preparation_ready(package, target) ? ui::ORANGE : ui::RED);
    ulog("Update mode: %s", selected ? official_legacy_ota::mode_name(selection.mode) : "BLOCKED");
    ulog("Target: %s", fm1_ota_preflight::target_status_name(target.status));
    ulog("Preflight: %s", fm1_ota_preflight::preparation_ready(package, target) ? "CANDIDATE READY" : "BLOCKED");
    ulog("Reason: %s", selected ? selection.reason : selection.reason[0] ? selection.reason : target.reason);
    ulog("Risk: interruption may leave the FM-1 unusable.");
    ulog("Do not start if Cardputer or FM-1 power is low.");
    return true;
}

bool installation_cancel(void *) {
    return ui::read_key() == 27;
}

const char *progress_name(official_legacy_ota::Stage stage) {
    switch (stage) {
        case official_legacy_ota::STAGE_IDENTIFY: return "Connecting to FM-1";
        case official_legacy_ota::STAGE_AUTHORIZE: return "Staging loader";
        case official_legacy_ota::STAGE_LOADER: return "Staging loader";
        case official_legacy_ota::STAGE_RECONNECT_LOADER: return "Waiting for FM-1 to reconnect";
        case official_legacy_ota::STAGE_APPLICATION: return "Installing firmware";
        case official_legacy_ota::STAGE_RECONNECT_APPLICATION: return "Waiting for FM-1 to reconnect";
        case official_legacy_ota::STAGE_VERIFY: return "Verifying installation";
        case official_legacy_ota::STAGE_DONE: return "Installation verified";
        default: return "Installation";
    }
}

void installation_progress(void *, official_legacy_ota::Stage stage, uint8_t percent) {
    ui::clear_log();
    ui::console(progress_name(stage), stage == official_legacy_ota::STAGE_DONE ? ui::GREEN : ui::YELLOW);
    ulog("Progress: %u%%", static_cast<unsigned>(percent));
    ui::status("ESC cancel");
}

void show_result(official_legacy_ota_transport::Result result,
                 const official_legacy_ota::Session &session) {
    ui::clear_log();
    const bool success = result == official_legacy_ota_transport::RESULT_COMPLETE;
    ui::console(success ? "Installation Verified" : "Installation Failed",
                success ? ui::GREEN : ui::RED);
    ulog("Result: %s", official_legacy_ota_transport::result_text(result));
    if (result == official_legacy_ota_transport::RESULT_SESSION_FAILED)
        ulog("Reason: %s", session.failure_text());
    if (result == official_legacy_ota_transport::RESULT_INTERRUPTED_ACTIVE_UPDATE)
        ulog("The update was interrupted after activation.");
    else if (result == official_legacy_ota_transport::RESULT_CANCELLED_BEFORE_ACTIVATION)
        ulog("Cancelled before firmware activation.");
    ui::status("Any key: restart Advanced");
    wait_back();
}

void installation_confirmation(const fm1_ota_preflight::PackageReport &package_report,
                               const fm1_fwsc_package::Package &package,
                               const fm1_ota_preflight::TargetReport &target) {
    official_legacy_ota::SessionConfig config;
    official_legacy_ota::Selection selection;
    bool selected = fm1_ota_preflight::select_installation(package, target, false,
                                                           &config, &selection);
    if (!review_summary(package_report, target, selection, selected)) return;
    const bool ready = fm1_ota_preflight::preparation_ready(package_report, target) && selected;
    fm1_ota_preflight::ConfirmationState state = fm1_ota_preflight::CONFIRM_REVIEW;
    ui::status(ready ? "ENTER arm installation  ESC cancel" : "Any key: restart");
    ui::wait_released();
    for (;;) {
        const int key = ui::read_key();
        if (!key) { delay(15); continue; }
        fm1_ota_preflight::ConfirmationInput input = fm1_ota_preflight::CONFIRM_INPUT_NONE;
        if (key == 27) input = fm1_ota_preflight::CONFIRM_INPUT_CANCEL;
        else if (key == '\n') input = fm1_ota_preflight::CONFIRM_INPUT_ENTER;
        else if (key == 'l') input = fm1_ota_preflight::CONFIRM_INPUT_LOCK_KEY;
        state = fm1_ota_preflight::confirm_transition(state, input, ready);
        if (!ready || state == fm1_ota_preflight::CONFIRM_CANCELLED) return;
        if (state == fm1_ota_preflight::CONFIRM_ARMED) {
            if (selection.confirmation_required &&
                !fm1_ota_preflight::select_installation(package, target, true,
                                                        &config, &selection)) {
                ui::clear_log();
                ui::console("Installation Blocked", ui::RED);
                ulog("Reason: %s", selection.reason);
                ui::status("Any key: restart Advanced");
                wait_back();
                return;
            }
            if (selection.mode == official_legacy_ota::MODE_MIGRATION) {
                ui::clear_log();
                ui::console("Installation Blocked", ui::RED);
                ulog("Reason: migration selection did not resolve to an executable protocol.");
                ui::status("Any key: restart Advanced");
                wait_back();
                return;
            }
            ui::clear_log();
            ui::console("Ready to Install", ui::ORANGE);
            ulog("File: %s", package_report.filename);
            ulog("Target: %s", target.identity);
            ulog("Mode: %s", official_legacy_ota::mode_name(selection.mode));
            ulog("Keep both devices powered and connected.");
            ui::status("Press L to INSTALL  ESC cancel");
        } else if (state == fm1_ota_preflight::CONFIRM_LOCKED) {
            official_legacy_ota::Session session;
            const official_legacy_ota_transport::Result result =
                official_legacy_ota_hardware::run(&session, package, config, selection, 12000,
                                                  installation_cancel, nullptr,
                                                  installation_progress, nullptr);
            if (result != official_legacy_ota_transport::RESULT_INVALID_ARGUMENT ||
                official_legacy_ota_hardware::enabled()) {
                show_result(result, session);
                return;
            }
            ui::clear_log();
            ui::console("Installation Locked", ui::ORANGE);
            ulog("Mode: %s", official_legacy_ota::mode_name(selection.mode));
            ulog("Installation engine is integrated but hardware activation remains disabled.");
            ulog("No firmware data was sent or written.");
            ui::status("Any key: restart Advanced");
            wait_back();
            return;
        }
    }
}

void run_selected(const sdreadonly::CatalogEntry &selected, modes::Mode return_mode) {
    sdreadonly::SdFileStream stream;
    fm1_ota_preflight::PackageReport package;
    fm1_fwsc_package::Package prepared_package;
    if (!prepare_selected(selected, &stream, &package, &prepared_package)) return;
    if (review_package(package)) {
        const fm1_ota_preflight::TargetReport target = identify_target();
        installation_confirmation(package, prepared_package, target);
    }
    stream.close();
    modes::restart_into(return_mode);
}

}  // namespace

void run() {
    sdreadonly::CatalogEntry selected;
    if (!select_fwsc(&selected)) return;
    run_selected(selected, modes::ADVANCED);
}

void run_from_home() {
    sdreadonly::CatalogEntry selected;
    if (!select_fwsc(&selected)) return;
    run_selected(selected, modes::GUIDED);
}

void run_path(const char *path) {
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
    run_selected(selected, modes::GUIDED);
}

}  // namespace fm1_installation_ui