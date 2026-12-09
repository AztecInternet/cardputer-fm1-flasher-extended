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

`engine::backup()` retains its original callback overload and adds a stage-aware
overload so presentation can distinguish flash read/save from SD readback
verification. The underlying CRC32, retry, file-writing and identity-evidence
algorithm is unchanged.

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
256-byte entries while transfer callbacks are active. The queue is flushed only
after backup, planning or writing calls return to a safe workflow boundary; no
SD write or display update is added inside transfer callbacks. Overflow is
bounded and reported in the retained log. Log creation and append failures remain
non-fatal and do not authorize, block or otherwise alter the underlying operation.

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