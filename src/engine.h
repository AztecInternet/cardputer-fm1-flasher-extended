// What both modes do with a unit, without any screen: download mode (key and
// calibration), the USB host and the loader, which unit it is, the backup.
// Everything is logged with ulog(); progress comes back through callbacks.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "backup_metadata.h"
#include "firmware_identity.h"
#include "jl.h"
#include "engine_identity.h"
#include "usbkey.h"

namespace engine {

static constexpr uint32_t FLASH_SIZE = 0x100000;
typedef void (*Progress)(uint32_t done, uint32_t total);

enum BackupStage : uint8_t {
    BACKUP_READING_AND_SAVING = 0,
    BACKUP_VERIFYING_SD,
};
typedef void (*BackupProgress)(BackupStage stage, uint32_t done, uint32_t total);

struct BackupRequest {
    backup_metadata::Identity installed_firmware;
    const char *raw_firmware_identity = nullptr;
    const char *identification_source = nullptr;
    const char *identification_limitation = nullptr;
    const char *reason = nullptr;
};

struct BackupResult {
    char binary_path[backup_metadata::PATH_SIZE] = {};
    char metadata_path[backup_metadata::PATH_SIZE] = {};
    char sha256[backup_metadata::SHA256_HEX_SIZE] = {};
    bool metadata_written = false;
};

// --- download mode
enum EnterResult { ENTER_OK, ENTER_ALREADY_ON, ENTER_TIMEOUT, ENTER_CANCELLED, ENTER_FAILED };
struct EnterHooks {
    bool (*poll)(const usbkey::KeyStats *);  // while sending the key: true cancels
    void (*answered)(bool ack);               // the ROM answered: calibration starts
    bool (*cancel)();                         // during calibration: true cancels
};
EnterResult enter_download_mode(const EnterHooks &h, uint32_t timeout_ms, usbkey::KeyStats *ks);

// --- the USB host and the loader
enum ConnectResult { CONN_OK, CONN_HOST_ERROR, CONN_NO_DEVICE, CONN_NOT_ROM, CONN_LOADER_FAILED };
ConnectResult connect(jl::Info *info, char *err, size_t errlen);
// Connects to an already-powered-on unit via USB-MIDI soft key (or UBOOT directly).
ConnectResult connect_midi(jl::Info *info, char *err, size_t errlen);
// Clears high-level identity and loader context between connection attempts.
// Physical USB handle cleanup remains the caller's restart responsibility.
void reset_session();
firmware_identity::Observation installed_firmware_observation();

const char *flash_chip_name(uint32_t flash_id);
inline bool is_new_fm1_flash(uint32_t flash_id) { return flash_id == 0xB36014; }

// --- which unit: decided before anything can be written
extern Unit unit;  // set by connect()

// --- a full backup to the SD card, checked against the chip's CRC32 and read
// back from the card. path gets its path; smk37_marks reports defensive
// calibration evidence so an apparent FM-1 can still be rejected before writes.
bool backup(const jl::Info &info, char *path, size_t pathlen, bool *smk37_marks, Progress progress);
bool backup(const jl::Info &info, char *path, size_t pathlen, bool *smk37_marks, BackupProgress progress);
bool backup(const jl::Info &info, const BackupRequest &request, BackupResult *result,
            bool *smk37_marks, Progress progress);
bool backup(const jl::Info &info, const BackupRequest &request, BackupResult *result,
            bool *smk37_marks, BackupProgress progress);

// Keeps the session busy; false when the unit is gone.
bool keepalive();

}  // namespace engine
