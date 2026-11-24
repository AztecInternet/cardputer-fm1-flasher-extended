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
addresses**. The verified table has no generic destination-address field, so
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

The existing `fw::inspect()` behaviour is unchanged: flashing still requires
a valid type-0 `flash.bin`, verifies its CRC and exposes only that logical flash
image to the current writer. The new inspector does not enable multipart
flashing.

## Tests

Run the host-side synthetic-package tests with:

```sh
tests/run_fw_file_tests.sh
```

The tests cover single-component and multipart packages, unknown components,
truncation, invalid offsets, malformed counts, empty input and preservation of
the existing `flash.bin` extraction path.

## Before multipart installation

Future work must establish component semantics, destination ranges,
prerequisites, erase/protection policies and verification rules from
authoritative firmware-specific evidence or manifests. Component names alone
are not a safe installation recipe.