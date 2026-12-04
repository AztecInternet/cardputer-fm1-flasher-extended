# FM-1 Reference Installer Map

Navigation and pinned evidence for ordinary request-driven FM-1 OTA. Real source
and accepted architecture decisions remain authoritative.

## Pinned references

- M-VAVE `fm1_open` commit
  `4c7496daac04a95ff10d1afdcc8f9ead2dbabc41`: `sdk/WebUpdate.js`.
- Adafruit Learning System Guides commit
  `4930ff0b2e479326644babe668a0ceec0ef2cc63`:
  `FM-1_Flasher/FM-1_Flasher_Code/lib/fm1proto.py`, `fm1update.py` and
  `fm1usb.py`.
- Architecture authority: `docs/ARCHITECTURE_DECISIONS.md`, especially AD-011.

## Package facts

- Physical FWSC size: 1,024 through 2,097,152 bytes.
- The first 20 physical 48-byte rows contain 47 logical bytes plus one identity
  marker; the logical prefix is 940 bytes and the physical prefix is 960 bytes.
- The complete logical image length is physical size minus 20 and is what the
  FM-1 requests.
- Header: 64 bytes; entries: 80 bytes; CRC16/XMODEM; chip field `AC791N`.
- At most 12 entries. Exactly one type-0 application and one type-100 loader.
- Application: 16 KiB through 1,044,480 bytes, 4 KiB aligned. Loader: nonempty
  and under 32 KiB.
- Open/stock parsing is strict about stored ranges. Community packages may omit
  only trailing alignment padding where `stored - size < 32` and payload bytes
  still fit.
- Type 101 and other structurally valid entries are opaque logical data. The host
  does not assign destinations or need to interpret them.
- Source: `src/fm1_fwsc_package.{h,cpp}`. Locked UI report adapter:
  `src/fm1_ota_preflight.{h,cpp}`.

## Identity classes

- Open: `FM1_OFFICIAL_OPEN`, `FM1_COMMUNITY_<digits>`, `FM-1_8<six digits>`.
- Stock: `FM-1_015`, accepted only with the pinned physical package SHA-256.
- Firmware Hub community: `FM-1_<digits>`.
- A release need not be compiled into a profile registry to prepare successfully.

## Portable session engine

- Prefix `00 59`; commands `0x11`, `0x30`, `0x31`, `0x32`.
- Kick: `F0 22 24 35 7F F7`.
- Maximum logical request: 512 bytes.
- Completion addresses: `0xE0000000` and `0xF0000000`; response `success\0`.
- Duplicate requests are answered idempotently. No persistent power-loss resume
  guarantee has been established.
- `src/official_legacy_ota.{h,cpp}` now contains the bounded portable selector,
  framing codec and request-driven session state machine. The namespace and file
  names are temporary compatibility names to remove in Task 4.12B.2.
- Selection keeps package class, running updater identity and capability outcome
  distinct. Supported outcomes are tagged, legacy, community, migration and
  already-in-loader. Clean `0x31` timeout is evidence for timeout-based selection;
  malformed, unsupported and transport-failed capability observations fail closed.
- Command `0x31` is not mandatory after reconnect because supported community
  firmware may not implement it. Fresh enumeration plus bounded identity/protocol
  validation remains the universal reconnect requirement.
- Reference identity classification treats every `FM-1_<digits>` running identity
  uniformly as a community identity. `FM-1_481` has no firmware-specific exception:
  a community package uses community mode, while an open package targeting that
  different identity uses the ordinary migration/forced-legacy rules.
- Migration/forced paths can require loader provenance and exact current flash-head
  evidence. Package reads use the copied `fm1_fwsc_package::Package` handle and call
  `Package::read()` directly, including opaque type-101 ranges.
- Tagged mode rechecks capability before activation, sends command-`0x32`
  authorization, and verifies final identity, family, idle updater state and build
  hash. Community mode applies reference kick/data pacing. Reconnect and completion
  stages are bounded and stage-specific.
- `src/official_legacy_ota_transport.{h,cpp}` adapts complete SysEx frames to bounded
  USB-MIDI event packets and distinguishes cancellation before activation from an
  interrupted active update. It also contains the host-testable USB Audio class
  `0x01` / MIDI Streaming subclass `0x03` bulk-interface descriptor parser and an
  enumeration-generation guard used to verify stale-handle prevention.
- Host coverage is in `tests/official_legacy_ota_test.cpp`; the companion runner is
  `tests/run_official_legacy_ota_tests.sh`. The same runner also compiles
  `tests/official_legacy_ota_hardware_enabled_test.cpp` with the Cardputer enable
  definitions and a local native-runner stub, proving enabled-branch dispatch
  without linking ESP-IDF or accessing hardware.

## Compatibility and safety

- Original flash ID: `0x856014`; newer flash ID: `0xB36014`.
- USB identity/capability does not prove the JEDEC flash generation.
- Catalogue `chip`: `new` supports both variants, `old` original only, `any`
  means the firmware performs no chip check.
- Packages requiring a custom installer are not generic-FWSC candidates.
- The Cardputer ADV environment explicitly defines
  `FM1_ENABLE_PHYSICAL_OTA=1`; source defaults the flag to zero and rejects an
  enabled non-ESP32 build, so existing native host tests remain hardware-disabled.
- The compiled private ESP-IDF adapter discovers each application/loader
  enumeration afresh by MIDI Streaming interface and bulk endpoints. VID:PID,
  interface number, endpoint addresses and IN packet size may change between
  stages. Protocol identity and capability checks remain the target authority;
  arbitrary USB-MIDI devices are not accepted as FM-1 targets.
- Device/interface handles and endpoint descriptors are released and discarded at
  every expected restart. A monotonically changing enumeration generation rejects
  stale handles, and each claim clears endpoint halt/toggle state before traffic.
- Pending transfers are halted/flushed/cleared on timeout, cancellation or detach.
  Read-only diagnostics release their claim/device and suspend root-port power;
  the shared fixed transfer pool remains allocated for independent direct-flash
  and recovery workflows and is resumed on demand.
- The public hardware entry point dispatches to the native adapter only in the
  deliberately enabled Cardputer build. Host builds return
  `RESULT_INVALID_ARGUMENT` without touching USB.
- `src/fm1_installation_ui.cpp` now retains one read-only SD stream and the
  already-prepared `fm1_fwsc_package::Package` through review, target selection,
  confirmation and the hardware call, then closes the stream on every workflow
  exit. It does not reopen, reparse or rehash the selected package.
- `src/fm1_ota_preflight.{h,cpp}` preserves the complete read-only capability
  observation and hands the validated package plus target evidence directly to
  `official_legacy_ota::select_mode()`. Community packages select community,
  migration or loader protocol independently of their package class label.
- The UI displays the selected protocol mode and maps existing session progress
  to connecting, loader staging/reconnect, application transfer/reconnect,
  verification and final result screens. Transport cancellation remains distinct
  before and after session activation.
- The armed pre-activation screen shows the selected filename, observed target
  identity and final resolved OTA mode. Any forced migration/legacy selection is
  resolved before the final `L` key rather than after it.
- Reconnect progress is emitted when each wait begins, not after the new device is
  already open; successful application rediscovery then reports verification before
  the final identity/capability decision.
- The production call path reaches `official_legacy_ota_hardware::run()` and the
  Cardputer build now selects its native USB runner branch. That branch passes the
  retained validated package, selected mode/configuration and UI progress callback
  into the existing transport/session, then closes the adapter and suspends the
  root port on every returned result.

## Repository decisions

- Keep read-only SD access, Inspector diagnostics and independent recovery.
- Ordinary OTA package preparation does not call `inspection::inspect()`, profile
  recognition, multipart builders or firmware-specific recipes.
- `src/fm1_ota_preflight.{h,cpp}` now reports package preparation plus read-only
  identity/capability observations. It does not grant compatibility or installation
  authority; package-specific authority is delegated to `select_mode()`.
- Stock completion returns `ACTION_STOCK_RESTORE_REQUIRED`. Full stock restoration
  is not implemented and must not be represented as a completed stock install.
- The temporary `official_legacy_ota` compatibility namespace remains because the
  portable engine and its focused tests still use it; renaming it provides no
  physical-integration benefit and is deferred to later simplification. The native
  link is integrated behind the deliberately Cardputer-only build gate.

## Remaining uncertainties

- The local imported third-party FWSC files are test inputs, not redistributable
  repository assets; their provenance/licensing must be reviewed separately from
  the implementation milestone.
- Controlled Cardputer ADV testing has exercised application-to-loader-to-
  application USB re-enumeration, fresh endpoint discovery and final verification
  successfully with Shrub, JIANT and ChoralRoot packages. The JIANT package's
  factory patches worked through the generic path; this does not create a
  JIANT-specific target or host-directed repair recipe.
- JamesOS installed only after a manual restart. Automatic restart/reconnection
  and final automatic verification remain unresolved for that package.
- Target protocol, flash generation and package compatibility remain separate from
  successful package preparation. The observed package results do not establish
  every release, hardware variant, stock restoration, power-loss recovery or
  production-release readiness.

## Physical milestone evidence

- Development milestone recorded on 2026-12-04; it is not a production release.
- Shrub: installation completed, automatic reconnect completed and final
  verification succeeded.
- JIANT: installation completed, automatic reconnect completed, final
  verification succeeded and factory patches worked.
- ChoralRoot: installation completed, automatic reconnect completed and final
  verification succeeded.
- JamesOS: installation completed after manual restart; automatic restart and
  final automatic verification remain unresolved.