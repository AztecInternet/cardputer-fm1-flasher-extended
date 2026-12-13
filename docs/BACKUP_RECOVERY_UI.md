# Unified backup and recovery presentation

Task 8.3 consolidates the existing FM-1 backup and bootloader-rescue presentation
without changing operation authority or hardware algorithms.

## Shared presentation model

`src/backup_recovery_ui.{h,cpp}` provides a bounded portable model plus an
Arduino renderer for:

- flash reading and simultaneous SD saving;
- SD readback verification;
- recovery or raw-install preparation by measured sector comparison;
- combined erase, write and verification work reported by the existing writer
  callback;
- device restart command presentation;
- persistent success, cancellation, backup failure, recovery failure,
  verification failure, blocked, no-change and restart-failure outcomes.

The renderer reuses the established FM-1 NINJA orange/teal palette, Barlow
fonts, battery indicator and contextual action bar. Completion screens remain
visible until the user deliberately acknowledges `DONE` or `CONTINUE` with
soft key 6 or Enter. Soft key 5 opens Details when available.

Task 8.3-r2 replaces that fixed four-line console rendering for these workflows
with a dedicated Details viewer. It uses measured Barlow wrapping, splits long
paths and unbroken error strings at glyph boundaries, scrolls vertically with
visible indicators and returns with soft key 4 or Escape. Connected workflows
continue servicing keepalive while Details or a result acknowledgement is open.

Fixed operation titles and result messages are deliberately short and are
checked against the actual allocated Barlow widths. Result screens show at most
four concise rows; complete dynamic paths, filenames and retained diagnostics
remain available in Details.

## Integrated workflows

- Advanced Flash Backup.
- Mandatory backup before raw SD installation.
- Backup stage before Guided Rescue when SD storage is available.
- Backup stage before Advanced Bootloader Rescue when SD storage is available.
- Guided Rescue preparation, write/verification, restart and result states.
- Advanced Bootloader Rescue preparation, write/verification and result states.
- Raw SD installation preparation, write/verification, cancellation, restart
  and result states.

`engine::backup()` retains its original callback overloads and the stage-aware
presentation path. Development build `8.6.3-r9` adds one shared bounded naming
and human-readable sidecar layer for every existing backup entry point. The
underlying full-flash read, retry, device CRC32 comparison, SD readback,
identity-evidence and mandatory-backup algorithms remain unchanged. SHA-256 is
calculated while performing the existing verified SD readback, without another
full-file buffer or pass.

Backups now resolve a descriptive installed-firmware identity through one bounded,
read-only evidence path. When an already-powered-on FM-1 is transitioned through
the existing USB-MIDI soft-key route, Ninja issues the established read-only
`0x11` identity query and best-effort `0x31` capability query before sending the
soft key. This reuses the same USB enumeration and does not add a reconnect cycle.
The exact physically observed `FM-1_9673539` mapping produces `JamesOS`; the
verified `ota-FM-1_900` plus read-only `0x12` rescue-loader evidence produces
`FM1-Bootloader`. Package identity `FM-1_901` is not treated as installed Shrub
evidence, and shared `FM-1_015` evidence is not treated as stock firmware proof.

Generic future coverage is learned only after an installation reaches the
existing completion-verification result. Ninja correlates the observed
post-install application identity, and the final installed build hash when that
protocol supplies one, with an exact validated package description. The
description comes from an exact SHA-256 match in the already cached Firmware Hub
catalogue or an exact reviewed compiled package profile. The resulting small
fixed-capacity record is stored on SD and can identify later backups offline.
Identity reuse with different descriptions is ambiguous and safely falls back to
`Unknown-FM1`; an exact installed build-hash match can disambiguate records when
available. Catalogue labels, filenames and package identities alone never label
the currently installed firmware and never grant installation authority.

If the FM-1 starts in download mode, is connected through the hardware USB Key
path while switched off, does not answer the read-only query, or has no reliable
local correlation, backup continues as `Unknown-FM1`. Arbitrary strings in the
full flash are not used because they may be resources, presets, bootloader text or
stale data. The existing full-flash pass therefore adds no speculative scanning,
extra device communication or extra flash read. A valid, plausibly set Cardputer
ADV RTC supplies the date and time; otherwise a unique four-digit sequence is
used. Existing `backup-NNN.bin` files remain compatible and are never renamed or
overwritten. Failure to write the matching text information file is reported
explicitly but does not misrepresent or invalidate an otherwise CRC/readback-
verified binary.

The sidecar records the recognised firmware name and available version separately
from the raw observed firmware identity. It also records the identification source
and any limitation or ambiguity, in addition to the existing backup date/time,
device evidence, reason, size, verification result, CRC32, SHA-256, Ninja build
identifier and technical details.

## Safety boundary

This task does not change USB Key signalling or callback display restrictions,
loader protocols, peripheral ownership, writer algorithms, protected ranges,
device identity gates, mandatory backups, battery protection, CRC checks,
readback verification, destructive confirmation, connected-session keepalive
or cleanup. Active backup, planning and writing callbacks do not offer
cancellation because those underlying operations have no safe cancellation
contract. Existing pre-operation cancellation remains available where it was
already safe.

The inherited rescue policy still permits an explicitly confirmed no-SD rescue
path. Task 8.3 presents that state but does not change it; making rescue backup
strictly mandatory would be a separate safety-policy change outside this task.

## Persistent operation logs

Task 8.4-r1 extends the existing retained installation-log architecture into
fail-soft operation logging for FWSC installation, raw BIN installation with its
mandatory pre-installation backup, standalone flash backup, Guided Rescue and
Advanced Bootloader Rescue. The existing SD directory, numbered filenames,
20-file retention bound and viewer are retained under the user-facing name
`Operation Logs`.

Each operation log records the development application version, operation type,
source and input filename when applicable, initial Cardputer battery state,
available FM-1 identity evidence, elapsed event times, backup filename and
verification state, cancellation or error diagnostics, recovery or installation
verification, restart-command outcome where applicable, final outcome and total
elapsed operation time. Missing information is written explicitly as unavailable
rather than inferred.

`ulog()` diagnostics are copied into a fixed 24-entry recorder queue with
256-byte entries while transfer callbacks are active. Backup, recovery and raw
write operations flush after their timing-sensitive calls return. The synchronous
FWSC installer additionally drains at safe USB stage boundaries after the current
interface has closed and before reconnect I/O begins. No SD write or display update
is added inside progress, transport-event or USB transfer callbacks. Overflow
remains bounded and reported in the retained log. Log creation and append failures
remain non-fatal and do not authorize, block or otherwise alter the underlying
operation.

Result-screen Details still use the existing bounded console ring: the most
recent nine 40-character segments can be viewed without rendering truncation.
Text discarded by that legacy display ring is not recoverable there, while the
persistent operation log independently retains diagnostics captured during an
active successfully opened recorder.

## External validation command

Run from the repository root in Terminal:

```sh
set -euo pipefail
CXX=/usr/bin/clang++ sh tests/run_backup_recovery_ui_tests.sh
CXX=/usr/bin/clang++ sh tests/run_backup_metadata_tests.sh
CXX=/usr/bin/clang++ sh tests/run_firmware_identity_tests.sh
CXX=/usr/bin/clang++ sh tests/run_installation_log_tests.sh
CXX=/usr/bin/clang++ sh tests/run_installation_log_viewer_tests.sh
CXX=/usr/bin/clang++ sh tests/run_advanced_ui_tests.sh
CXX=/usr/bin/clang++ sh tests/run_development_build_tests.sh
CXX=/usr/bin/clang++ sh tests/run_home_ui_tests.sh
CXX=/usr/bin/clang++ sh tests/run_connected_device_ui_tests.sh
CXX=/usr/bin/clang++ sh tests/run_connected_session_tests.sh
CXX=/usr/bin/clang++ sh tests/run_rescue_ui_tests.sh
CXX=/usr/bin/clang++ sh tests/run_device_safety_tests.sh
pio run -e cardputer-adv
test -f "$HOME/Desktop/FM1-NINJA.bin"
cmp -s .pio/build/cardputer-adv/firmware.bin "$HOME/Desktop/FM1-NINJA.bin"
shasum -a 256 .pio/build/cardputer-adv/firmware.bin "$HOME/Desktop/FM1-NINJA.bin"
sh scripts/update-ai-context.sh
```

The PlatformIO post-build script performs the application-only Desktop export.
Compilation and host tests do not prove Cardputer display fit, USB timing or
physical FM-1 behaviour; the named workflows still require hardware acceptance
testing.