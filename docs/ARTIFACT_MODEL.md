# Universal read-only artifact model

`src/artifact.h` and `src/artifact.cpp` provide content-first, bounded inspection
of firmware artifacts. The model is deliberately independent of the existing
flasher, writer, backup, rescue, USB and Hub workflows.

Inspection does **not** grant permission to install an artifact. The API has no
flash destinations, installation recipes, transports, erase operations or write
operations.

## Public API

`artifact::inspect(fw::Stream &, artifact::Report *, ...)` reads an artifact
through the existing random-access `fw::Stream` interface and fills a fixed-size
report. It returns a report for valid, malformed, corrupted and unknown input.

`artifact::SubrangeSource` exposes a bounded view of another `fw::Stream`.
Offsets in the view are relative to the view, and reads cannot cross its range.
This allows nested artifacts to be inspected without copying their contents into
RAM.

The report contains:

- top-level and nested artifact classifications;
- byte sizes;
- structural and integrity status;
- FWSC package identity;
- component names, types and indexes;
- logical UFW and physical package offsets;
- component sizes and CRC16 values;
- parent, child and sibling relationships;
- bounded warnings and parser errors.

Component offsets remain package offsets. They are never interpreted as flash
destinations.

## Initial classifications

| Classification | Meaning |
|---|---|
| `FORMAT_FWSC` | Content has a woven FWSC identity prefix; full UFW validation determines validity and integrity |
| `FORMAT_RAW_FLASH_IMAGE` | Exactly 1 MiB of otherwise unrecognised raw data |
| `FORMAT_RAW_BINARY` | Otherwise unrecognised non-empty sector-aligned data |
| `FORMAT_UNKNOWN_BINARY` | Data not matching a supported structured format or conservative raw-image shape |
| `FORMAT_UNKNOWN` | Internal/default state, including an unavailable child view |

A 1 MiB raw image is **not** called a backup. A smaller sector-aligned binary is
**not** called an application image. Both receive warnings that provenance,
role and destination are unverified.

Filename extensions are not accepted by the artifact API and therefore cannot
determine classification.

## FWSC integration

The artifact inspector reuses `fw::inspect_components()` for all FWSC structure
and CRC validation. It does not duplicate the UFW parser. Two narrow read-only
helpers in `fw_file` support integration:

- `fw::looks_like_fwsc()` performs a content-only woven-prefix probe so damaged
  FWSC files remain recognisable as malformed or corrupted FWSC candidates.
- `fw::read_fwsc_identity()` retains the outer identity in reports even when the
  UFW header, table or component integrity is invalid.
- `fw::read_ufw_bytes()` provides bounded reads from the logical de-woven UFW
  stream, allowing component subrange views without copying.

Every valid component is represented as a child node and is itself inspected.
This already permits nested FWSC containers. No speculative decompression or
unknown encryption is attempted.

## Structure and integrity

Structure and integrity are separate:

- `STRUCTURE_VALID`: the supported container parser accepted all bounds and
  structural fields.
- `STRUCTURE_MALFORMED`: a supported-looking container failed parsing or bounds
  validation.
- `STRUCTURE_NOT_APPLICABLE`: raw or unknown data has no supported container
  structure to validate.
- `INTEGRITY_VERIFIED`: all currently supported integrity checks passed.
- `INTEGRITY_FAILED`: a declared CRC check failed.
- `INTEGRITY_NOT_AVAILABLE`: no supported checksum exists, or parsing failed
  before integrity could be established.

Unknown data remains inspectable and receives a warning rather than an inferred
purpose. A raw child of a valid FWSC package reports verified integrity because
the enclosing component CRC16 was checked, even when the child has no supported
internal format of its own.

## Resource limits

The implementation uses fixed-capacity records:

- maximum FWSC components: `fw::MAX_COMPONENTS` = 32;
- maximum artifact nodes: `artifact::MAX_NODES` = 64;
- maximum nesting depth: `artifact::MAX_NESTING_DEPTH` = 4;
- maximum warnings: `artifact::MAX_WARNINGS` = 16;
- FWSC component CRC streaming buffer: 512 bytes in the existing parser;
- no complete package or component is loaded into RAM by the inspector.

When a graph limit is reached, inspection retains the nodes already produced and
adds a warning. Reads and subrange construction use subtraction-based bounds
checks to avoid offset-plus-length overflow.

## Host tests

Run:

```sh
tests/run_fw_file_tests.sh
tests/run_artifact_tests.sh
```

The artifact suite covers valid and unknown FWSC containers, multipart and
nested containers, corruption, truncation, invalid sizes/ranges, conservative
raw classifications, bounded subrange reads, integer-overflow boundaries and
capacity limits.

## Recognition integration

Task 004B introduced a separate, read-only recognition and evidence engine that
consumes `artifact::Report`; see
[`RECOGNITION_ENGINE.md`](RECOGNITION_ENGINE.md). Artifact inspection remains
independent of recognition, and recognition does not authorise installation.

The production recognition registry currently contains no verified real-family
signatures. No trusted recipe, preflight planner or new installation backend has
been implemented. This artifact module continues to describe structure and
integrity only.