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

The diagnostic source remains the existing bounded console ring: the most recent
nine 40-character segments are retained and can now all be viewed without
rendering truncation. Text discarded before the result screen by that legacy
ring cannot be recovered or implied to remain available.

## External validation command

Run from the repository root in Terminal:

```sh
set -euo pipefail
CXX=/usr/bin/clang++ sh tests/run_backup_recovery_ui_tests.sh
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
```

The PlatformIO post-build script performs the application-only Desktop export.
Compilation and host tests do not prove Cardputer display fit, USB timing or
physical FM-1 behaviour; the named workflows still require hardware acceptance
testing.