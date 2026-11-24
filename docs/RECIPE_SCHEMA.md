# Trusted installation recipe schema

`src/recipe.h` and `src/recipe.cpp` implement Task 004C's bounded data model and
structural validator for installation recipes.

A recipe describes requirements and permitted operation shapes. A recipe
definition is **not** an executable plan, does not bind itself to an artifact or
device, and does not authorise a backend. This module performs no preflight,
artifact matching, trust verification, flashing, erase, OTA transfer, backup,
restore, post-install action, hardware communication or UI work.

## Authority boundary

The architecture remains:

1. Artifact inspection describes structure and integrity.
2. Recognition describes identity claims and evidence.
3. A trusted recipe may describe narrowly permitted operations and requirements.
4. Task 004D preflight must independently bind a specific recipe, artifact,
   recognition result, device and available backend into a bounded immutable
   plan.
5. A backend may execute only a fully validated plan.

Structural recipe validation proves only that the data is internally
well-formed. It does not prove provenance, trust, compatibility, artifact
matching, device identity, backend availability or safety on physical hardware.

## Public API

```cpp
recipe::Definition definition;
recipe::ValidationReport report;
char error[128];

bool api_ok = recipe::validate(definition, &report,
                               error, sizeof(error));
bool structurally_valid = api_ok && report.structurally_valid;
```

Malformed definitions still return `true` from `validate()` and place bounded
issues in the report. `false` is reserved for an invalid API call such as a null
report destination.

Trust assertions are represented and checked separately:

```cpp
recipe::TrustClaim claim;
recipe::ValidationReport trust_shape;
recipe::validate_trust_claim(claim, &trust_shape,
                             error, sizeof(error));
```

`validate_trust_claim()` checks only the internal shape of the assertion. It
does not authenticate the authority or verification reference, compare the
claim with a recipe, or change a recipe's trust state.

## Schema version and identity

The implemented schema version is `recipe::SCHEMA_VERSION == 1`. Other versions
are rejected by structural validation.

A definition requires:

- stable recipe id;
- positive recipe revision;
- display name;
- provenance kind;
- provenance issuer;
- source reference;
- review reference for built-in or reviewed-local provenance.

Recipe identity and provenance are data, not proof of trust. A filename,
external catalog entry or caller-provided string cannot grant trust.

## Trust model

`TrustClaim` records:

- recipe id and revision being discussed;
- `TRUST_UNTRUSTED`, `TRUST_CLAIMED` or `TRUST_VERIFIED`;
- an external trust basis;
- an authority name;
- a verification reference.

An untrusted assertion is valid only without a trust basis or verifier. Claimed
or externally verified trust requires a non-empty basis, authority and reference.
Task 004C does not check whether those fields are truthful, cryptographically
authenticated, current, authorised by project policy or bound to the supplied
recipe. Those decisions belong to later trusted distribution/resolution work.

No recipe is built into this module and no production recipe is declared
trusted.

## Artifact and recognition requirements

An `ArtifactRequirement` can constrain:

- artifact format, structure and integrity;
- recognition role and minimum evidence level;
- recognition outcome;
- family, variant, version and hardware-target claims;
- bounded artifact size;
- whether recognised identity and unambiguous recognition are required.

A required recognised identity must name a family, require a recognised outcome,
require E2 or stronger evidence, reject ambiguity and reject malformed or failed
integrity states. This is only a declarative requirement. Task 004C does not
evaluate an `artifact::Report` or `recognition::Report` against it.

The model is family-neutral. `recognition::Family` is stored as data and no
family receives a code branch or special behavior.

## Component requirements

A `ComponentRequirement` references one artifact requirement and may constrain:

- component name and numeric type;
- artifact format and integrity;
- recognition role;
- size range;
- minimum and maximum occurrence count.

At least one meaningful component selector is required. Component names and
types are declarative predicates only; type 100 and `ota.bin` receive no implied
role, destination or safety status.

## Hardware compatibility requirements

Hardware constraints use generic namespace/key/value records rather than
firmware-specific fields. Each requirement must:

- use an explicit namespace and key;
- use exact or bounded one-of matching;
- name the expected value or alternatives;
- require verified compatibility;
- require E2 or stronger evidence.

Duplicate namespace/key constraints must agree. Missing, unknown or conflicting
hardware constraints fail structural validation. The validator does not probe a
device or establish that any value is correct.

## Address spaces and ranges

Every range names an address space explicitly:

- `ADDRESS_ARTIFACT_BYTES`;
- `ADDRESS_DEVICE_FLASH`;
- `ADDRESS_DEVICE_MEMORY`;
- `ADDRESS_OTA_LOGICAL`.

Ranges require a non-zero length and are checked for 32-bit inclusive-end
overflow. Overlap checks apply only within the same address space.

No range is inferred from an FWSC logical offset. Recipe authors must provide
independently verified physical destinations where an operation requires them.
Task 004D must later verify that a concrete artifact source and device actually
satisfy every range.

## Protected regions

Protected regions require unique ids and physical device address spaces.
Artifact-byte and OTA-logical ranges cannot be protected memory declarations.
Direct-write destinations are rejected when they overlap any declared protected
region.

Structural validation also requires direct-write recipes to declare at least one
protected region. This prevents a write recipe from silently omitting protected
state, but it does not prove that the declarations are complete or correct.
Preflight must later compare them with trusted device/profile policy.

## Ordered operation descriptions

Operations use contiguous zero-based sequence numbers and unique ids. Supported
types are:

- `OPERATION_DIRECT_WRITE`;
- `OPERATION_OTA_TRANSFER`;
- `OPERATION_VERIFY`;
- `OPERATION_POST_INSTALL_REQUIREMENT`.

Unknown operation values fail closed.

### Direct write

A direct-write description requires:

- a valid source artifact requirement;
- a source range in `ADDRESS_ARTIFACT_BYTES`;
- an equal-length destination in `ADDRESS_DEVICE_FLASH` or
  `ADDRESS_DEVICE_MEMORY`;
- no transport adapter id;
- no overlap with protected regions.

This describes a possible operation shape only. There is no direct-write backend
in Task 004C.

### OTA transfer

An OTA description requires an explicit reusable adapter id and an
`ADDRESS_OTA_LOGICAL` destination. The schema does not define any real OTA
protocol, framing, destination semantics or implementation.

### Verification

A verification stage must reference an earlier direct-write or OTA stage and
name a known method. Modifying stages marked `verification_required` must have a
later verification stage.

The available method enum describes requirements such as readback comparison,
declared integrity, trusted hash or backend attestation. Task 004C implements
none of those mechanisms.

### Post-install requirement

A post-install requirement must reference an earlier modifying stage and name a
reusable adapter and textual requirement. It is not an executable action and no
post-install adapter is implemented here.

## Backup and recovery requirements

Every recipe containing a modifying stage needs explicit backup and recovery
policies.

A required backup must specify:

- full-device or affected-region scope;
- a versioned manifest;
- integrity checking;
- same-device binding.

A required recovery path must name a recovery profile and require a
prevalidated restore path. An explicit not-required policy needs a documented
exemption reason.

These fields are requirements only. Task 004C does not create a backup manifest,
capture data, validate a restore path or perform recovery. Tasks 004E and 004G
remain future work.

## Validation issues

The validator reports bounded issues for:

- unsupported schema versions;
- missing identity or provenance;
- fixed-capacity overflow;
- missing, invalid, duplicate or conflicting requirements;
- ambiguous hardware constraints;
- invalid and overflowing ranges;
- protected-region overlap;
- unknown operations and invalid ordering;
- omitted backup, recovery or verification requirements;
- malformed trust assertions.

Structural validation is deterministic and performs no I/O.

## Resource limits

All storage is embedded in fixed-capacity structures:

- artifact requirements: 8;
- component requirements: 16;
- hardware requirements: 8;
- protected regions: 12;
- operations: 16;
- validation issues: 24.

The module allocates no heap memory and does not assume PSRAM. From the declared
fields, a maximum `Definition` is expected to occupy approximately **7 KiB**, a
`ValidationReport` approximately **2.8 KiB**, and a `TrustClaim` approximately
**200 bytes**. Exact `sizeof` values depend on compiler padding and should be
recorded during external verification.

Validation is bounded by fixed linear and pairwise comparisons over these small
capacities. No firmware data is loaded or hashed.

## Synthetic tests

The host suite uses only synthetic `TEST_*` identities, generic ranges and
generic adapter/profile names. It contains no real firmware layout, signature,
protocol or trusted production recipe.

Run externally from the repository root:

```sh
CXX=/usr/bin/clang++ sh tests/run_recipe_tests.sh
```

## Task 004D boundary

Task 004D has not started. It must independently:

- choose an externally trusted recipe under project trust policy;
- bind its requirements to a specific artifact and recognition report;
- bind hardware constraints and protected regions to a specific device/profile;
- verify source and destination bounds against real inputs;
- verify backend/adapter availability;
- resolve backup, recovery, verification and post-install prerequisites;
- produce a bounded immutable plan or fail closed.

Task 004D must not treat `ValidationReport::structurally_valid`, a `TrustClaim`,
recognition confidence or recipe existence as sufficient execution authority.