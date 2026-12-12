#include "engine.h"
#include "usbkey_diagnostic.h"
#include "development_build.h"
#include "firmware_identity_store.h"

#include <M5Cardputer.h>
#include <Arduino.h>
#include <mbedtls/sha256.h>
#include <string.h>

#include "sdcard.h"
#include "uboot_host.h"
#include "ui.h"

namespace engine {

static constexpr uint32_t CHUNK = 16384;
static uint8_t chunk_buf[CHUNK];
Unit unit;
static firmware_identity::SessionEvidence installed_firmware_evidence;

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
    installed_firmware_evidence.clear();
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
    host::MidiIdentityEvidence midi_evidence;
    const bool found = midi ? host::wait_or_softkey(12000, &vid, &pid, &midi_evidence,
                                                    ulog, err, errlen)
                            : host::wait_device(12000, &vid, &pid, ulog, err, errlen);
    if (midi && midi_evidence.identity_valid) {
        firmware_identity::Observation observation;
        observation.identity_valid = true;
        snprintf(observation.raw_identity, sizeof observation.raw_identity,
                 "%s", midi_evidence.identity);
        if (midi_evidence.diagnostic.status == host::MIDI_CAPABILITY_OK) {
            observation.build_hash_valid = true;
            memcpy(observation.build_hash,
                   midi_evidence.diagnostic.capability.build_hash,
                   sizeof observation.build_hash);
        }
        observation.rescue_bootloader_verified =
            midi_evidence.diagnostic.status == host::MIDI_CAPABILITY_RESCUE_LOADER;
        installed_firmware_evidence.retain(observation);
    }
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
    installed_firmware_evidence.clear();
    jl::reset_session();
}

firmware_identity::Observation installed_firmware_observation() {
    return installed_firmware_evidence.observation();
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

static bool file_crc_and_sha256(const char *path, uint32_t *crc, char sha256[backup_metadata::SHA256_HEX_SIZE],
                               BackupProgress progress) {
    File f = SD.open(path, FILE_READ);
    if (!f || f.size() != FLASH_SIZE) return false;
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    mbedtls_sha256_starts(&sha, 0);
    *crc = 0;
    for (uint32_t a = 0; a < FLASH_SIZE; a += CHUNK) {
        if (f.read(chunk_buf, CHUNK) != (int)CHUNK) {
            f.close();
            mbedtls_sha256_free(&sha);
            return false;
        }
        *crc = jl::crc32_update(*crc, chunk_buf, CHUNK);
        mbedtls_sha256_update(&sha, chunk_buf, CHUNK);
        if (progress) progress(BACKUP_VERIFYING_SD, a + CHUNK, FLASH_SIZE);
    }
    f.close();
    uint8_t digest[32];
    mbedtls_sha256_finish(&sha, digest);
    mbedtls_sha256_free(&sha);
    for (size_t i = 0; i < sizeof digest; ++i) snprintf(sha256 + i * 2, 3, "%02x", digest[i]);
    return true;
}

static backup_metadata::DateTime backup_date_time() {
    backup_metadata::DateTime value;
    if (!M5.Rtc.isEnabled()) return value;
    m5::rtc_datetime_t rtc;
    if (!M5.Rtc.getDateTime(&rtc) || !rtc.isValid()) return value;
    value.year = rtc.date.year;
    value.month = rtc.date.month;
    value.day = rtc.date.date;
    value.hour = rtc.time.hours;
    value.minute = rtc.time.minutes;
    value.available = true;
    if (!backup_metadata::valid_date_time(value)) value.available = false;
    return value;
}

static bool sd_path_exists(void *, const char *path) { return path && SD.exists(path); }

static bool write_metadata(const char *path, const backup_metadata::Record &record) {
    char text[1536];
    if (!backup_metadata::format_record(record, text, sizeof text)) return false;
    File file = SD.open(path, FILE_WRITE);
    if (!file) return false;
    const size_t length = strlen(text);
    const bool written = file.write(reinterpret_cast<const uint8_t *>(text), length) == length;
    file.close();
    if (!written) SD.remove(path);
    return written;
}

static bool backup_common(const jl::Info &info, const BackupRequest &request, BackupResult *result,
                          bool *smk37_marks, Progress progress,
                          BackupProgress backup_progress) {
    if (result) *result = BackupResult{};
    if (!sd_ready()) {
        ulog("No SD card: insert one (FAT32), try again.");
        return false;
    }
    firmware_identity::Description description;
    description.identity = request.installed_firmware;
    if (request.identification_source)
        snprintf(description.source, sizeof description.source, "%s",
                 request.identification_source);
    if (request.identification_limitation)
        snprintf(description.limitation, sizeof description.limitation, "%s",
                 request.identification_limitation);
    const firmware_identity::Observation observation = installed_firmware_observation();
    if (!description.identity.known) {
        firmware_identity::LearnedRecord *records = firmware_identity_store::workspace();
        const size_t count = firmware_identity_store::load(records,
                                                           firmware_identity::MAX_RECORDS);
        firmware_identity::resolve(observation, records, count, &description);
    }
    backup_metadata::NamingRequest naming;
    naming.identity = description.identity;
    naming.date_time = backup_date_time();
    backup_metadata::Paths paths;
    if (!backup_metadata::generate_paths(naming, sd_path_exists, nullptr, &paths)) {
        ulog("No unused backup filename is available.");
        return false;
    }
    const char *path = paths.binary;
    char err[96];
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
    char sha256[backup_metadata::SHA256_HEX_SIZE] = {};
    if (!file_crc_and_sha256(path, &back, sha256, backup_progress) || back != chip_crc) {
        ulog("Read back from SD does not match: NOT valid.");
        return false;
    }
    if (progress) progress(1, 1);
    if (smk37_marks) *smk37_marks = trimdat || trimcopy;
    backup_metadata::Record record;
    record.identity = description.identity;
    record.raw_firmware_identity = request.raw_firmware_identity && request.raw_firmware_identity[0]
                                       ? request.raw_firmware_identity
                                       : observation.identity_valid
                                             ? observation.raw_identity : nullptr;
    record.identification_source = description.source;
    record.identification_limitation = description.limitation;
    record.date_time = naming.date_time;
    record.device = model_hint(info.flash_id, trimdat, trimcopy);
    record.reason = request.reason;
    record.flash_size = FLASH_SIZE;
    record.crc32 = chip_crc;
    record.sha256 = sha256;
    record.ninja_version = development_build::IDENTIFIER;
    record.chip_key = info.chip_key;
    record.flash_id = info.flash_id;
    record.loader = info.loader;
    record.cpu_mhz = info.mhz;
    record.retries = info.retries;
    record.has_unique_id = info.has_unique_id;
    memcpy(record.unique_id, info.unique_id, sizeof record.unique_id);
    const bool metadata_written = write_metadata(paths.metadata, record);
    if (!metadata_written) {
        ulog("Backup verified, but its information file could not be saved.");
    }
    if (result) {
        snprintf(result->binary_path, sizeof result->binary_path, "%s", paths.binary);
        snprintf(result->metadata_path, sizeof result->metadata_path, "%s", paths.metadata);
        snprintf(result->sha256, sizeof result->sha256, "%s", sha256);
        result->metadata_written = metadata_written;
    }
    ulog("OK: CRC32 %08lX matches the chip.", (unsigned long)chip_crc);
    ulog("SHA-256: %s", sha256);
    ulog("Unit: %s", model_hint(info.flash_id, trimdat, trimcopy));
    return true;
}

bool backup(const jl::Info &info, char *out_path, size_t pathlen,
            bool *smk37_marks, Progress progress) {
    BackupRequest request;
    BackupResult result;
    const bool ok = backup_common(info, request, &result, smk37_marks, progress, nullptr);
    if (ok && out_path) snprintf(out_path, pathlen, "%s", result.binary_path);
    return ok;
}

bool backup(const jl::Info &info, char *out_path, size_t pathlen,
            bool *smk37_marks, BackupProgress progress) {
    BackupRequest request;
    BackupResult result;
    const bool ok = backup_common(info, request, &result, smk37_marks, nullptr, progress);
    if (ok && out_path) snprintf(out_path, pathlen, "%s", result.binary_path);
    return ok;
}

bool backup(const jl::Info &info, const BackupRequest &request, BackupResult *result,
            bool *smk37_marks, Progress progress) {
    return backup_common(info, request, result, smk37_marks, progress, nullptr);
}

bool backup(const jl::Info &info, const BackupRequest &request, BackupResult *result,
            bool *smk37_marks, BackupProgress progress) {
    return backup_common(info, request, result, smk37_marks, nullptr, progress);
}

}  // namespace engine
