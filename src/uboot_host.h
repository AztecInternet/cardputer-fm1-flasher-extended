// USB host side of the JieLi ROM download mode: the ESP32-S3's USB host on the
// Cardputer's USB-C port, and the mass storage Bulk-Only Transport the ROM
// (WL82 UBOOT1.00, 4C4A:8057) and M-Flasher's loader speak.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "ota_capability.h"

namespace host {

enum Result { OK = 0, REFUSED = 1, FAILED = 2 };
static constexpr uint8_t MIDI_IDENTITY_ATTEMPTS = 2;

enum MidiCapabilityStatus : uint8_t {
    MIDI_CAPABILITY_NOT_QUERIED = 0,
    MIDI_CAPABILITY_OK,
    MIDI_CAPABILITY_TIMED_OUT,
    MIDI_CAPABILITY_MALFORMED,
    MIDI_CAPABILITY_UNSUPPORTED,
    MIDI_CAPABILITY_TRANSPORT_FAILED,
    MIDI_CAPABILITY_RESCUE_LOADER,
};

struct MidiCapabilityDiagnostic {
    MidiCapabilityStatus status = MIDI_CAPABILITY_NOT_QUERIED;
    ota_capability::Capability capability;
    ota_capability::BootloaderInfo bootloader;
};

struct MidiIdentityEvidence {
    bool identity_valid = false;
    char identity[28] = {};
    MidiCapabilityDiagnostic diagnostic;
};

// Installs the USB host on the internal PHY (takes GPIO19/20 from the app).
bool start();
// Powers down the root port after a completed read-only or OTA session. The
// shared host tasks and fixed transfer pool remain available for direct-flash
// recovery; start() powers the port again on the next workflow.
void suspend();
typedef void (*Log)(const char *fmt, ...);

// Waits for a device to enumerate; fills vid/pid. Claims its bulk interface.
// Logs the root port's state as it changes, and ESP-IDF's own USB messages.
bool wait_device(uint32_t timeout_ms, uint16_t *vid, uint16_t *pid, Log log, char *err, size_t errlen);

// Sends the USB-MIDI SysEx soft key (F0 22 24 35 7D F7) to an already-running
// FM-1/SMK-37, waits for it to reboot into 4C4A:8057 (WL82 UBOOT1.00), and
// claims its bulk interface. Before the soft key, two bounded read-only identity
// attempts match the established identity utility; optional capability failure
// does not discard a valid identity. If 4C4A:8057 is already connected, claims it directly.
bool wait_or_softkey(uint32_t timeout_ms, uint16_t *vid, uint16_t *pid,
                     MidiIdentityEvidence *evidence, Log log, char *err, size_t errlen);
bool connected();

// Opens a running USB-MIDI device and sends only the manufacturer's read-only
// command 17 identity query followed, only after identity succeeds, by the
// manufacturer's read-only command 0x31 capability query. An exact refusal may
// be followed by m-bootloader's read-only command 0x12 information query.
// Identity success is returned even when capability is unsupported, malformed
// or times out. No
// command 0x30/0x32, loader soft key, erase or write operation is sent. The
// caller must start with the USB pins floated and restart the Cardputer before
// using another USB-host workflow.
bool midi_identity(uint32_t device_timeout_ms, char *identity, size_t identity_len,
                   MidiCapabilityDiagnostic *diagnostic, uint16_t *vid, uint16_t *pid,
                   Log log, char *err, size_t errlen);

// One Bulk-Only Transport command. in: data from the device into buf.
// moved: data bytes actually transferred. err: text for a non-OK result.
Result execute(const uint8_t *cdb, uint8_t cdb_len, uint8_t *buf, uint32_t len, bool in,
               uint32_t *moved, char *err, size_t errlen);

}  // namespace host
