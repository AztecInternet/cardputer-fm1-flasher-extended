# Read-only SD foundation

Phase 4.2 added reusable SD primitives. Phase 4.3 integrated their catalog and
read-only mount path into Advanced → Inspector. Phase 4.4 connects selected
paths to the bounded content-first inspection service. Task 2 now reuses the
same bounded catalogue and browser presentation for normal FWSC installation,
Advanced raw BIN selection and read-only Inspector browsing.

## Modules

- `src/sd_readonly_core.h` contains bounded, host-testable stream and catalog
  logic with no Arduino dependency.
- `src/sd_readonly.h` and `src/sd_readonly.cpp` adapt that logic to Arduino
  `SD`/`File` objects. Production file and directory opens use `FILE_READ`.
- `sd_mount_read_only()` in `src/sdcard.h` mounts the card without calling
  `SD.mkdir`, opening `/fm1/log.txt`, invoking `ulog()`, or falling back to the
  existing directory-creating mount path.

Existing boot, logging, flashing safeguards and Hub download behavior remain
unchanged. Inspector uses the read-only mount/catalog APIs. Normal installation
and Advanced raw BIN browsing reuse the catalogue but retain their existing
mount, validation and execution paths.

## `SdFileStream`

`sdreadonly::SdFileStream` implements `fw::Stream` and owns its open Arduino
`File`. It is non-copyable and non-movable. Destruction and `close()` close the
file deterministically and clear the published size/open state.

`open()`:

- closes any previous file first;
- uses `FILE_READ` only;
- rejects unavailable files and directories;
- converts file size to `uint32_t` only after checking against `UINT32_MAX`;
- leaves no open file and publishes size zero after failure.

`read_at()` uses subtraction-based range checks, rejects null destinations for
non-empty reads, checks seek and exact read length, and never allocates a buffer.
`StreamStatus` distinguishes cancellation, bounds, seek and short-read failures.

An optional caller-owned cancellation callback is polled before seeking and
again before reading. Cancellation does not close the stream; the caller may
reset its token and retry or reopen. The callback and its context must outlive
their use by the stream. Cancellation is cooperative: a single underlying SD
read cannot be interrupted after it starts, so future callers should continue
to request bounded chunks.

The generic `BasicSdFileStream` is used by host fakes to exercise the same
ownership, bounds and cancellation logic without filesystem mutation.

## Firmware catalog

`sdreadonly::FirmwareCatalog` is a fixed-capacity, non-recursive catalog. It
scans these roots in order:

1. `/fm1/firmware`
2. `/fm1`
3. `/`

Policies:

- maximum 48 retained entries;
- 128-byte path and 96-byte display-name records;
- hidden files and directories excluded;
- exact duplicate paths suppressed;
- overlong names/paths rejected, never truncated;
- file sizes above `UINT32_MAX` rejected;
- configurable inspection limit, default 16 MiB;
- case-insensitive `.fwsc`, `.ufw`, `.bin`, and other-file filter bits;
- extension values are browsing hints only and convey no firmware identity,
  compatibility, installation role or authority;
- missing roots, inaccessible roots/entries, size rejection, duplicates,
  overlong paths and capacity exhaustion are reported independently.

When more than 48 unique accepted candidates exist, the catalog retains the
lexicographically smallest 48 paths and sets `capacity_exhausted`. This makes
the bounded result deterministic without input-sized memory. Final entries are
sorted by full path. Browser contexts apply explicit FWSC, BIN or Inspector
views without copying entries or granting authority from an extension.

`scan_firmware_catalog()` scans an already mounted card. It does not mount the
card and performs no writes. Each production workflow owns one static catalog
instance so the approximately 11 KiB object is not placed on the loop task
stack.

## Inspector browsing integration

The normal Inspector entry opens the shared SD browser directly. It has three
simple tabs:

- **Firmware** for `.fwsc` extension hints;
- **Raw Images** for `.bin` extension hints, including backups;
- **Other Files** for `.ufw` and all other accepted regular files;
- **Scan Issues** for capacity, size, path and accessibility diagnostics.

Inspector scans these categories independently, applying the category filter
before insertion into one reused 48-entry catalogue. If a category exceeds that
capacity, exclusive lexicographic cursors provide bounded forward and reverse
pages without another full catalogue allocation or a global capacity increase.

Extensions are presentation hints only. Selecting an entry copies its bounded
name/path/size into stable metadata. Enter reopens that exact untruncated path
with `SdFileStream`, rejects stale size, invokes the portable Phase 4.4 service
with cooperative Esc cancellation and closes the stream on every path. Phase 4.6
then renders the Phase 4.5 presenter; disappeared or changed files remain rescan
failures and do not auto-overwrite the catalog.

Inspector-local controls are `;`/`.` Up/Down, `,`/`/` previous/next tab, Enter
or `6` inspect, `5` details, `R` rescan and Esc or `4` back. Selection and scroll
are preserved when returning from details or inspection and by full path across
a successful rescan where possible. Failed rescans clear the catalog and stale
selection.

The Advanced menu no longer passively mounts SD while idle. Inspector mounts
read-only only when opened. Explicit raw BIN and Hub workflows retain their
existing write-capable mount behavior when the user opens them, so their
directory setup and dispatch paths are unchanged.

## Shared browser contexts

`sd_firmware_browser_ui` now owns filtered catalogue views, catalogue-index
mapping, bounded selection/scroll state, full-path restoration, file metadata
details and the orange/teal Barlow list/detail presentation.

- Normal installation presents FWSC hints and dispatches only to the existing
  generic request-driven OTA validation workflow.
- Advanced raw BIN presents BIN hints and dispatches only to the existing raw
  parser, mandatory backup, protected-range planning and writer workflow.
- Inspector presents firmware, unknown and unsupported files for read-only
  details and content-first inspection, with no executable action.

Extensions remain browsing hints. Existing content parsers and preflight checks
decide whether a selected file is valid for a specific operation.

## Read-only guarantee and limitation

The new application code exposes no write, append, truncate, erase, directory
creation or logging operation. The Arduino adapter opens files and directories
with `FILE_READ` only.

This is an application-level guarantee, not an absolute physical write
guarantee. The Arduino ESP32 `SD`/FAT stack does not expose a read-only mount
flag or hardware write-protect contract. Mounting and card/filesystem behavior
must therefore be audited on physical hardware before acceptance. Phase 4.3
browser hardware acceptance is recorded, but physical Phase 4.4 content
inspection acceptance remains unclaimed.

## Resource limits

- no file-sized allocation;
- no recursion;
- no package-builder workspace;
- catalog storage is fixed at 48 entries;
- the approximately 11 KiB catalog should be long-lived/static on Cardputer,
  not an automatic local in a shallow task stack;
- stream reads use caller-provided buffers;
- scan-time storage is the catalog plus one directory entry;
- the selected-file service links the existing FWSC parser, portable exact
  profile recognizer and streaming SHA-256, but has no recipe, preflight,
  engine, writer, USB-host or ROM-mode dependency.

Host tests print exact host-ABI structure sizes. Cardputer ABI sizes must be
recorded by the external Cardputer ADV build/validation workflow.

## Deferred work

The read-only inspection path still does not add installation or
package-generation authority or perform full streaming FM1PKG inspection.
Those integrations require separately approved later tasks.