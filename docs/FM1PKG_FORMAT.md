# FM1PKG offline firmware package format

## Status and safety boundary

Format version 1 is a host-side, read-only packaging prototype for firmware
inspection and deterministic simulation. It is **NOT AUTHORISED FOR LIVE
FLASHING**.

The host reader, simulator and compatibility API remain isolated in
`tools/fm1pkg.*`. The bounded registry, recognizer and streaming package builder
are shared portable code under `src/` and are linked into Cardputer firmware for
the diagnostic integration described below. They have no SD, Hub, USB, ROM,
engine, transport or hardware API, and the existing live flasher does not
recognise `.fm1pkg` files.

`tools/fm1pkg_import.*` adds host-only URL acquisition. Downloaded bytes remain
untrusted data and are never executed. Importing, recognition and package
generation do not connect to Cardputer, SD, Hub, ROM, USB or writer code.

An internally valid package is not trusted installation authority. The manifest
is untrusted input even when its envelope and payload hashes match. Version 1's
public authority check always denies live installation.

## Design goals

The container is family-neutral. It can carry:

- multiple named payloads and comparison-only data;
- source identity and provenance;
- hardware constraints and flash geometry;
- protected and preserved regions;
- ordered comparison, write, erase, verification and post-install operation
  descriptions;
- backup, recovery, precondition and post-install requirements;
- machine-readable unresolved blockers;
- SHA-256 identities for the canonical manifest and every payload.

Firmware-specific facts belong in source profiles and manifests, not in the
generic reader. The current exact profiles are SLOOP/Felucca 2.8.5,
TransitFM1 0.1.4 and Felucca 1.8.2.

## Profile registry and recognition

The host tool has a versioned packaging-profile registry separate from the
container reader. Each exact profile records:

- registry and profile schema versions;
- family and exact release identifiers;
- exact source size and SHA-256;
- expected FWSC identity, logical size, woven-block count, ordered component
  layout and exact component CRC16 values;
- bounded component-slice extraction rules and output-payload declarations;
- ordered comparison, write and verification operation descriptions;
- target hardware constraints, installation map and protected regions;
- unresolved blocking requirements;
- profile-owned backup, recovery, precondition, post-install, verification and
  unresolved-safety declarations consumed by one generic builder.

The registry contains the reviewed SLOOP/Felucca 2.8.5 source, the exact,
hash-bound TransitFM1 0.1.4 source and the exact Felucca 1.8.2 release. No
layout is inferred for any other Felucca-derived, Transit-derived, stock,
JIANT or Baud Girl release.

Recognition has four importer-facing levels:

- **EXACT MATCH:** complete SHA-256 and size match a registered release, the
  FWSC/UFW parser verifies structure and every component CRC, and the exact
  structural profile matches. Only this level can select an offline package
  builder.
- **EXACT-LAYOUT CANDIDATE:** a valid package matches identity, logical size,
  woven count, ordered component layout and exact component CRCs, but its full
  hash/size is not a registered release. It has no exact release, profile id or
  automatic packaging authority.
- **SHARED ARCHITECTURE EVIDENCE:** component names, types, indexes, offsets and
  lengths match a reviewed installation architecture, but identity, logical size
  or exact CRC fingerprint differs. It does not identify a family and never
  authorises packaging.
- **UNKNOWN:** structure is unsupported, malformed/corrupted, ambiguous, or does
  not sufficiently match a registered family fingerprint. Available structural
  information and parser errors are still reported.

URL, filename and package labels are not recognition evidence. A matching outer
identity alone is also insufficient. Recognition never derives physical flash
destinations from FWSC logical component offsets.

### Shared portable registry and recognition core

The authoritative packaging-profile registry and exact-release recognizer are
implemented in `src/fm1pkg_profile_registry.*` and
`src/fm1pkg_profile_recognition.*`. They are ordinary dependency-free C++ and
are compiled for both the host tooling and Cardputer ADV. The host API retains
its existing `std::vector` and `std::string` types as a compatibility layer, but
those containers are populated from the shared static registry and are not a
second source of profile data.

The shared registry consists of immutable pointer/count views over static
arrays. Recognition uses the existing `fw::Stream`, `fw::inspect_components()`
and the Phase 1 streaming SHA-256 implementation. It performs bounded linear
passes over at most eight profiles and 32 components per profile. Reports hold
at most eight evidence codes and eight discrepancy codes plus one fixed
160-byte inspection-error buffer. No firmware-sized allocation, nested runtime
registry, recursive traversal or PSRAM assumption is used.

The shared recognizer requires a caller-owned 2048-byte `StreamWorkspace`.
`RecognitionReport` additionally contains one fixed `fw::PackageContents` and
small fixed report metadata. The three production profiles, their arrays and
their strings are static read-only data and therefore primarily increase flash,
not runtime heap use. The host-only custom-registry adapter uses bounded stack
storage for at most eight profiles and 32 component expectations per profile.
Exact compiler/linker flash and RAM deltas remain to be recorded during the
external Cardputer ADV build; no build result is claimed here.

### Cardputer linkage diagnostic

`src/fm1pkg_cardputer_linkage.*` exposes the immutable
`fm1pkg::cardputer::CARDPUTER_LINKAGE_INTEGRATION` table. Its three entries point
directly to the shared `fm1pkg::portable::profile_registry()`, default
`fm1pkg::portable::recognise_firmware()` and
`fm1pkg::portable::build_package()` entry points. A caller supplies all streams,
reports, plans, writers, error storage and workspaces; the integration owns no
firmware or package buffer and performs no automatic recognition or build.

The retained Cardputer Home debug loop accepts the hardware-CDC command `P`.
It invokes only the registry entry and prints the bounded profile count plus the
three profile ids, families and expected source sizes. It does not redraw the
UI, access SD, open firmware, contact hardware or invoke recognition. The
recognizer pointer remains available to ordinary Cardputer code that already
has a caller-supplied stream.

After an external PlatformIO build, linkage can be verified from
`.pio/build/cardputer-adv/firmware.elf` with the target toolchain's `nm -C` or
`objdump -t -C`. The retained symbols to find are:

- `fm1pkg::cardputer::CARDPUTER_LINKAGE_INTEGRATION`
- `fm1pkg::portable::profile_registry()`
- `fm1pkg::portable::recognise_firmware(fw::Stream&, fm1pkg::portable::RecognitionReport*, fm1pkg::StreamWorkspace*, char*, size_t)`
- `fm1pkg::portable::build_package(fw::Stream&, const fm1pkg::portable::Profile&, fm1pkg::ByteWriter*, uint64_t, fm1pkg::portable::PackageBuildPlan*, fm1pkg::portable::PackageBuilderWorkspace*, char*, size_t)`
- `fm1pkg::hash_stream(fw::Stream&, fm1pkg::Digest*, fm1pkg::StreamWorkspace*, char*, size_t)`
- `fw::inspect_components(fw::Stream&, fw::PackageContents*, char*, size_t)`

The integration-table relocations to the default recognizer and builder
demonstrate that their implementations are retained, while the recognizer's
calls retain the streaming SHA-256 and FWSC inspection dependencies. The
diagnostic copies the recognizer and builder entries into volatile locals before
reporting their presence, so an LTO build cannot replace the retained runtime
references with compile-time constants. This does not invoke recognition or
building, allocate their caller-owned workspaces, disable section garbage
collection or retain unrelated code.

## Binary envelope, version 1

All integers are unsigned little-endian. Offsets are from the start of the file.

### Header: 68 bytes

| Offset | Size | Field |
|---:|---:|---|
| `0` | 8 | Magic: `FM1PKG\r\n` |
| `8` | 2 | Container format version (`1`) |
| `10` | 2 | Header size (`68`) |
| `12` | 4 | Canonical manifest byte length |
| `16` | 2 | Payload count, 1–32 |
| `18` | 2 | Directory-entry size (`128`) |
| `20` | 8 | Payload-directory offset |
| `28` | 8 | Total package size |
| `36` | 32 | SHA-256 of the exact canonical manifest bytes |

The manifest begins immediately after the header. The directory begins
immediately after the manifest. Payload data begins at the next 16-byte aligned
offset after the directory.

### Payload directory entry: 128 bytes

| Offset | Size | Field |
|---:|---:|---|
| `0` | 32 | NUL-padded payload id |
| `32` | 32 | NUL-padded role |
| `64` | 8 | Payload data offset, 16-byte aligned |
| `72` | 8 | Payload byte length |
| `80` | 32 | Payload SHA-256 |
| `112` | 4 | Flags; bit 0 means candidate writable data |
| `116` | 12 | Reserved, zero in version 1 |

Directory entries must be ordered, non-overlapping and within the declared file
size. The reader rejects unknown flag bits, hash mismatches, malformed strings,
overlaps and out-of-bounds ranges.

## Canonical manifest

The manifest is printable ASCII `key=value` text:

- one field per line;
- keys sorted by raw byte order;
- exactly one `=` per line;
- no empty keys or values;
- a final newline is mandatory;
- duplicate keys are forbidden;
- no timestamps, host paths or generation-dependent values are included.

This representation makes package generation deterministic and keeps the
initial reader dependency-free. The generic reader treats unknown descriptive
fields as data, while validating the required format, safety, payload,
operation, region and unresolved-blocker fields.

Required safety fields include:

```text
authorization.live_flashing=denied
authorization.statement=NOT AUTHORISED FOR LIVE FLASHING
authorization.trust_model=manifest_is_untrusted_input
package.purpose=inspection_and_deterministic_simulation_only
unresolved.N.blocking=true
```

Payload declarations must exactly match the binary directory's id, role, size,
SHA-256 and candidate-writable flag.

## SLOOP/Felucca 2.8.5 source profile

`fm1pkg::sloop_285_profile()` accepts only:

- file size: `610076` bytes;
- SHA-256:
  `b0446effb840740a3aa5c386ce004e79334e4f833d48d82a9eb5edbfde92ae67`;
- FWSC identity: `FM-1_900`;
- logical UFW size: `610056` bytes;
- 20 woven identity blocks;
- exactly two CRC-valid components in this order:
  - `flash.bin`, type `0`, index `0`, logical offset `0x400`, length
    `0x93000`, CRC16 `0xDA10`;
  - `ota.bin`, type `100`, index `1`, logical offset `0x93400`, length
    `6920`, CRC16 `0x9F7A`.

For byte-for-byte compatibility with the original version 1 package, its
canonical manifest retains the historical mixed component-size spelling:
`flash.bin` is written as `0x93000`, while `ota.bin` is written as decimal
`6920`. Profiles own this serialization choice; it does not change either
component's validated byte length or the version 1 manifest grammar.

The shared `fw::inspect_components()` parser validates the woven FWSC prefix,
UFW header, declared size, file-table bounds, file-list CRC16, component bounds
and both component CRC16 values. The package builder does not duplicate that
parser.

The generated package contains:

1. `device-head-reference`: exact `flash.bin[0..0x4000)`, comparison-only and
   never writable;
2. `application-ciphertext`: exact `flash.bin[0x4000..0x93000)`, length
   `0x8F000`, unchanged and still in its original encrypted representation.

`ota.bin` is validated as part of exact source-package structure but is not
packaged as installation data because the reviewed direct-ROM candidate does
not permanently write it.

The manifest records the two supported JEDEC IDs (`0x856014`, `0xB36014`), chip
key `0x980F`, 1 MiB geometry, destination `0x4000`, readback verification,
device-head equality, full-device backup, same-device recovery and post-install
requirements.

The candidate protection map is:

- `0x00000..0x03FFF`: protected head;
- `0x93000..0xDFFFF`: preserve;
- `0xE0000..0xE4FFF`: preserve pending a resolved OTA-staging final-state policy;
- `0xE5000..0xFFFFF`: preserve.

The unresolved OTA cleanup policy, validated same-device restore path and
physical validation on both supported flash variants are explicit blocking
records.

## TransitFM1 0.1.4 source profile

`fm1pkg::transit_014_profile()` accepts only:

- file size: `610622` bytes;
- SHA-256:
  `3ba8541031b2973c6aec07dc91ff4d9499ae8c51658c6093c5e334e77979f668`;
- FWSC identity: `FM-1_015`;
- logical UFW size: `610602` bytes;
- 20 woven identity blocks;
- exactly two CRC-valid components in this order:
  - `flash.bin`, type `0`, index `0`, logical offset `0x400`, length
    `0x93000`, CRC16 `0x3F1E`;
  - `ota.bin`, type `100`, index `1`, logical offset `0x93400`, length
    `7466`, CRC16 `0xAEDF`.

The outer identity deliberately overlaps the official V15 identity. It is not
used as sufficient recognition evidence: exact packaging requires the complete
SHA-256, byte length, identity and ordered component structure. A different
package claiming `FM-1_015` remains unknown.

The generated offline package uses the same bounded extraction shape as the
reviewed SLOOP candidate: a comparison-only `0x4000`-byte package head and the
unchanged `flash.bin[0x4000..0x93000)` application ciphertext. This reuse does
not claim equivalent runtime installation semantics. Transit carries a rescue
stub, commit marker and persistent own loader, and its updater does not use the
incoming package's `ota.bin` as the executing replacement loader.

The candidate map protects the head and preserves all bytes from `0x93000`
upward, including the persistent rescue-loader area at `0xE0000..0xE4FFF`.
Blocking requirements cover commit-order power-cut validation, rescue-loader
reconciliation, same-device restoration and physical validation on both known
flash variants. The deterministic simulator does not model Transit's
commit-sector ordering, staged-loader handover, flash physics or power-loss
recovery.

The Transit manifest also records the exact release URL and explicitly states
that the ChoralRoot-derived application-region stub is evidence, the commit
marker is observed around `0x91FE0`, the persistent recovery loader at
`0xE0000` is preserved existing state rather than a package write, and the
direct-ROM candidate is not equivalent to Transit's special interruption-safe
OTA ordering.

## Felucca 1.8.2 source profile

`fm1pkg::felucca_182_profile()` accepts only:

- file size: `610286` bytes;
- SHA-256:
  `770ea7c756088d08ac59a193f1ae78126476c3c8251a86938c837ead5ab0048a`;
- FWSC identity: `FM-1_918`;
- logical UFW size: `610266` bytes;
- 20 woven identity blocks;
- exactly two CRC-valid components in this order:
  - `flash.bin`, type `0`, index `0`, logical offset `0x400`, length
    `0x93000`, CRC16 `0xCB11`;
  - `ota.bin`, type `100`, index `1`, logical offset `0x93400`, length
    `7130` (`0x1BDA`), CRC16 `0x1AE0`.

The pinned v1.8.2 source independently establishes the physical candidate
boundary. `tools/fm1pkg_make.py` defines a `0x93000`-byte `flash.bin`, puts the
SFC-encrypted application region at `0x4000`, and uses chip key `0x980F`.
`firmware/loader/ldr_core.c` requires `flash.bin` to end exactly at `0x93000`,
never writes `[0,0x4000)`, and installs only `[0x4000,0x93000)`. The linker maps
the application at XIP address `0x02000120` with a bounded `0x8DFBC` app slot.

The generated offline package therefore contains the same two generic payload
roles as the other profiles:

1. `device-head-reference`: exact `flash.bin[0..0x4000)`, comparison-only;
2. `application-ciphertext`: exact `flash.bin[0x4000..0x93000)`, length
   `0x8F000`, unchanged in its original SFC-encrypted representation.

`ota.bin` is structurally and CRC validated but is not a writable offline
payload. Felucca's real updater stages that loader at `0xE0000..0xE4FFF`, writes
an update record at `0xE4F00`, then lets the SPL run a sector-wise installer.
That loader validates the device-derived chip key, checks the whole package
before erasing, retries changing transfers, verifies every programmed sector,
clears update records and supports resume after power loss while the record is
present.

The version 1 direct-ROM candidate deliberately does not reproduce those
staging, record, retry, cleanup or resume semantics. Its candidate map is:

- `0x00000..0x03FFF`: protected comparison head;
- `0x04000..0x92FFF`: candidate application write;
- `0x93000..0xFFFFF`: preserve, including Felucca user data, update records and
  the normal updater's staging area.

Blocking requirements therefore retain inspection/simulation-only status until
direct-ROM equivalence, same-device recovery and both supported flash variants
have independent physical validation. Shared architecture with SLOOP is not
treated as installation-safety evidence.

## Offline commands

Build the host tool externally:

```sh
sh tools/build_fm1pkg.sh
```

Interactively import an original firmware URL:

```sh
.pio/native-tools/fm1pkg import
```

The command prompts for a full `https://` URL, downloads into
`.fm1pkg-imports/`, inspects and recognises the bytes, and creates a sibling
`.fm1pkg` only for an exact registered release.

For automation or a future GUI, pass the URL and optional package output:

```sh
.pio/native-tools/fm1pkg import \
  'https://example.invalid/original.fwsc' \
  /absolute/path/to/output.fm1pkg
```

Inspect and recognise an already downloaded original without packaging it:

```sh
.pio/native-tools/fm1pkg recognise /absolute/path/to/original.fwsc
```

The downloader executes `curl` directly without a shell. It requires HTTPS for
the initial URL and every redirect, rejects embedded credentials and control
characters, follows at most five redirects, uses 15-second connect and
120-second total timeouts, and limits downloads to 16 MiB. Downloads and package
outputs use exclusive creation and never overwrite an existing file. Partial
curl downloads are removed after failure. Downloaded content is never executed.

Create the reviewed package:

```sh
.pio/native-tools/fm1pkg build-sloop-2.8.5 \
  /absolute/path/to/sloop-2.8.5.fwsc \
  /absolute/path/to/sloop-2.8.5.fm1pkg
```

Create the exact TransitFM1 package candidate:

```sh
.pio/native-tools/fm1pkg build-transit-0.1.4 \
  /absolute/path/to/transit-0.1.4.fwsc \
  /absolute/path/to/transit-0.1.4.fm1pkg
```

Create the exact Felucca package candidate:

```sh
.pio/native-tools/fm1pkg build-felucca-1.8.2 \
  /absolute/path/to/felucca-1.8.2.fwsc \
  /absolute/path/to/felucca-1.8.2.fm1pkg
```

Inspect and integrity-check it without hardware:

```sh
.pio/native-tools/fm1pkg inspect /absolute/path/to/sloop-2.8.5.fm1pkg
```

Simulate the candidate operations against an artificial 1 MiB image whose
first `0x4000` bytes equal the packaged comparison head:

```sh
.pio/native-tools/fm1pkg simulate \
  /absolute/path/to/sloop-2.8.5.fm1pkg \
  /absolute/path/to/artificial-initial-1m.bin \
  /absolute/path/to/artificial-result-1m.bin
```

The simulator checks the head-equality precondition, applies only declared
candidate writes or artificial `0xFF` erase fills, rejects overlap with every protected/preserved region and
confirms that no byte outside the declared destination changed. It does not
model power loss, erase physics, device protocols or hardware behaviour.

## Adding future profiles

A future reviewed FM-1 firmware release should add profile-side data or code that:

1. binds an exact reviewed source SHA-256 and size;
2. invokes existing artifact/FWSC parsers where applicable;
3. validates exact component structure and integrity;
4. extracts unchanged payload and comparison ranges;
5. emits the generic manifest vocabulary and payload directory;
6. keeps unresolved facts as blocking records.

The generic `decode_package()`, envelope integrity checks, canonical manifest
parser and payload reader do not require family-specific branches. A new
container or manifest schema version is required if a future profile needs
semantics that version 1 cannot express safely; readers must fail closed on an
unsupported version.

## Tests and current validation status

Run externally:

```sh
CXX=/usr/bin/clang++ sh tests/run_fm1pkg_tests.sh
```

The suite covers SHA-256 correctness, exact source recognition, exact-layout and
shared-architecture reporting, all three registered profiles, rejection of shared
`FM-1_015` identity without an exact Transit hash,
incorrect hash,
corrupted FWSC/component CRC, changed component boundaries, exact payload
extraction, manifest validation, deterministic bytes, internal payload
corruption, exact component-CRC mismatch, head equality, protected-region
preservation and unconditional live installation rejection. When local evidence
artifacts are present, it also checks the real Transit and Felucca artifacts,
Felucca payload bytes and protected-region simulation, cross-profile rejection,
and compares new SLOOP output byte-for-byte with the checked-in golden
`.fm1pkg`.

It also covers the reusable registry, exact/exact-layout/shared-architecture/unknown recognition,
altered layouts, malformed and unsupported inputs, fake downloader failures,
corrupted downloaded data, deterministic generation, HTTPS-only URL validation,
and curl's HTTPS-only redirect policy. Importer tests use injected downloaders
and do not access the network.

## Phase 3 desktop-side acceptance record

Recorded on 2026-12-01. Evidence is separated by observer so compilation and
desktop checks are not confused with physical Cardputer ADV validation.

### Externally observed evidence

- The user independently ran the post-repair host suite in Ghostty: **36 tests
  passed, 0 failed**. The suite's real-artifact branches cover SLOOP 2.8.5,
  TransitFM1 0.1.4 and Felucca 1.8.2 source recognition, deterministic portable
  generation and portable/legacy parity; SLOOP additionally has exact golden
  package equality coverage.
- The user independently rebuilt `cardputer-adv` after the malformed
  verification-reference repair. The build succeeded and copied the
  application firmware to `~/Desktop/FM1-Flasher-Extended.bin`.
- The externally observed build measurements were **1,542,907 / 3,342,336
  bytes flash (46.2%)** and **106,768 / 327,680 bytes static RAM (32.6%)**.

### Evidence inspected in this acceptance task

- `src/fm1pkg_cardputer_linkage.cpp` stores direct pointers to the shared
  registry, recognizer and streaming builder in the immutable linkage table.
  `src/ui.cpp` reads the table, calls only the registry entry and copies the
  recognizer and builder pointers to volatile locals for the `P` diagnostic.
- No production Cardputer source instantiates `PackageBuilderWorkspace`. The
  only concrete workspace instances found are in host tests and the host tool.
  The current Cardputer firmware therefore links builder code but adds no
  workspace object to static/global RAM, performs no builder heap allocation
  and places no builder workspace on a task stack.
- The linkage diagnostic neither invokes recognition nor invokes the builder;
  it therefore cannot implicitly allocate either caller-owned workspace. No
  genuine current memory-safety defect was identified in this integration.
- The project documentation and release layout distinguish `firmware.bin` as
  the application-only image for offset `0x10000` and
  `firmware.factory.bin` as the merged image for offset `0x0`.

### Executable evidence blocked in this task

The integrated command runner was attempted once and stalled for more than 300
seconds before emitting output. In accordance with AD-008 it was not retried.
Consequently this task does **not** claim personally observed target-tool symbol
output, an exact target-ABI workspace size/alignment, or SHA-256 equality of the
build and Desktop binaries. Those three checks remain desktop-side acceptance
gates until the following self-contained Ghostty command succeeds:

```sh
set -euo pipefail

ROOT=/Users/paulrandall/Documents/fm1-flasher-extender/cardputer-fm1-flasher-extended
ELF="$ROOT/.pio/build/cardputer-adv/firmware.elf"
BIN="$ROOT/.pio/build/cardputer-adv/firmware.bin"
DESKTOP=/Users/paulrandall/Desktop/FM1-Flasher-Extended.bin
PACKAGES=/Users/paulrandall/.platformio/packages

NM="$(find "$PACKAGES" -type f \( -name xtensa-esp32s3-elf-nm -o -name xtensa-esp-elf-nm \) -perm +111 -print -quit)"
OBJDUMP="$(find "$PACKAGES" -type f \( -name xtensa-esp32s3-elf-objdump -o -name xtensa-esp-elf-objdump \) -perm +111 -print -quit)"
CXX="$(find "$PACKAGES" -type f \( -name xtensa-esp32s3-elf-g++ -o -name xtensa-esp-elf-g++ \) -perm +111 -print -quit)"

test -x "$NM"
test -x "$OBJDUMP"
test -x "$CXX"
test -f "$ELF"
test -f "$BIN"
test -f "$DESKTOP"

printf '=== absolute target tools ===\nNM=%s\nOBJDUMP=%s\nCXX=%s\n' \
  "$NM" "$OBJDUMP" "$CXX"

printf '\n=== firmware artifacts ===\n'
stat -f '%N | %z bytes | %Sm' -t '%Y-%m-%dT%H:%M:%S%z' \
  "$ELF" "$BIN" "$DESKTOP"
shasum -a 256 "$BIN" "$DESKTOP"
cmp -s "$BIN" "$DESKTOP"
printf 'firmware.bin and Desktop copy are byte-for-byte equal\n'

printf '\n=== demangled ELF symbols ===\n'
PATTERN='CARDPUTER_LINKAGE_INTEGRATION|fm1pkg::portable::profile_registry|fm1pkg::portable::recognise_firmware|fm1pkg::portable::build_package|fm1pkg::hash_stream|fw::inspect_components'
"$NM" -C -S "$ELF" | grep -E "$PATTERN" || true
"$OBJDUMP" -t -C "$ELF" | grep -E "$PATTERN" || true

printf '\n=== linkage-table relocations/disassembly ===\n'
"$OBJDUMP" -r -C "$ELF" | grep -E "$PATTERN" || true
"$OBJDUMP" -d -C "$ELF" | grep -A24 -B4 -E \
  'report_fm1pkg_linkage|fm1pkg::portable::recognise_firmware|fm1pkg::portable::build_package' || true

printf '\n=== exact ESP32-S3 ABI workspace measurements ===\n'
PROBE=/tmp/fm1pkg_workspace_probe.cpp
OBJECT=/tmp/fm1pkg_workspace_probe.o
cat > "$PROBE" <<'EOF'
#include "fm1pkg_stream_builder.h"
extern "C" unsigned char fm1pkg_workspace_size[
    sizeof(fm1pkg::portable::PackageBuilderWorkspace)];
extern "C" unsigned char fm1pkg_workspace_alignment[
    alignof(fm1pkg::portable::PackageBuilderWorkspace)];
EOF
"$CXX" -std=gnu++17 -fno-exceptions -fno-rtti -I"$ROOT/src" \
  -c "$PROBE" -o "$OBJECT"
SIZE_HEX="$("$NM" -S --defined-only "$OBJECT" | awk '$NF == "fm1pkg_workspace_size" {print $2; exit}')"
ALIGN_HEX="$("$NM" -S --defined-only "$OBJECT" | awk '$NF == "fm1pkg_workspace_alignment" {print $2; exit}')"
test -n "$SIZE_HEX"
test -n "$ALIGN_HEX"
/usr/bin/python3 - "$SIZE_HEX" "$ALIGN_HEX" <<'PY'
import sys
size = int(sys.argv[1], 16)
alignment = int(sys.argv[2], 16)
print(f"PackageBuilderWorkspace: {size} bytes ({size / 1024:.3f} KiB)")
print(f"PackageBuilderWorkspace alignment: {alignment} bytes")
PY
rm -f "$PROBE" "$OBJECT"
```

The compiler-produced size must be recorded before normal FreeRTOS task-stack
allocation is considered. Independently of the exact result, the explicit 16
KiB manifest arena plus the stream, recognition and metadata members make an
ordinary task-stack instance unsafe. A future Cardputer package-building
workflow should own one deliberately long-lived workspace outside the task
stack: preferably a single controlled static workspace when concurrency is not
required, or a checked one-time internal-RAM heap allocation with an explicit
failure path and no PSRAM assumption. It must not allocate a workspace per
operation or permit concurrent unsynchronised reuse.

### Remaining physical acceptance

Physical Cardputer ADV testing remains separate and is not implied by host tests
or compilation. It must confirm normal boot and existing workflows, the `P`
diagnostic's three-profile/recognizer/builder report, stable runtime heap and
task stacks, and—before any future on-device package builder is enabled—safe
workspace allocation/failure handling and SD read/write error behaviour. Package
recognition and generation remain inspection/simulation functions and grant no
live-flashing authority.