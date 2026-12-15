// The guided mode: the whole rescue as a few clear steps, one a screen. Each
// step that needs the user waits for its own key (1, 2, 3, Y, ...), so a key
// pressed twice never skips a step; everything else goes on by itself.
//
//   home     ENTER        start (A: the advanced mode)
//   1        switch it off
//   2        connect the cable
//   3        a backup card (optional; shows whether one is in)
//            switch it on: the Cardputer waits for it, connects, finds out
//            which unit it is
//            backup (with a card) or, without one, C: go on without
//            checking
//   Y        repair (confirm)
//            repairing, verified, the unit restarted
//   ENTER    done
//
// A problem shows what to do and its own "try again" key; V shows the log.
#include "guided.h"

#include "advanced.h"
#include "backup_recovery_ui.h"
#include "battery_monitor.h"
#include "battery_protection.h"
#include "engine.h"
#include "flasher.h"
#include "fm1_installation_ui.h"
#include "hub.h"
#include "inspector_fonts.h"
#include "modes.h"
#include "operation_log_support.h"
#include "rescue_ui.h"
#include "sdcard.h"
#include "ui.h"
#include "writer.h"

using engine::unit;

namespace guided {

static constexpr uint32_t KEY_TIMEOUT_MS = 90000;
static backup_recovery_ui::Operation progress_operation =
    backup_recovery_ui::OPERATION_GUIDED_RESCUE;
static installation_log::Recorder operation_log;

struct Page {
    const char *art;
    uint16_t accent;
    const char *title, *body, *key, *hint;
    const char *right;  // the footer's small grey label
};

static const char *primary_label(const Page &p, const char *keys) {
    if (p.key && strcmp(p.key, "7") == 0) return "RETRY";
    if (p.hint && strstr(p.hint, "try again")) return "RETRY";
    if (p.hint && strstr(p.hint, "repair")) return "RESCUE";
    if (p.hint && strstr(p.hint, "finish")) return "DONE";
    if (strchr(keys, '6')) return "RETRY";
    return p.key ? "NEXT" : nullptr;
}

static void show(const Page &p, const char *keys = "", bool details = false) {
    const bool numeric_left = strchr(keys, '4');
    const bool numeric_center = strchr(keys, '5');
    const bool can_back = strchr(keys, 27) && !numeric_left;
    ui::page(p.art, p.accent, p.title, p.body, p.key, p.hint, p.right,
             {numeric_left ? (p.title && strstr(p.title, "already") ? "OFF" : "RETRY") :
                             (can_back ? "BACK" : nullptr),
              numeric_center ? "RETRY" : (details ? "DETAILS" : nullptr), primary_label(p, keys)});
}

// Shows p and waits for one of `keys` (27 = ESC). V shows the log (on pages
// with `details`), any key back. With `session` the loader is kept busy, and
// a lost unit returns 0. tick runs while waiting (a live line, a spinner).
static int ask(const Page &p, const char *keys, bool details = false, bool session = false,
               void (*tick)() = nullptr) {
    show(p, keys, details);
    ui::wait_released();
    uint32_t last_ping = millis();
    for (;;) {
        int k = ui::read_key();
        const int primary = strchr(keys, 'y') ? 'y' :
                            (strchr(keys, '7') ? '7' :
                             (strchr(keys, 'c') ? 'c' :
                              (strchr(keys, '6') ? '6' :
                               (strchr(keys, '\n') ? '\n' : 0))));
        k = rescue_ui::map_soft_key(k, {strchr(keys, '4') ? '4' : (strchr(keys, 27) ? 27 : 0),
                                        strchr(keys, '5') ? '5' : (details ? 'v' : 0), primary});
        if (k && strchr(keys, k)) {
            ui::wait_released();
            return k;
        }
        if (k == 'v' && details) {
            ui::show_console();
            ui::wait_released();
            while (!ui::read_key()) delay(20);
            show(p, keys, details);
            ui::wait_released();
        }
        if (tick) tick();
        delay(20);
        if (session && millis() - last_ping > 1000) {
            last_ping = millis();
            if (!engine::keepalive()) return 0;
        }
    }
}

[[noreturn]] static void finish() {
    operation_log_support::finish(&operation_log, "guided rescue ended before final outcome");
    modes::restart_into(modes::GUIDED);
}

static bool wait_result(const backup_recovery_ui::ResultPresentation &result,
                        const char *detail1 = nullptr, const char *detail2 = nullptr,
                        bool session = true) {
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
                if (session && millis() - last_ping > 1000) {
                    last_ping = millis();
                    if (!engine::keepalive()) return false;
                }
            }
            backup_recovery_ui::draw_result(result, detail1, detail2);
            ui::wait_released();
        }
        delay(20);
        if (session && millis() - last_ping > 1000) {
            last_ping = millis();
            if (!engine::keepalive()) return false;
        }
    }
}

// The unit back to its firmware, the Cardputer back to the start.
[[noreturn]] static void leave(bool restart_unit) {
    char err[96];
    if (restart_unit) {
        const bool restarted = jl::restart(err, sizeof err);
        if (operation_log.active())
            operation_log.line(millis(), "Restart command", restarted ? "sent" : err);
    }
    operation_log_support::finish(&operation_log, "guided rescue ended before completion");
    finish();
}

// ---------------------------------------------------------------------------
// Live parts of the pages

static void sd_tick() {
    static uint32_t last;
    static int shown = -1;
    if (millis() - last < 1500 && shown >= 0) return;
    last = millis();
    int now = sd_ready() ? 1 : 0;
    if (now != shown) {
        shown = now;
        ui::note(now ? ui::GREEN : ui::GREY, now ? "Card found" : "No card");
    }
}

static bool key_poll(const usbkey::KeyStats *) {
    static uint32_t last_yield;
    uint32_t now = millis();
    if (now - last_yield > 500) {
        last_yield = now;
        vTaskDelay(1);
    }
    // ESC and the displayed left soft key cancel; previous step keys do not.
    M5Cardputer.update();
    auto &kb = M5Cardputer.Keyboard;
    if (kb.isChange() && kb.isPressed()) {
        auto st = kb.keysState();
        if (st.del || (!st.word.empty() && (st.word[0] == '`' || st.word[0] == '4'))) return true;
    }
    return false;
}

static void answered(bool) { ui::page("connecting", ui::CYAN, "Connecting", "Keep it switched on and plugged in.", nullptr, nullptr); }
static bool no_cancel() { return false; }
static void backup_progress(engine::BackupStage stage, uint32_t done, uint32_t total) {
    backup_recovery_ui::draw_progress(backup_recovery_ui::progress_presentation(
        progress_operation,
        stage == engine::BACKUP_VERIFYING_SD
            ? backup_recovery_ui::STAGE_VERIFYING_BACKUP
            : backup_recovery_ui::STAGE_READING_AND_SAVING_BACKUP,
        done, total));
}
static void plan_progress(uint32_t done, uint32_t total) {
    backup_recovery_ui::draw_progress(backup_recovery_ui::progress_presentation(
        progress_operation, backup_recovery_ui::STAGE_PREPARING_RECOVERY, done, total));
}
static void write_bar(uint32_t done, uint32_t total) {
    backup_recovery_ui::draw_progress(backup_recovery_ui::progress_presentation(
        progress_operation, backup_recovery_ui::STAGE_ERASING_WRITING_VERIFYING,
        done, total), battery_monitor::active_write_warning(millis()));
}

// ---------------------------------------------------------------------------
// Steps

// Switch on, download mode, connection. False: back to the start.
static bool connect(jl::Info *info) {
    for (;;) {
        Page on = {"switch_on", ui::GREEN, "Switch it on", "Turn the synth on now. The Cardputer takes it from there.",
                   nullptr, "Waiting for it...  esc cancels", nullptr};
        show(on, "\x1b");
        usbkey::KeyStats ks;
        engine::EnterResult r = engine::enter_download_mode({key_poll, answered, no_cancel}, KEY_TIMEOUT_MS, &ks);
        if (r == engine::ENTER_CANCELLED) return false;
        if (r == engine::ENTER_ALREADY_ON) {
            Page p = {"switch_off", ui::ORANGE, "It's already on", "ENTER: try USB-MIDI soft-key\n4: switched off", "ENTER",
                      "MIDI soft-key", "4:off esc"};
            int k = ask(p, "\n4m\x1b");
            if (k == '\n' || k == 'm') {
                char err[96];
                ui::page("connecting", ui::CYAN, "MIDI Soft-Key", "Sending download command over USB MIDI...", nullptr, nullptr);
                engine::ConnectResult c = engine::connect_midi(info, err, sizeof err);
                if (c == engine::CONN_OK) return true;
                Page q = {"error", ui::RED, "MIDI failed", "Switch the synth off and use USB key.", "ENTER", "try again",
                          "esc"};
                if (ask(q, "\n4\x1b", true) == 27) finish();
                modes::restart_into(modes::GUIDED_SWITCH_ON);
            }
            if (k == 27) {
                usbkey::restore_usb_serial();
                return false;
            }
            continue;
        }
        if (r != engine::ENTER_OK) {
            Page p = {"error", ui::RED, "No answer",
                      ks.alive ? "Was it on before? Switch it off." : "Check the cable and that it's charged. Switch it off.",
                      "ENTER", "to try again", "esc"};
            if (ask(p, "\n4\x1b", true) == 27) return false;
            continue;
        }
        char err[96];
        engine::ConnectResult c = engine::connect(info, err, sizeof err);
        if (c == engine::CONN_OK) return true;
        // the USB host is up: a new try starts with a restart of the Cardputer
        Page p = c == engine::CONN_NOT_ROM
                     ? Page{"error", ui::ORANGE, "It started normally", "Its own firmware is running. Switch it off.", "ENTER",
                            "to try again", "esc"}
                     : Page{"error", ui::RED, "No connection", "Switch the synth off, check the cable.", "ENTER", "to try again",
                            "esc"};
        if (ask(p, "\n4\x1b", true) == 27) finish();
        modes::restart_into(modes::GUIDED_SWITCH_ON);
    }
}

// The backup, or going on without one. False: stop (nothing written).
static bool backup_or_not(const jl::Info &info, char *backup_path, size_t path_length) {
    for (;;) {
        if (sd_ready()) {
            progress_operation = backup_recovery_ui::OPERATION_RESCUE_BACKUP;
            backup_recovery_ui::draw_progress(backup_recovery_ui::progress_presentation(
                progress_operation, backup_recovery_ui::STAGE_READING_AND_SAVING_BACKUP, 0, 1));
            bool smk = false;
            engine::BackupRequest request;
            request.reason = "Before Guided Rescue";
            engine::BackupResult backup_result;
            if (engine::backup(info, request, &backup_result, &smk, backup_progress)) {
                snprintf(backup_path, path_length, "%s", backup_result.binary_path);
                operation_log.flush();
                operation_log.line(millis(), "Backup filename", backup_path);
                operation_log.line(millis(), "Backup verification",
                                   "device CRC32 and SD readback verified");
                operation_log.line(millis(), "Backup information file",
                                   backup_result.metadata_written
                                       ? backup_result.metadata_path : "could not be saved");
                if (!engine::backup_identity_safe(unit.model, smk)) {
                    ulog("SMK-37 calibration data on an FM-1: stop.");
                    Page p = {"error", ui::RED, "Unknown device", "It is not the unit it seemed. Nothing was changed.",
                              "ENTER", "to finish", nullptr};
                    ask(p, "\n", true, true);
                    return false;
                }
                const auto result = backup_recovery_ui::result_presentation(
                    progress_operation, backup_recovery_ui::OUTCOME_SUCCESS,
                    true, true, false, true, true);
                if (!wait_result(result, backup_path,
                        backup_result.metadata_written
                            ? "CRC32 and SD readback verified. Information file saved."
                            : "Backup verified. Information file could not be saved."))
                    return false;
                return true;
            }
            operation_log.flush();
            operation_log.line(millis(), "Backup verification", "failed");
            const auto result = backup_recovery_ui::result_presentation(
                progress_operation, backup_recovery_ui::OUTCOME_BACKUP_FAILED,
                false, false, false);
            if (!wait_result(result)) return false;
            Page p = {"error", ui::RED, "Backup failed",
                      "Nothing changed. Try another card, or take it out to skip it.", "ENTER", "to try again",
                      "esc"};
            int k = ask(p, "\n5\x1b", true, true);
            if (k == 27) {
                usbkey::restore_usb_serial();
                return false;
            }
            continue;
        }
        Page p = {"warning", ui::YELLOW, "No backup card",
                  "Without one, what is on the synth now is lost for good.", "ENTER", "go on", "esc"};
        int k = ask(p, "\nc\x1b", false, true, sd_tick);
        if (k == 27) return false;
        if (sd_ready()) continue;  // a card went in meanwhile: back up after all
        ulog("No SD card: rescue without a backup.");
        operation_log.line(millis(), "Backup filename", "not available");
        operation_log.line(millis(), "Backup verification", "skipped after explicit no-SD confirmation");
        return true;
    }
}

void run(bool switch_on) {
    int menu_sel = 0;
    for (;;) {
        if (!switch_on) {
            menu_sel = ui::home_menu(menu_sel);
            if (menu_sel == 0) {
                const int source = ui::firmware_source_menu();
                if (source == 0) fm1_installation_ui::run_from_home();
                else if (source == 1) hub::run();
                continue;
            }
            if (menu_sel == 1) {
                // Rescue continues below through the established guided flow.
            } else if (menu_sel == 2) {
                advanced::run();
                continue;
            } else if (menu_sel == 3) {
                ui::settings_screen();
                continue;
            }
            Page off = {"switch_off", ui::CYAN, "Switch it off", "Turn the synth's power switch off.", "ENTER",
                        "when it's off", "esc"};
            if (ask(off, "\n1\x1b") == 27) continue;
            Page cable = {"connect", ui::CYAN, "Connect it", "USB-C cable from the synth to this Cardputer.", "ENTER",
                          "when connected", "esc"};
            if (ask(cable, "\n2\x1b") == 27) continue;
            Page card = {"sd_card", ui::CYAN, "Backup card", "A microSD card keeps a copy of the synth. Optional.", "ENTER",
                         "to go on", "esc"};
            if (ask(card, "\n3\x1b", false, false, sd_tick) == 27) continue;
        }
        switch_on = false;

        jl::Info info;
        if (!connect(&info)) continue;

        if (!engine::fm1_operation_allowed(unit.model)) {
            const char *body = unit.model == engine::MODEL_SMK37
                                   ? "SMK-37 is detected but not supported. Nothing was changed."
                                   : "Only a verified FM-1 is supported. Nothing was changed.";
            Page p = {"error", ui::RED, "Unsupported device", body, "ENTER",
                      "to finish", nullptr};
            ask(p, "\n", true, true);
            leave(true);
        }
        operation_log_support::begin(&operation_log, "Guided Rescue", &info);
        const char *art = "fm1";
        char found[32];
        snprintf(found, sizeof found, "Found: %s", unit.name);
        ui::page(art, ui::CYAN, found, "Connected.", nullptr, nullptr);
        delay(1500);

        const writer::Image &img = writer::image();
        char err[128];
        if (!writer::image_ok(img, err, sizeof err)) {
            ulog("%s", err);
            Page p = {"error", ui::RED, "Can't repair", "This app's repair image is damaged: install the app again.",
                      "ENTER", "to finish", nullptr};
            ask(p, "\n", true, true);
            leave(true);
        }

        char backup_path[backup_metadata::PATH_SIZE] = {};
        if (!backup_or_not(info, backup_path, sizeof backup_path)) leave(true);

        // what to write
        writer::Plan plan;
        for (;;) {
            progress_operation = backup_recovery_ui::OPERATION_GUIDED_RESCUE;
            backup_recovery_ui::draw_progress(backup_recovery_ui::progress_presentation(
                progress_operation, backup_recovery_ui::STAGE_PREPARING_RECOVERY, 0, writer::SECTORS));
            if (writer::plan(img, &plan, plan_progress, err, sizeof err)) break;
            ulog("Reading the unit failed: %s", err);
            Page p = {"error", ui::RED, "Can't read it", "Nothing was changed. Keep it on and plugged in.", "ENTER",
                      "to try again", "esc"};
            if (ask(p, "\n6\x1b", true, true) == 27) leave(true);
        }
        char done_text[96];
        if (!plan.to_write && !plan.to_erase) {
            backup_recovery_ui::draw_progress(backup_recovery_ui::progress_presentation(
                progress_operation, backup_recovery_ui::STAGE_RESTARTING_DEVICE, 0, 0));
            const bool restarted = jl::restart(err, sizeof err);
            operation_log.line(millis(), "Recovery verification", "rescue image already matched");
            operation_log.line(millis(), "Restart command", restarted ? "sent" : err);
            operation_log_support::finish(&operation_log,
                restarted ? "guided rescue required no change; restart sent"
                          : "guided rescue required no change; restart failed");
            snprintf(done_text, sizeof done_text, "Device: %s", unit.name);
            const auto result = backup_recovery_ui::result_presentation(
                progress_operation, restarted ? backup_recovery_ui::OUTCOME_NO_CHANGE
                                               : backup_recovery_ui::OUTCOME_RESTART_FAILED,
                backup_path[0], true, restarted);
            wait_result(result, done_text, backup_path[0] ? backup_path : "No SD backup was requested.",
                        !restarted);
            finish();
        }

        char body[96];
        snprintf(body, sizeof body, "The %s is erased and repaired. Ensure FM-1 battery is sufficiently charged.", unit.name);
        Page confirm = {art, ui::ORANGE, "Ready to repair", body, "ENTER", "repair now", "esc"};
        if (ask(confirm, "\ny\x1b", false, true) == 27) {
            operation_log.line(millis(), "Cancellation", "cancelled before recovery write");
            operation_log_support::finish(&operation_log, "guided rescue cancelled; nothing written");
            const auto cancelled = backup_recovery_ui::result_presentation(
                progress_operation, backup_recovery_ui::OUTCOME_CANCELLED,
                backup_path[0], true, false);
            wait_result(cancelled, backup_path[0] ? backup_path : "No SD backup was requested.");
            leave(true);
        }
        if (!battery_protection::allow_start(battery_protection::OPERATION_DESTRUCTIVE_RECOVERY)) {
            operation_log.line(millis(), "Cancellation", "battery protection did not authorize recovery");
            operation_log_support::finish(&operation_log, "guided rescue cancelled; nothing written");
            const auto cancelled = backup_recovery_ui::result_presentation(
                progress_operation, backup_recovery_ui::OUTCOME_CANCELLED,
                backup_path[0], true, false);
            wait_result(cancelled, backup_path[0] ? backup_path : "No SD backup was requested.");
            leave(true);
        }

        for (;;) {
            progress_operation = backup_recovery_ui::OPERATION_GUIDED_RESCUE;
            backup_recovery_ui::draw_progress(backup_recovery_ui::progress_presentation(
                progress_operation, backup_recovery_ui::STAGE_ERASING_WRITING_VERIFYING,
                0, plan.to_write + plan.to_erase));
            uint32_t t0 = millis();
            if (writer::apply(img, plan, ulog, write_bar, err, sizeof err)) {
                operation_log.flush();
                operation_log.line(millis(), "Recovery verification", "writer verification completed");
                ulog("Rescue installed in %lu s.", (unsigned long)((millis() - t0) / 1000));
                break;
            }
            operation_log.flush();
            operation_log.line(millis(), "Error", err);
            operation_log.line(millis(), "Recovery verification", "failed");
            ulog("Write failed: %s", err);
            const auto failure = backup_recovery_ui::result_presentation(
                progress_operation, backup_recovery_ui::recovery_failure_outcome(err),
                backup_path[0], false, false);
            if (!wait_result(failure, backup_path[0] ? backup_path : "No backup file is available."))
                finish();
            Page p = {"error", ui::RED, "Repair failed", "Don't switch it off. The Cardputer can try again.", "7",
                      "to try again", "esc"};
            // ESC restarts the Cardputer: the unit can always be reached again
            if (ask(p, "7\x1b", true) == 27) finish();
            // read it again: what the failed try left
            while (!writer::plan(img, &plan, plan_progress, err, sizeof err)) {
                ulog("Reading the unit failed: %s", err);
                Page q = {"error", ui::RED, "Can't read it", "Don't switch it off. Keep it plugged in.", "7",
                          "to try again", "esc"};
                if (ask(q, "7\x1b", true) == 27) finish();
            }
        }
        backup_recovery_ui::draw_progress(backup_recovery_ui::progress_presentation(
            progress_operation, backup_recovery_ui::STAGE_RESTARTING_DEVICE, 0, 0));
        const bool restarted = jl::restart(err, sizeof err);
        operation_log.line(millis(), "Restart command", restarted ? "sent" : err);
        operation_log_support::finish(&operation_log,
            restarted ? "guided rescue verified; restart sent"
                      : "guided rescue verified; restart failed");
        snprintf(done_text, sizeof done_text, "Device: %s", unit.name);
        const auto result = backup_recovery_ui::result_presentation(
            progress_operation, restarted ? backup_recovery_ui::OUTCOME_SUCCESS
                                           : backup_recovery_ui::OUTCOME_RESTART_FAILED,
            backup_path[0], true, restarted);
        wait_result(result, done_text,
                    restarted ? "Install firmware from your phone or computer."
                              : err,
                    !restarted);
        finish();
    }
}

}  // namespace guided
