# Firmware recognition and evidence engine

`src/recognition.h` and `src/recognition.cpp` implement Task 004B's bounded,
read-only recognition layer. The engine consumes an immutable
`artifact::Report`; it does not reopen or reparse firmware bytes and does not
duplicate the Task 004A FWSC parser.

Recognition produces claims and evidence. It does **not** grant installation
authority. The module contains no write operation, transport, device probe,
flash destination, compatibility enforcement, recipe, preflight executor or
installation-eligibility flag.

## Layering

The intended architecture is:

1. **Artifact inspection (Task 004A)** says what the bytes structurally contain.
2. **Recognition (Task 004B)** says what firmware those bytes may represent and
   records why.
3. **Recipes (Task 004C, not implemented here)** may later grant narrowly
   scoped authority after validating a recognised artifact and a target.
4. Backends may execute only complete, validated plans.

Recognition cannot skip or collapse these layers.

## Public API

```cpp
recognition::Hints hints;
hints.filename = "downloaded-file.fwsc";  // optional E0 input

recognition::Report result;
char error[128];
bool ok = recognition::recognise(artifact_report, hints,
                                 &result, error, sizeof(error));
```

The overload above uses `recognition::production_registry()`. A second overload
accepts a caller-supplied `recognition::Registry`; this supports deterministic
host tests and future trusted local registries without changing the matching
engine.

`recognition::Report` contains independent:

- status and confidence;
- selected identity, when selection is justified;
- competing candidates;
- supporting evidence;
- conflicts;
- warnings;
- artifact/component role claims.

`Identity::known == false` is the explicit unknown state. Empty variant,
version and hardware-target strings also mean unknown; values are never
invented from package size or a generic model string.

## Evidence levels

| Level | Meaning | Current implementation |
|---|---|---|
| E0 | Filename, catalog label or user description | Implemented as weak, optional hints; never sufficient to select a family |
| E1 | Valid format, structure, component inventory and verified declared CRCs | Implemented from `artifact::Report`; describes structure and roles but does not identify a family |
| E2 | Verified internal firmware-specific identity/component markers | Implemented by registry rules; a rule must contain an identity or component marker |
| E3 | Exact trusted artifact hash | Represented by the API, but rules are rejected because ordinary recognition has no whole-image hash verifier or trusted local hash registry yet |
| E4 | Authenticated metadata | Represented by the API, but rules are rejected because no metadata authentication verifier exists yet |

Confidence is determined by the highest-quality matched evidence, not by adding
many weak hints. E0 remains weak even if filename, catalog label and description
all repeat the same claim. E1 remains structural and cannot select a family.
E2 produces limited recognition. E3 would produce strong recognition and E4
authenticated recognition only after their required verifiers are implemented.

## Registry structure

A `Rule` declares:

- family, optional variant, version and hardware target claims;
- optional role claim;
- evidence level;
- required artifact format;
- an exact/prefix/contains package identity predicate;
- optional weak-hint predicates;
- up to four component name/type predicates.

The matcher is data-driven; adding a family does not require a new branch in the
engine. Stable `Family` values currently accommodate:

- Official M-VAVE;
- Felucca;
- JIANT;
- Skiff;
- SLOOP;
- Baud Girl FM-1 + VA;
- SMK-37 / Snoop37;
- other derivatives;
- unknown firmware.

These enum values are capacity for claims, not proof that signatures exist.
The production registry is intentionally empty because this repository does not
currently contain a reviewed, trusted registry of real family-specific internal
markers or artifact hashes. Therefore **no real firmware family is currently
recognisable by production rules**. Tests inject conspicuously synthetic
`TEST_*` markers; those markers do not enter the production registry.

Before adding a production E2 rule, document where every marker came from, why
it is firmware-specific, whether another family shares it, and which exact
artifact region Task 004A verifies. Generic identifiers such as `FM-1`, package
size, `flash.bin`, `ota.bin`, component type 100, filenames and Hub labels are
not sufficient family signatures.

## Outcomes

The model defines distinct outcomes:

- `STATUS_RECOGNISED_STRONG`;
- `STATUS_RECOGNISED_LIMITED`;
- `STATUS_AMBIGUOUS`;
- `STATUS_UNKNOWN`;
- `STATUS_CORRUPTED`;
- `STATUS_MALFORMED`;
- `STATUS_UNSUPPORTED`;
- `STATUS_INCOMPATIBLE`.

The current engine emits recognised-limited for a unique E2 result, ambiguous
for conflicting top-quality candidates, unknown for insufficient evidence,
corrupted for failed integrity, and malformed for structural failure. Strong
recognition is reserved for future verified E3/E4 support. Unsupported and
incompatible are represented but are not currently emitted because Task 004B
has no evidence-backed rules that establish either condition.

No outcome means “supported for installation.”

## Ambiguity and conflicts

The engine does not choose the first matching rule. It retains all bounded
candidates. Among candidates at the highest evidence level it compares family,
variant, version and hardware target independently. Disagreement produces an
explicit conflict record and `STATUS_AMBIGUOUS`; no selected identity is
published.

Lower-quality candidates remain visible but cannot overrule a higher-quality
candidate. Multiple weak hints cannot outvote one verified internal marker.

If the outer FWSC identity is readable but Task 004A reports malformed structure
or failed CRC integrity, damage remains the primary outcome and recognition does
not publish a selected identity.

## Artifact roles

Roles are evidence-bearing claims separate from firmware identity:

- a valid FWSC root receives the structural role `ROLE_FIRMWARE_PACKAGE`;
- a one-MiB raw artifact receives an ambiguous `ROLE_FULL_FLASH_IMAGE` shape,
  not `ROLE_DEVICE_BACKUP`;
- unrecognised package children receive `ROLE_UNKNOWN_COMPONENT`;
- `ota.bin` or component type 100 produces an explicit warning rather than an
  automatic OTA-loader or application-image claim;
- more specific roles require a justified registry rule.

Package logical offsets are never converted into flash destinations.

## Why valid structure does not establish family

For example, a package may have:

- a valid woven FWSC container;
- a valid component table;
- a `flash.bin` component;
- matching header, table and component CRC16 values;
- the outer identity `MYSTERY_001`.

Task 004A proves that this is an intact FWSC package. It does not prove whether
the firmware is Official M-VAVE, Felucca, JIANT, Skiff, SLOOP or another
derivative. With no verified family-specific marker, Task 004B reports an
unknown family, structural confidence, and an unrecognised-valid-package
warning.

Likewise, a filename such as `felucca-latest.fwsc` creates only E0 evidence and
cannot select Felucca as the family.

## Resource limits

All report and registry storage is fixed-capacity and embedded directly in the
public structures:

- registry entries: 24;
- component predicates per rule: 4;
- candidates: 8;
- evidence records: 24;
- conflict records: 8;
- warnings: 8;
- role claims: 16.

The engine allocates no heap memory, loads no firmware bytes, performs no image
hashing and has no recursive traversal. It makes bounded linear passes over the
maximum 64 Task 004A nodes and the fixed registry. Capacity exhaustion preserves
existing records and adds a warning where warning capacity remains.

From the declared fields, expected storage is approximately **10.4 KiB** for a
maximum `Registry` and **6.1 KiB** for a maximum `Report` (about **16.5 KiB** if
both are live together). Exact `sizeof` values vary slightly with compiler
padding and should be recorded during external target verification. The design
keeps the capacities deterministic. Registry rules are caller-owned fixed
values; the production registry is a fixed, empty registry and performs no heap
allocation.

## Adding a family safely

1. Obtain a legally usable artifact from a documented source.
2. Inspect it through Task 004A without adding parser shortcuts.
3. Identify markers internal to the verified artifact, not only a filename or
   catalog label.
4. Compare those markers across multiple families and versions to detect shared
   identifiers.
5. Record provenance and review evidence quality.
6. Add a data rule and deterministic positive, negative, shared-marker and
   conflict tests.
7. Keep version and hardware target empty unless independently established.
8. If using a hash, first implement bounded streaming hashing and a trusted
   local hash registry; only then enable E3.
9. If using signed metadata, first implement actual signature/authenticity
   verification; only then enable E4.

## Relationship to Task 004C

Task 004C should consume recognition reports as untrusted descriptive input and
match them against explicit installation recipes. A recipe must independently
validate all required artifact nodes, roles, target constraints, destinations
and preconditions. It must reject unknown or ambiguous prerequisites and must
not treat `STATUS_RECOGNISED_*` as authority by itself.

Task 004B does not implement any recipe, preflight action, compatibility
enforcement or backend call.

## Host tests

Run externally from the repository root:

```sh
CXX=/usr/bin/clang++ sh tests/run_recognition_tests.sh
```

The suite covers the 15 requested cases. Its family markers are explicitly
synthetic and test-only.