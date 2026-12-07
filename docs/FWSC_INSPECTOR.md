# FWSC package inspector

`src/fw_file.cpp` contains a streaming, read-only inspector for M-VAVE/JieLi
`.fwsc` packages. It does not connect to or write to a synthesizer.

The general content-first artifact graph built on this parser is documented in
[`ARTIFACT_MODEL.md`](ARTIFACT_MODEL.md). The FWSC parser remains the single
implementation of FWSC/UFW structure and CRC validation.

## Verified container structure

An `.fwsc` file is a JieLi UFW image with a product identity woven into its
prefix. The prefix is divided into 48-byte physical blocks. The first 47 bytes
of each block belong to the logical UFW stream; byte 47 holds an encoded
identity character or `0x7D` after the identity ends. At least 20 such blocks
are woven.

Removing those woven bytes produces the logical UFW stream:

- A 64-byte header, ENC-encrypted with key `0xFFFF`.
- A file table of fixed 80-byte entries, also ENC-encrypted with `0xFFFF`.
- Component data addressed by logical UFW offsets.

The verified header fields used by this project are the header CRC16, file-list
CRC16, declared total size and file count. Each table entry exposes a numeric
type, index, data CRC16, logical UFW offset, data size and a 16-byte name.
Checksums are CRC16/XMODEM.

## Inspector output

`fw::inspect_components()` returns a fixed-size `fw::PackageContents` with up
to 32 `fw::ComponentInfo` entries. For each component it reports:

- name, numeric type and index;
- logical UFW offset and physical `.fwsc` offset of its first byte;
- whether its bytes are physically contiguous across the woven prefix;
- size;
- declared and calculated CRC16 and whether they match;
- whether the existing flasher recognises it (`type == 0`, name `flash.bin`);
- destination address status.

UFW component offsets are **package offsets, not destination flash
addresses**. The currently interpreted table fields include no generic
destination-address field, so
the inspector always reports destination unknown. It does not infer addresses
from filenames.

The UFW table also has no verified generic compression field. Individual
component formats may contain compressed data internally (for example, known
OTA-loader payloads), but this inspector does not decode or claim compression.

## Malformed packages and memory use

The parser validates the woven prefix, header CRC, component count, table
bounds, declared logical size, file-list CRC, every component's offset/length
and every declared component CRC16. Component CRCs are calculated by streaming
through a 512-byte buffer. Unknown component names and types are retained
without interpretation.

Phase 4.7-B makes the established rejection rules explicit. A package is
rejected as structurally malformed when the supported implementation can prove
one of the following:

- the woven prefix, logical header or fixed-size component table is truncated or
  cannot fit within the declared/actual logical container;
- the declared logical size differs from the actual de-woven logical size;
- the declared component count is zero or exceeds the fixed 32-component limit;
- a component offset is beyond the logical container, or its length exceeds the
  bytes remaining from that offset. These checks are subtraction-based so an
  offset-plus-length wrap cannot bypass validation.

A package is rejected for failed integrity when the supported header CRC16,
encrypted component-table CRC16 or any declared component CRC16 does not match.
The table CRC is checked before decrypted entry semantics are used, so damaged
table bytes are classified as an integrity failure rather than as a potentially
misleading range error.

The parser also returns up to eight fixed-capacity, informational structural
observations. They do not make an otherwise valid, CRC-verified package fail:

- a component range intersects the logical header or component table;
- two nonempty component payload ranges overlap;
- two entries declare the same component index;
- a component declares zero length;
- logical bytes between metadata/components are not referenced by a component;
- logical bytes after the last referenced component are unreferenced;
- bytes in the currently uninterpreted portion of the 64-byte header are
  nonzero.

Each observation contains only a code, informational severity, optional table
ordinals, and a logical range. If more than eight findings exist, the retained
prefix is deterministic and `observations_truncated` is set. No dynamic
allocation, file-sized buffer or duplicate component table is introduced.

The following properties remain undocumented and are deliberately **not**
rejected: component ordering, contiguity, alignment, gap or trailing-byte
contents, padding conventions, uniqueness requirements for declared indices,
zero-length legality, overlap legality, and the semantics of uninterpreted
header bytes. Unknown component types, including 101 and 102, remain
structurally inspectable. An observation describes an established layout fact;
it does not label the package corrupt, unsafe or incompatible.

`fw::inspect_components()` now optionally fills a small typed `fw::ParserIssue`
while retaining the existing bounded English error text for compatibility.
Issue classes distinguish malformed structure, declared-integrity failure and
stream I/O failure. Existing callers that do not request the typed issue remain
source-compatible.

The higher-level read-only inspection service does not reject or downgrade a
valid FWSC because a component's internal meaning is unknown. FWSC
extension/auxiliary component classes (declared type 100 and above) not
recognised by the legacy direct-flash path are reported generically as opaque,
including types 101 and 102. Lower declared types can also lack direct-flash
support without replacing the package's primary unknown-release diagnostic.
Every component's declared name/type/index, bounded range and verified CRC
remain inspectable facts; its role, destination and device compatibility remain
unestablished.

The existing `fw::inspect()` behaviour is unchanged: flashing still requires
a valid type-0 `flash.bin`, verifies its CRC and exposes only that logical flash
image to the current writer. The new inspector does not enable multipart
flashing.

The legacy `flash.bin` range check now also uses subtraction-based arithmetic;
no legacy flashing operation, size policy, model policy or installation workflow
was changed.

## Tests

Run the host-side synthetic-package tests with:

```sh
tests/run_fw_file_tests.sh
```

The synthetic tests cover single-component and multipart packages, unknown
types including 101/102, truncation, excessive counts, declared-size mismatch,
offset/length overflow boundaries, typed error classification, CRC precedence,
metadata and component overlap observations, duplicate indices, zero-length
entries, gaps, trailing bytes, nonstandard alignment, uninterpreted header-byte
variations, fixed observation capacity, repeatability, stale-state clearing and
preservation of the existing `flash.bin` extraction path.

## Relationship to request-driven OTA

The Inspector remains diagnostic and grants no installation authority. For
host-directed multipart or direct flashing, component semantics, destination
ranges and protection policy still require authoritative firmware-specific
evidence. Component names and numeric types alone are not a safe direct-write
recipe.

AD-011 separately permits established request-driven FM-1 OTA to serve bounded
logical bytes from a validated package without host-side destination inference.
In that path, an opaque component is not corrupt merely because Inspector cannot
describe its semantics. Its bytes can be preserved and served as part of the
validated package without interpreting their internal contents. The
request-driven package source is implemented in `src/fm1_fwsc_package.*`; it
does not turn Inspector output into authority, establish target compatibility or
replace device-specific OTA preflight.

Successful structural and CRC inspection proves only the implemented container
invariants and declared checks. It does not establish component semantics,
release identity, target compatibility, installation safety or authority.