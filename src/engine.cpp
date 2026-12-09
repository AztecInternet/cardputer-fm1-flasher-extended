#include "engine.h"
#include "usbkey_diagnostic.h"
#include "development_build.h"

#include <Arduino.h>
#include <string.h>

#include "sdcard.h"
#include "uboot_host.h"
#include "ui.h"

namespace engine {

static constexpr uint32_t CHUNK = 16384;
static uint8_t chunk_buf[CHUNK];
Unit unit;

// Diagnostic-only RAM record. SD I/O is deferred to the Advanced caller.
struct UsbKeyDiagnostic {
    bool active;
    uint32_t started_ms, key_ms;
    bool key_returned;
    usbkey::KeyResult key_result;
    usbkey::KeyStats stats;
    bool calibrated;
    usbkey::PulseResult pulse;
    bool host_attempted, host_started, host_waited, found;
    uint16_t vid, pid;
    bool loader_attempted;
    ConnectResult loader_result;
};
static UsbKeyDiagnostic key_diag;

void usbkey_diagnostic_begin() {
    key_diag = {};
    key_diag.active = true;
    key_diag.started_ms = millis();
}

static const char *key_result_name(usbkey::KeyResult r) {
    switch (r) {
        case usbkey::ANSWER_ACK: return "ANSWER_ACK";
        case usbkey::ANSWER_DP: return "ANSWER_DP";
        case usbkey::DP_HIGH_AT_START: return "DP_HIGH_AT_START";
        case usbkey::TIMEOUT: return "TIMEOUT";
        case usbkey::CANCELLED: return "CANCELLED";
        default: return "UNKNOWN";
    }
}

static unsigned long diag_us(uint32_t count, uint32_t clock) {
    return clock ? static_cast<unsigned long>(count / clock) : 0;
}

bool usbkey_diagnostic_save(const char *outcome) {
    if (!key_diag.active) return false;
    key_diag.active = false;
    const auto &d = key_diag;
    const auto &k = d.stats;
    const auto &p = d.pulse;
    char record[1536];
    const int n = snprintf(record, sizeof record,
        "\n--- FM1 USB KEY DIAG %s ---\n"
        "uptime_start_ms=%lu total_ms=%lu outcome=%s\n"
        "key=%s key_ms=%lu packets=%lu false_acks=%lu line_alive=%u\n"
        "clock_cycles_per_us=%lu max_packet_interval_us=%lu max_poll_us=%lu max_ack_wait_us=%lu\n"
        "gpio_before rtc=%08lX usj=%08lX enable=%08lX\n"
        "gpio_after rtc=%08lX usj=%08lX enable=%08lX config_result=%ld\n"
        "cal_attempted=%u pulse_ms=%lld drop_ms=%lld cancelled=%u rmt_error=%u\n"
        "host_attempted=%u host_started=%u host_waited=%u host_found=%u vid_pid=%04X:%04X\n"
        "loader_attempted=%u loader_result=%d\n",
        development_build::IDENTIFIER,
        (unsigned long)d.started_ms, (unsigned long)(millis() - d.started_ms), outcome,
        d.key_returned ? key_result_name(d.key_result) : "NOT_RUN",
        (unsigned long)d.key_ms, (unsigned long)k.packets, (unsigned long)k.false_acks,
        (unsigned)k.alive, (unsigned long)k.clock_cycles_per_us,
        diag_us(k.max_packet_interval_cycles, k.clock_cycles_per_us),
        diag_us(k.max_poll_cycles, k.clock_cycles_per_us),
        diag_us(k.max_ack_wait_cycles, k.clock_cycles_per_us),
        (unsigned long)k.acquisition.before.rtc_usb,
        (unsigned long)k.acquisition.before.serial_jtag,
        (unsigned long)k.acquisition.before.gpio_enable,
        (unsigned long)k.acquisition.after.rtc_usb,
        (unsigned long)k.acquisition.after.serial_jtag,
        (unsigned long)k.acquisition.after.gpio_enable,
        (long)k.acquisition.gpio_config_result,
        (unsigned)d.calibrated, (long long)(d.calibrated ? p.pulse_ms : -1),
        (long long)(d.calibrated ? p.drop_ms : -1), (unsigned)p.cancelled, (unsigned)p.rmt_error,
        (unsigned)d.host_attempted, (unsigned)d.host_started, (unsigned)d.host_waited,
        (unsigned)d.found, (unsigned)d.vid, (unsigned)d.pid,
        (unsigned)d.loader_attempted, d.loader_attempted ? (int)d.loader_result : -1);
    if (n <= 0 || n >= (int)sizeof record || !sd_ready()) return false;
    if (!SD.exists("/fm1") && !SD.mkdir("/fm1")) return false;
    File f = SD.open("/fm1/usbkey-diagnostics.txt", FILE_APPEND);
    if (!f) return false;
    const bool ok = f.write(reinterpret_cast<const uint8_t *>(record), (size_t)n) == (size_t)n;
    f.close();
    return ok;
}

// ---------------------------------------------------------------------------
// Download mode

EnterResult enter_download_mode(const EnterHooks &h, uint32_t timeout_ms, usbkey::KeyStats *ks) {
    ulog("Sending the key; switch the unit ON.");
    const uint32_t key_begin = millis();
    usbkey::KeyResult kr = usbkey::send_key(ks, timeout_ms, h.poll);
    if (key_diag.active) {
        key_diag.key_returned = true;
        key_diag.key_result = kr;
        key_diag.stats = *ks;
        key_diag.key_ms = millis() - key_begin;
    }
    switch (kr) {
        case usbkey::DP_HIGH_AT_START:
            ulog("D+ is high: the unit is already on.");
            return ENTER_ALREADY_ON;
        case usbkey::TIMEOUT:
            ulog("No ACK in %lu s: %lu packets, %lu false ACK, line %s.", (unsigned long)(timeout_ms / 1000),
                 (unsigned long)ks->packets, (unsigned long)ks->false_acks, ks->alive ? "alive" : "dead");
            return ENTER_TIMEOUT;
        case usbkey::CANCELLED:
            ulog("Key cancelled.");
            return ENTER_CANCELLED;
        default:
            break;
    }
    ulog("%s after %lu packets (%lu false ACK)", kr == usbkey::ANSWER_ACK ? "ACK" : "D+ up (ACK missed)",
         (unsigned long)ks->packets, (unsigned long)ks->false_acks);
    if (h.answered) h.answered(kr == usbkey::ANSWER_ACK);
    usbkey::PulseResult pr = usbkey::calibrate(h.cancel);
    if (key_diag.active) {
        key_diag.calibrated = true;
        key_diag.pulse = pr;
    }
    if (pr.rmt_error) {
        usbkey::restore_usb_serial();
        ulog("Could not start the pulse generator.");
        return ENTER_FAILED;
    }
    if (pr.cancelled) {
        usbkey::restore_usb_serial();
        ulog("Stopped during calibration.");
        return ENTER_CANCELLED;
    }
    ulog("%lld ms of pulses, D+ %s, now %d", (long long)pr.pulse_ms,
         pr.drop_ms >= 0 ? "dropped (cal done)" : "still high", usbkey::dp());
    return ENTER_OK;
}

// ---------------------------------------------------------------------------
// Which unit

// M-Flasher's evidence (boards.rs): the SMK-37's calibration record (trimdat
// at 0xC1224, m-bootloader's TRIMCOPY at 0xFF000) decides; else the flash ID
// (FM-1 0x856014 / 0xB36014, SMK-37 0xEB6014).
static Unit identify_unit(const jl::Info &info) {
    uint8_t a[32] = {0}, b[32] = {0};
    char err[96];
    const bool trimdat_read = jl::read(0xC1220, a, sizeof a, err, sizeof err);
    const bool trimcopy_read = jl::read(0xFF000, b, sizeof b, err, sizeof err);
    const bool trimdat = trimdat_read && memcmp(a + 4, "trimdat\0", 8) == 0;
    const bool trimcopy = trimcopy_read && memcmp(b, "TRIMCOPY", 8) == 0;
    return classify_unit(info.chip_key, info.flash_id, trimdat_read && trimcopy_read, trimdat, trimcopy);
}

// ---------------------------------------------------------------------------
// USB host and loader

const char *flash_chip_name(uint32_t flash_id) {
    switch (flash_id) {
        case 0x856014:
            return "P25Q80H (old)";
        case 0xB36014:
            return "UC25HQ80 (new)";
        case 0xEB6014:
            return "SMK-37 (EB6014)";
        default:
            return "Unknown";
    }
}

static ConnectResult finish_connect(jl::Info *info, char *err, size_t errlen) {
    if (!jl::start(info, ulog, err, errlen)) {
        ulog("%s", err);
        return CONN_LOADER_FAILED;
    }
    ulog("Loader M-Flasher %s at %08lX, %u MHz", info->loader, (unsigned long)info->loader_addr, info->mhz);
    ulog("Chip key %04X, flash %06lX %s", info->chip_key, (unsigned long)info->flash_id,
         flash_chip_name(info->flash_id));
    unit = identify_unit(*info);
    ulog("Unit: %s (%s)", unit.name, unit.why);
    if (info->retries) ulog("%lu transfers retried", (unsigned long)info->retries);
    return CONN_OK;
}

static ConnectResult connect_common(bool midi, jl::Info *info, char *err, size_t errlen) {
    usbkey::bus_float();
    const bool diag = !midi && key_diag.active;
    if (diag) key_diag.host_attempted = true;
    const bool started = host::start();
    if (diag) key_diag.host_started = started;
    if (!started) {
        snprintf(err, errlen, "could not start the USB host");
        ulog("%s", err);
        return CONN_HOST_ERROR;
    }
    uint16_t vid = 0, pid = 0;
    const bool found = midi ? host::wait_or_softkey(12000, &vid, &pid, ulog, err, errlen)
                            : host::wait_device(12000, &vid, &pid, ulog, err, errlen);
    if (diag) {
        key_diag.host_waited = true;
        key_diag.found = found;
        key_diag.vid = vid;
        key_diag.pid = pid;
    }
    if (!found) {
        ulog("%s", err);
        if (!midi && vid) {
            ulog("Device %04X:%04X: not the download mode", vid, pid);
        }
        return vid ? CONN_NOT_ROM : CONN_NO_DEVICE;
    }
    ulog("USB device %04X:%04X", vid, pid);
    if (vid != 0x4C4A || pid != 0x8057) {
        snprintf(err, errlen, "%04X:%04X is not the download mode", vid, pid);
        ulog("%s", err);
        return CONN_NOT_ROM;
    }
    const ConnectResult result = finish_connect(info, err, errlen);
    if (diag) {
        key_diag.loader_attempted = true;
        key_diag.loader_result = result;
    }
    return result;
}

ConnectResult connect(jl::Info *info, char *err, size_t errlen) {
    return connect_common(false, info, err, errlen);
}

ConnectResult connect_midi(jl::Info *info, char *err, size_t errlen) {
    return connect_common(true, info, err, errlen);
}

void reset_session() {
    unit = {MODEL_UNKNOWN, "unknown unit", "no active connection"};
    jl::reset_session();
}

bool keepalive() { return jl::ping() || host::connected(); }

// ---------------------------------------------------------------------------
// Backup

static const char *model_hint(uint32_t jedec, bool trimdat, bool trimcopy) {
    if (trimdat || trimcopy) return "SMK-37 (calibration record)";
    if (jedec == 0x856014 || jedec == 0xB36014) return "FM-1 (by flash ID)";
    if (jedec == 0xEB6014) return "SMK-37 (by flash ID)";
    return "unknown";
}

// Reads the whole flash into path; returns its CRC32 (and the model marks).
static bool read_to_file(const char *path, uint32_t *crc, bool *trimdat, bool *trimcopy,
                         Progress progress, BackupProgress backup_progress, uint32_t pass) {
    File f = SD.open(path, FILE_WRITE);
    if (!f) {
        ulog("Cannot create %s", path);
        return false;
    }
    char err[96];
    *crc = 0;
    uint32_t t0 = millis();
    for (uint32_t a = 0; a < FLASH_SIZE; a += CHUNK) {
        if (!jl::read(a, chunk_buf, CHUNK, err, sizeof err)) {
            f.close();
            ulog("Read failed: %s", err);
            return false;
        }
        if (f.write(chunk_buf, CHUNK) != CHUNK) {
            f.close();
            ulog("SD write failed at 0x%05lX", (unsigned long)a);
            return false;
        }
        *crc = jl::crc32_update(*crc, chunk_buf, CHUNK);
        if (a <= 0xC1224 && 0xC1224 + 8 <= a + CHUNK) *trimdat = memcmp(chunk_buf + (0xC1224 - a), "trimdat\0", 8) == 0;
        if (a <= 0xFF000 && 0xFF000 + 8 <= a + CHUNK) *trimcopy = memcmp(chunk_buf + (0xFF000 - a), "TRIMCOPY", 8) == 0;
        // reading is most of the work; a second pass (rare) starts the bar again
        if (progress) progress(a + CHUNK, FLASH_SIZE + FLASH_SIZE / 8);
        if (backup_progress) backup_progress(BACKUP_READING_AND_SAVING, a + CHUNK, FLASH_SIZE);
    }
    f.close();
    ulog("Read 1 MiB in %lu ms (pass %lu)", (unsigned long)(millis() - t0), (unsigned long)pass);
    return true;
}

static bool file_crc(const char *path, uint32_t *crc, BackupProgress progress) {
    File f = SD.open(path, FILE_READ);
    if (!f || f.size() != FLASH_SIZE) return false;
    *crc = 0;
    for (uint32_t a = 0; a < FLASH_SIZE; a += CHUNK) {
        if (f.read(chunk_buf, CHUNK) != (int)CHUNK) {
            f.close();
            return false;
        }
        *crc = jl::crc32_update(*crc, chunk_buf, CHUNK);
        if (progress) progress(BACKUP_VERIFYING_SD, a + CHUNK, FLASH_SIZE);
    }
    f.close();
    return true;
}

static bool backup_common(const jl::Info &info, char *out_path, size_t pathlen,
                          bool *smk37_marks, Progress progress,
                          BackupProgress backup_progress) {
    if (!sd_ready()) {
        ulog("No SD card: insert one (FAT32), try again.");
        return false;
    }
    char base[40], path[48], err[96];
    for (int n = 1; n < 1000; n++) {
        snprintf(base, sizeof base, "/fm1/backup-%03d", n);
        snprintf(path, sizeof path, "%s.bin", base);
        if (!SD.exists(path)) break;
    }
    ulog("Backing up to %s", path);
    uint32_t chip_crc;
    if (!jl::crc32(0, FLASH_SIZE, &chip_crc, err, sizeof err)) {
        ulog("Chip CRC failed: %s", err);
        return false;
    }
    bool trimdat = false, trimcopy = false;
    uint32_t crc = 0;
    bool ok = false;
    for (uint32_t pass = 1; pass <= 2 && !ok; pass++) {
        if (!read_to_file(path, &crc, &trimdat, &trimcopy, progress, backup_progress, pass)) return false;
        ok = crc == chip_crc;
        if (!ok) ulog("Pass %lu: CRC %08lX, chip says %08lX", (unsigned long)pass, (unsigned long)crc, (unsigned long)chip_crc);
    }
    if (!ok) {
        ulog("The reads do not match the chip: backup NOT valid.");
        return false;
    }
    uint32_t back;
    if (!file_crc(path, &back, backup_progress) || back != chip_crc) {
        ulog("Read back from SD does not match: NOT valid.");
        return false;
    }
    if (progress) progress(1, 1);
    if (out_path) snprintf(out_path, pathlen, "%s", path);
    if (smk37_marks) *smk37_marks = trimdat || trimcopy;
    snprintf(path, sizeof path, "%s.txt", base);
    File f = SD.open(path, FILE_WRITE);
    if (f) {
        f.printf("unit: %s\n", model_hint(info.flash_id, trimdat, trimcopy));
        f.printf("chip key: %04X\nflash id: %06lX\n", info.chip_key, (unsigned long)info.flash_id);
        if (info.has_unique_id) {
            f.print("unit id: ");
            for (int i = 0; i < 8; i++) f.printf("%02x", info.unique_id[i]);
            f.print("\n");
        }
        f.printf("loader: M-Flasher %s, CPU %u MHz\n", info.loader, info.mhz);
        f.printf("size: %lu\ncrc32: %08lx\nretries: %lu\n", (unsigned long)FLASH_SIZE, (unsigned long)chip_crc,
                 (unsigned long)info.retries);
        f.close();
    }
    ulog("OK: CRC32 %08lX matches the chip.", (unsigned long)chip_crc);
    ulog("Unit: %s", model_hint(info.flash_id, trimdat, trimcopy));
    return true;
}

bool backup(const jl::Info &info, char *out_path, size_t pathlen,
            bool *smk37_marks, Progress progress) {
    return backup_common(info, out_path, pathlen, smk37_marks, progress, nullptr);
}

bool backup(const jl::Info &info, char *out_path, size_t pathlen,
            bool *smk37_marks, BackupProgress progress) {
    return backup_common(info, out_path, pathlen, smk37_marks, nullptr, progress);
}

}  // namespace engine
