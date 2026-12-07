# Phase 4.4 content detection and read-only inspection service

`src/inspection_service.h` and `src/inspection_service.cpp` provide the portable
content-first dispatch used by Advanced → Inspector → Browse SD. The service has
no display, keyboard, network, USB-host, ROM-mode, writer, flasher, package
builder, recipe, preflight or installation dependency.

## Dispatch and existing engines

The service reads only through `fw::Stream`:

1. It enforces the 16 MiB input limit and checks cancellation and optional live
   size probes between bounded reads and processing stages. Phase 4.6 also adds
   an optional coarse stage callback: preparing, format detection, FWSC
   validation/recognition, raw classification and finalising.
2. It recognises the exact eight-byte `FM1PKG\r\n` signature. Phase 4.4 reports
   only an FM1PKG candidate and `UNSUPPORTED`; it does not invoke the package
   builder or claim package integrity.
3. It probes FWSC content with `fw::looks_like_fwsc()` and delegates complete
   CRC validation, streaming SHA-256 and exact/layout/architecture recognition
   to `fm1pkg::portable::recognise_firmware()`.
4. Remaining bytes use `artifact::classify_unstructured_size()`, the same
   conservative size policy used by the artifact inspector for raw 1 MiB,
   smaller sector-aligned and unknown binary data.

Filename and extension values are not passed to the service. A valid FWSC with
an unusual extension is still FWSC; unrelated bytes named `.fwsc` remain
unknown.

The generic `recognition::production_registry()` remains intentionally empty.
Phase 4.4 does not populate or bypass it. Exact release recognition uses the
separate reviewed portable FM1PKG source-profile registry, which already
contains:

- `sloop.felucca.2.8.5`;
- `transitfm1.0.1.4`;
- `felucca.1.8.2`.

An exact result requires the registry's complete source SHA-256 and size plus
the required FWSC identity, logical size, woven count, ordered component layout
and exact component CRC values. A shared outer identity such as `FM-1_015`, a
matching size or a matching layout cannot produce an exact release result.

## Result model

`inspection::Result` is a fixed-capacity summary. It separates:

- detected format;
- service completion state;
- structural validity;
- integrity status;
- recognition confidence;
- exact/layout/shared/unknown/malformed/corrupted/unsupported/cancelled outcome;
- family id only where justified;
- profile and release ids only for exact recognition;
- file size and a fixed-capacity owned copy of each verified FWSC component-table
  record, including table ordinal, declared index/type/name, logical UFW offset,
  payload length, declared/calculated CRC16 and CRC verification state;
- error category and failing read offset where available;
- one fixed-capacity diagnostic record containing a category, optional first
  affected component table ordinal and declared type, affected count, and a
  bounded explanation;
- cancellation state;
- installation authority, which is always `INSTALLATION_AUTHORITY_NONE`.

The public result does not retain an artifact graph and recognition report at
the same time. `inspection::Workspace` is caller-owned and contains the existing
2 KiB streaming workspace plus one portable recognition report. Inspector owns
one static workspace so it is not placed on the Cardputer loop stack. Exact
target ABI sizes must be printed by the external validation command.

Phase 4.7-C copies component records only from the successful
`RecognitionReport::contents` already produced by the parser. It does not reopen
the file, reparse the component table or repeat component CRC reads. The records
are value-owned by `inspection::Result`, contain no pointers, and therefore
remain usable after the stream and workspace are reused or destroyed. The
zero-based table order is preserved exactly. `component_records_valid` is true
only after complete FWSC structural acceptance and verification of every
declared component CRC. Aggregate reset clears the flag, count and complete
array on every new inspection, including malformed, corrupted, I/O, cancellation,
raw-data and unsupported-container paths.

The parser's structural observations are deliberately not collapsed into each
public component record. Some observations are container-wide, and the bounded
observation list can itself be truncated; a per-component mask could therefore
look complete when evidence was omitted. The full bounded observation records
and truncation state remain in the caller-owned recognition workspace.

Phase 4.7-A adds a 96-byte bounded diagnostic detail and scalar metadata only.
On the host ABI the expected `inspection::Result` change is approximately 348
to 456 bytes (+108 bytes, including alignment). The exact host and Cardputer ADV
sizes remain external-validation measurements; no firmware-sized buffer,
dynamic allocation or additional workspace was added.

Phase 4.7-B does not enlarge `inspection::Result`. The caller-owned portable
recognition workspace now retains the parser's eight compact structural
observations and one typed parser issue. From the declared fields, the expected
increase is roughly 136-144 bytes depending on ABI padding. Exact host and
Cardputer ADV `sizeof` values remain external-validation measurements. The
parser still uses the existing 512-byte streaming CRC buffer and performs no
input-sized allocation.

Phase 4.7-C adds 32 fixed-capacity `ComponentRecord` values to
`inspection::Result`; it does not enlarge `Workspace`. From the declared fields,
each record is expected to occupy about 36-40 bytes depending on ABI padding, so
the result increases by roughly 1.15-1.28 KiB and is expected to total about
1.6-1.8 KiB on host and target ABIs. Inspector owns its production result as
static storage, so this is bounded static RAM rather than Cardputer loop-stack
growth. Host tests print `sizeof(ComponentRecord)`, `sizeof(Result)` and
`sizeof(Workspace)`; exact Cardputer ADV values remain external-validation
measurements.

## I/O, file changes and cancellation

`sdreadonly::inspect_file()` owns the production `SdFileStream` lifecycle. It:

- opens the selected untruncated catalog path with `FILE_READ`;
- rejects a size mismatch before parsing;
- supplies live-size and stream-error probes to the portable service;
- distinguishes open, seek, short-read, cancellation and size-change failures;
- supplies the service's host-testable close callback, which closes the stream
  on every service return path.

Cancellation is cooperative. It is checked before bounded reads and between
dispatch/recognition stages. Cancellation clears exact identity fields and
returns `CANCELLED`, never `CORRUPTED`. A single Arduino SD read cannot be
interrupted after it starts, so the existing parser/hash chunk bounds remain
important.

Stage callbacks are notifications only. They do not alter parsing, expose an
installation action, or claim percentage/byte progress. The Cardputer adapter
uses them to keep the running screen informative while the existing cancellation
callback polls Esc.

## Inspector integration boundary

The accepted Phase 4.3 browser, categories, rescan behavior and selection
preservation remain. Inspector now enters that live browser directly. Phase 4.6
opens metadata first, runs this service only after Enter, and builds the Phase 4.5
presenter from the completed stable result and copied selected-file source
strings. Failure and cancellation remain distinct lifecycle states.

## Generic structural hardening

Phase 4.7-B preserves the existing accepted-container contract while hardening
offset/length arithmetic and exposing unusual layout facts separately from
failures. Proven range, size, count and truncation violations are malformed;
declared CRC mismatches are integrity failures. Payload/table overlap,
component overlap, duplicate indices, zero lengths, gaps, trailing bytes and
nonzero uninterpreted header bytes are informational observations because the
available format evidence does not establish that those layouts are forbidden.

Alignment, padding values, component ordering/contiguity, reserved-field
semantics, uniqueness requirements, variant-specific CRC semantics,
updater/commit semantics and larger future layouts remain undocumented. The
service must not convert those unknowns into fabricated corruption,
compatibility or identity claims.

## Phase 4.7-A FWSC component coverage diagnostics

After the existing FWSC parser has accepted the container and verified all
declared CRCs, the inspection service identifies FWSC extension/auxiliary
component classes (declared type 100 and above) not recognised by the legacy
direct-flash path as opaque. This is generic and is not limited to types 101 or
102. Lower declared types that lack direct-flash support remain verified table
facts but do not by themselves replace the primary unknown-release diagnostic.
Opaque components do not change the package recognition outcome or turn a
complete inspection into a failure. A valid unregistered FWSC therefore remains
`OUTCOME_UNKNOWN`, `STATUS_COMPLETE` and `ERROR_NONE` even when it contains type
101 or another opaque extension type.

The structured diagnostic records the first opaque zero-based table ordinal,
its declared numeric type and the total opaque count. It establishes only that
Inspector preserves the verified entry without assigning an internal role,
destination or direct-write procedure. Under AD-011, a separately validated
request-driven OTA source may preserve and serve those logical bytes without
understanding their contents. Inspector still does not establish target
compatibility, installation authority, OTA preflight success or installation
success.

The service also assigns structured categories for unknown release, malformed
structure, integrity failure, unsupported container handling, cancellation and
I/O failure while retaining existing outcome, error and integrity fields as the
authoritative state. Aggregate reset of `inspection::Result` clears the complete
diagnostic between inspections.

Phase 4.7-B replaces the remaining service-side English CRC/damage search with
the parser's typed issue class. The bounded English text remains available for
human detail and backward compatibility, but it no longer decides malformed
versus integrity-failure state. Monitored stream errors and cancellation remain
authoritative service outcomes and are not reclassified as firmware corruption.

Informational structural observations do not override successful CRC
verification, opaque-component diagnostics, recognition results,
I/O failure or cancellation. They also do not establish a release identity or
compatibility. The current public `inspection::Result` remains a compact summary;
the complete bounded observations remain in the caller-owned portable
recognition workspace for parser/recognition consumers rather than being
collapsed into the single primary service diagnostic.

## Phase 4.7-C owned verified component records

For a successfully parsed FWSC, the service publishes one `ComponentRecord` for
every verified table entry, up to the parser's existing `fw::MAX_COMPONENTS`
limit of 32. This includes valid packages that remain unknown releases and
packages with opaque components such as declared type 101 or 102. Exact,
layout-candidate, shared-architecture and unknown classification continues to
use the existing recognition evidence; record publication and opacity neither
upgrade nor downgrade those outcomes.

Logical offsets remain package-relative UFW offsets. Names and declared numeric
types are retained as table facts only. Records contain no destination, role,
compatibility, recipe, device or write-plan field. Installation authority remains
`INSTALLATION_AUTHORITY_NONE` for every result.

Phase 4.7-D adds an independently testable presenter API for on-demand component
summary and detail rows. The existing PARTS section and live Cardputer UI remain
count-only; component selection and navigation are deferred to Phase 4.7-E. No
installation action or authority is added.

## Tests and validation

The focused host suite is:

```sh
CXX=/usr/bin/clang++ sh tests/run_inspection_service_tests.sh
```

It covers content-first detection, exact/layout/shared/unknown recognition,
shared identity, same-size different content, conflicting evidence, corruption,
malformation, unsupported component types, short reads, failed seeks, file-size
changes, the 16 MiB boundary, cancellation, repeatability, bounded reads and the
three production profile ids. Phase 4.7-B adds service regression coverage for
typed component-table CRC classification and malformed overflow-range
classification while confirming installation authority remains `NONE`. Phase
4.7-C adds record field/order/CRC provenance, post-stream lifetime, exact
32-entry capacity, repeatability/reset, malformed/corrupt/I/O/cancellation
clearing, unknown/exact outcomes and valid type-101/102 retention. Presenter
regression coverage confirms PARTS remains the same two count-only rows.

The user reported Phase 4.4 software validation as 154 passing host tests, zero
failures and a successful Cardputer ADV build. This does not establish physical
Phase 4.4 SD behavior or hardware acceptance.