# Multi-part flashing audit

**Audit date:** 2026-11-24  
**Scope:** Static code and documentation review only; no builds, tests, Git
commands or hardware operations were run.

## Summary

The repository can inspect multi-component FWSC packages and can describe an
ordered, region-specific installation plan. It cannot currently execute such a
plan. The live SD/Hub workflow extracts only the type-0 `flash.bin` component
and passes one contiguous logical flash image to the legacy writer.

This distinction is important:

- package parsing, artifact inspection, recipes and preflight are suitable
  foundations for multi-part support;
- production recognition, trusted recipes, exact target profiles, restorable
  backups and a plan executor are not connected or established;
- component names, types and UFW offsets do not provide generic write
  destinations.

The roadmap describes Tasks 004C and 004D as planned, while `src/recipe.*`,
`src/preflight.*`, their documentation and synthetic tests are present. This
audit treats the source as implemented but disconnected and not production-
validated; the roadmap status should not be silently overridden.

## 1. Current capabilities

### Live SD and Hub workflow

- `flasher::flash_selected()` in `src/flasher.cpp` is the live installation
  path. It opens an SD file, calls `fw::inspect()`, connects through USB key or
  USB-MIDI soft key, verifies the application area, creates a mandatory full
  backup, plans changed sectors, asks for confirmation, writes and restarts.
- `hub::download_firmware()` in `src/hub.cpp` downloads a package to
  `/fm1/firmware`, checks its catalog-supplied SHA-256, turns Wi-Fi off and calls
  `flasher::flash_path()`. Hub flashing therefore uses exactly the same live
  parser and writer as SD flashing; it is not a separate multi-part installer.
- Historical audit finding: Hub HTTPS used `WiFiClientSecure::setInsecure()`.
  Development build `8.6.3-r10` supersedes that transport implementation with
  authenticated framework CA-bundle TLS and HTTPS-only bounded redirects;
  external build/integration and physical validation remain pending. Package
  SHA-256 remains a separate integrity check, not a digital signature.

### USB connection and target identification

- `engine::enter_download_mode()`, `engine::connect()` and
  `engine::connect_midi()` support powered-off USB-key and powered-on USB-MIDI
  entry into the JieLi ROM download mode.
- The ROM device must enumerate as USB `4C4A:8057` before the loader starts.
- `engine::identify_unit()` classifies FM-1, defensively detected SMK-37 and
  unknown devices from chip key, known JEDEC IDs and SMK-37 calibration markers.
  Known IDs in this code are `0x856014` and `0xB36014` for FM-1 and `0xEB6014`
  for defensive SMK-37 rejection.
- Identification can return `MODEL_UNKNOWN`. Rescue and raw direct installation
  now require `MODEL_FM1`; SMK-37 and unknown devices are rejected before write
  planning or confirmation.

These are confirmed code rules, not a claim that every legitimate hardware
revision has been identified or physically tested.

### Package and binary handling

`fw::inspect()` and `fw::read_flash_bytes()` in `src/fw_file.cpp` support:

- FWSC/UFW packages containing a valid type-0 file named `flash.bin`;
- a one-MiB `.bin`, treated by the live path as a full flash-shaped image;
- a non-empty, sector-aligned `.bin` no larger than the area after `0x04000`,
  treated as an application-area image beginning at `0x04000`.

For FWSC, the live parser validates the woven identity, encrypted header,
file-list CRC, `flash.bin` bounds, size/alignment and `flash.bin` CRC16. It does
not require or execute any other component. `fw::verify_app_area()` decrypts
the application directory with the connected chip key and CRC-checks discovered
`attr == 0x82` files. This is useful integrity/key evidence, but it does not
identify a firmware family or authorize installation.

### Live destination and protection behavior

The live flasher creates one `writer::Source` with:

- `lo = 0x04000`;
- `hi` derived from the selected `flash.bin` or application `.bin`, capped at
  `0xFF000`;
- no device-specific internal keep interval for the FM-1 application image;
- a sector reader that maps a flash address into the selected single image.

`writer::plan_source()` compares 4 KiB sectors and records changed runs.
`writer::apply_source()`:

- never writes at or above `0xFF000`;
- preserves `0x00000..0x03FFF` for firmware sources;
- preserves its one optional in-range protected interval;
- erases and programs each changed run;
- CRC32-verifies each run and retries a failed run once;
- performs a final CRC32 comparison of written ranges;
- confirms the boot, optional protected interval and top reservation are
  unchanged.

This is meaningful region protection and read-back verification for the current
single-image operation. It is not a generic device protection map.

### Backup and recovery

`engine::backup()` reads the full one-MiB flash to SD, compares the streamed file
CRC32 with the chip-computed CRC32, retries the chip read once when needed, then
reads the saved file back from SD and checks it again. A text sidecar records
available model hints, chip key, flash ID, optional unique ID, loader details,
size and CRC32.

There is no in-app restore operation, versioned machine-readable manifest,
enforced same-device binding or validated restoration workflow. Guided rescue
installs an embedded boot area and erases other writable areas; it is not backup
restoration.

## 2. Reusable components

- **FWSC parser:** `fw::inspect_components()` validates and inventories up to 32
  components, retaining names, types, indexes, logical/package offsets, sizes and
  CRC16 results. `fw::read_ufw_bytes()` can stream logical de-woven bytes.
- **Artifact graph:** `artifact::inspect()` represents valid, malformed,
  corrupted, nested and unknown content without assigning installation
  authority.
- **Recognition engine:** bounded evidence, ambiguity and conflict reporting are
  reusable. The production registry is intentionally empty, so no real family
  is currently recognized by production rules.
- **Recipe schema:** `recipe::Definition` can describe up to 16 ordered direct
  writes, OTA transfers, verification stages and post-install requirements with
  explicit source/destination address spaces, hardware constraints, protected
  regions, backup and recovery policy.
- **Preflight planner:** `preflight::plan()` can bind explicit component sources,
  reject unknown/ambiguous firmware, validate target geometry and protection,
  reject overlapping/out-of-range/unaligned writes, require capabilities and
  produce immutable ordered `PlannedStep` records.
- **Low-level loader and writer primitives:** `jl::read()`, `jl::erase()`,
  `jl::program()` and `jl::crc32()` plus the changed-sector and CRC logic in
  `writer.cpp` are suitable mechanisms for a future bounded direct-write
  executor.
- **Backup capture:** the full-flash streaming read and double CRC check are a
  useful basis for a versioned backup format.

The FWSC, artifact, recognition, recipe and preflight tests are synthetic host
coverage. They establish parser/planner behavior, not real firmware recipes,
hardware compatibility or live multi-part execution.

## 3. Missing capabilities

1. **No live plan executor.** Nothing in application code calls
   `artifact::inspect()`, `recognition::recognise()`, `recipe::validate()` or
   `preflight::plan()` as part of SD/Hub flashing.
2. **No first-class multi-source writer.** `writer::Source` describes one
   `[lo, hi)` range, one sector callback and at most one internal keep interval.
   The live workflow calls it once. Calling it repeatedly is not an implemented
   ordered transaction and would not provide plan-wide failure/recovery policy.
3. **No production recipes or target profiles.** The repository contains no
   reviewed mapping from a real package component to a physical destination or
   OTA operation, and preflight contains no built-in authoritative memory map.
4. **No production trust/binding resolver.** Preflight expects exact artifact
   and recipe content identities plus independently verified trust decisions,
   but no production component creates them.
5. **No real direct-write/OTA capability registration.** Preflight capability
   records are caller-supplied descriptions; no executor or OTA adapter consumes
   the resulting steps.
6. **No restorable backup gate.** Current backups cannot satisfy preflight's
   versioned-manifest, same-device and prevalidated-restore requirements.
7. **Incomplete package-source abstraction.** Preflight accepts a component
   source only when `artifact::Node::package_contiguous` is true. The parser can
   stream non-contiguous logical UFW content, but the planner/executor contract
   does not yet express that logical component view.
8. **No multi-part failure model.** There is no durable operation journal,
   restart/resume rule, rollback/restore action or definition of which component
   must be written last to preserve recoverability.

## 4. Compatibility and safety gaps

- **Device gate:** after connection, the live raw flasher rejects `MODEL_UNKNOWN`
  and the defensively detected `MODEL_SMK37` before app-key verification,
  mandatory backup, write planning or confirmation. A full FM-1 backup also scans
  for late SMK-37 calibration evidence and revokes write authority if found.
- **Unknown firmware:** an unrecognized FWSC model is logged as a custom ID and
  may continue if the chip-key/application CRC checks pass. Raw `.bin` acceptance
  is based on size/alignment before the same app-area check. Neither establishes
  family, version, target layout or install authority.
- **No production recognition:** `recognition::production_registry()` is empty.
  `flash.bin`, `ota.bin`, type 100, a filename, size or catalog label are not
  sufficient identities.
- **Package offsets are not destinations:** FWSC entries expose offsets inside
  the logical UFW container. The table has no verified generic physical flash
  destination field. `destination_known` therefore remains false.
- **Layouts vary:** external technical material documents a stock FM-1 map and
  firmware-specific alternatives, including different use of VM, settings and
  loader staging areas. Those examples are evidence that recipes must be
  firmware-specific, not generic offsets to copy into this project.
- **Different installation mechanisms:** Felucca's installer serves the logical
  package over USB-MIDI to a running firmware/update loader; the loader decides
  physical writes. M-Flasher-style ROM download mode writes flash directly.
  `ota.bin` is therefore not generically equivalent to a directly writable
  region.
- **Hub trust:** catalog metadata and a hash obtained through insecure TLS cannot
  establish package authorship, compatibility or recipe authority.
- **Unobserved hardware behavior:** this audit did not verify either FM-1 flash
  variant, interruption behavior, protected data, restore, or any multi-part
  sequence on physical hardware.

## 5. Recommended architecture

Use the existing layered model rather than extending `flasher.cpp` with
component-name branches:

1. Inspect the exact artifact with `artifact::inspect()` and bind the report to a
   streaming content identity.
2. Recognize only evidence-backed firmware; unknown or ambiguous results stop.
3. Resolve one reviewed, versioned recipe for that exact firmware/target pair.
   Destinations and mechanisms come from the recipe, never from UFW offsets.
4. Build an authoritative target descriptor from live device evidence and a
   reviewed FM-1 profile, including complete protected regions and flash
   geometry.
5. Require a versioned same-device backup and a prevalidated restore path.
6. Run `preflight::plan()` and expose confirmation only for a ready,
   production-evidence plan.
7. Add a small executor that iterates immutable `PlannedStep`s and dispatches to
   reusable adapters:
   - a direct-write adapter built from existing `jl`/`writer` mechanisms;
   - separate OTA or post-install adapters only where independently documented.
8. Verify each modifying step and the final protected-state/plan outcome. Record
   enough state to diagnose and safely resume or restore after interruption.

The first production slice should support one evidence-backed FM-1 package and
one direct-write recipe. It should not attempt generic interpretation of every
FWSC component.

## 6. Prioritized implementation stages

1. **Evidence and policy:** choose one legitimate FM-1 firmware/package set;
   document provenance, exact artifact identities, component semantics, target
   variants, destinations, protected regions, ordering and verification. Reject
   everything else.
2. **Reconcile and validate the planning layers:** align roadmap status with the
   existing recipe/preflight source, externally run their tests/build, and add a
   reviewed production recipe/target/trust resolution path without live writes.
3. **Backup and restore safety:** implement the versioned manifest, same-device
   validation and a simulated then physically validated restore workflow.
4. **Mock execution:** execute ordered plans against a deterministic flash model,
   including interruption, overlap, ordering and verification failures.
5. **Controlled direct-write integration:** adapt the current sector writer to
   execute only validated direct-write steps, with plan-wide protection and
   failure handling. Keep the legacy path separate until equivalence is proven.
6. **Physical acceptance:** validate the bounded recipe on supported FM-1 flash
   variants and both connection modes, including interruption and restoration.
7. **Additional mechanisms:** add another firmware recipe or an OTA adapter only
   when its protocol and recovery evidence are independently established.

## 7. Evidence still required

Before writing any new component or region, obtain and review:

- lawful, reproducible package samples and exact hashes;
- firmware-specific markers that distinguish family, variant and version;
- authoritative meaning of every component to be used;
- authoritative physical destination or OTA-logical meaning for each operation;
- required ordering, erase granularity, encryption/encoding and post-install
  behavior;
- compatibility across the known FM-1 flash-chip variants;
- a complete target protection map, including unit-specific/calibration data;
- expected behavior when a write is interrupted after each operation;
- verification criteria beyond package CRCs;
- a proven same-device restore procedure;
- an approved trust mechanism for Hub-sourced artifacts and recipes;
- physical test results on representative hardware.

External sources are useful evidence inputs, especially M-Flasher,
m-bootloader's specification, the FM-1 developers' wiki and Felucca's package
and installer tools. They must be reviewed and translated into narrowly scoped
project recipes; they are not themselves generic authority for all firmware.

## Recommended first implementation task

Create a **read-only, evidence-backed production profile and trusted recipe for
one selected FM-1 firmware package**, including exact artifact binding,
authoritative target/protection data and explicit ordered operations. Run it only
through recognition and preflight; do not connect it to the writer until the
versioned backup/restore gate and mock executor are complete.