# Architecture decisions

This document records durable architecture and safety decisions for FM-1
Flasher Extended. These decisions govern future tasks unless the user explicitly
approves a revision. They describe authority boundaries and constraints; they do
not imply that planned capabilities are already implemented.

## AD-001 — Universal first

**Status:** Accepted

**Decision:** FM-1 Flasher Extended is a general-purpose, extensible FM-1
firmware inspection, installation, backup, restoration and recovery platform.
No developer, firmware family or release receives preferential architecture.
JIANT was an example that exposed limitations of the original flasher; it is not
a special roadmap objective.

**Rationale:** Firmware families can share identifiers while differing in
containers, layouts, protocols and post-install requirements. Family-specific
control flow would make the platform brittle and would encourage unverified
assumptions to spread into safety-critical operations.

**Implications:** Prefer general artifact capabilities, evidence-backed firmware
profiles, trusted recipes and reusable adapters. Family-specific data is
appropriate only when supported by verified evidence and represented through a
general extension point.

**Prohibited shortcuts:**

- Adding developer- or family-specific branches where a profile, recipe or
  reusable adapter is appropriate.
- Treating JIANT, or any other family, as the product's privileged target.
- Generalising one release's identifiers, layout or protocol to other firmware.

## AD-002 — Layered authority

**Status:** Accepted

**Decision:** Authority is separated into these layers:

1. Artifact inspection describes structure and integrity.
2. Recognition describes identity claims, evidence, ambiguity and confidence.
3. Trusted recipe resolution defines permitted operations.
4. Preflight independently validates all prerequisites and produces a bounded,
   immutable plan.
5. Backends execute only fully validated plans.
6. Verification and recovery check outcomes.

Recognition alone never grants installation authority.

**Rationale:** Describing bytes, identifying firmware and authorising writes are
different trust decisions. Combining them allows weak evidence or parser output
to become unintended write authority.

**Implications:** Each layer must have a narrow API and must preserve unknown,
ambiguous and failed states. Later layers may reject earlier claims and must
independently validate every prerequisite relevant to their authority.

**Prohibited shortcuts:**

- Turning a recognition status, family match or role claim into permission to
  install.
- Allowing backends to infer missing destinations, prerequisites or policy.
- Executing a mutable, partial or unvalidated plan.
- Collapsing inspection, recognition, recipe resolution and execution into one
  firmware-specific workflow.

## AD-003 — Evidence, uncertainty and claims

**Status:** Accepted

**Decision:** Do not invent firmware signatures, flash layouts, hashes, target
compatibility, authentication or protocol behavior. Weak hints, filenames,
package sizes, generic component labels and unverified claims cannot establish a
trusted identity. Unknown and ambiguous are legitimate outcomes.

The production recognition registry currently contains no verified real-family
signatures. This is deliberate uncertainty, not completed compatibility.

**Rationale:** Plausible-looking metadata is not proof. Incorrect certainty can
select the wrong recipe, target or write operation and damage a device.

**Implications:** Evidence must retain provenance and quality. Real-family rules
require reviewed, reproducible evidence and negative/shared-marker testing.
Versions and hardware targets remain unknown unless independently established.

**Prohibited shortcuts:**

- Fabricating signatures, hashes, versions, layouts or compatibility claims.
- Treating `FM-1`, `flash.bin`, `ota.bin`, component type 100, a matching file
  size, a filename or a catalog label as trusted family identity.
- Counting repeated weak hints as equivalent to stronger independent evidence.
- Describing the empty production registry as broad firmware support.

## AD-004 — Extensibility through profiles, recipes and adapters

**Status:** Accepted

**Decision:** Use reusable firmware profiles, trusted recipes and installation
backends. Potential future capabilities include direct SPI, USB-MIDI OTA,
firmware-specific post-install actions and same-device restoration. These are
architectural extension points, not claims of current implementation.

A new firmware should normally require verified recognition evidence and a
trusted recipe. Add a reusable adapter only when genuinely necessary for a
distinct transport, encoding or post-install operation.

**Rationale:** Data-driven extension keeps policy reviewable and prevents every
new firmware from creating a parallel flasher.

**Implications:** Profiles describe verified facts; recipes grant narrow
authority; adapters implement reusable mechanisms. Backend availability and
recipe trust must be explicit and independently testable.

**Prohibited shortcuts:**

- Adding a one-off end-to-end installer as the default way to support a family.
- Embedding destination maps or write policy in recognition rules.
- Claiming direct SPI, OTA, post-install or restoration support before its
  backend and safety validation exist.

## AD-005 — Device safety and protected state

**Status:** Accepted

**Decision:** Fail closed on unknown, missing or conflicting prerequisites.
Preserve verified device-specific and protected regions, including bootloaders,
calibration, keys, settings and Bluetooth configuration when applicable.

Package logical offsets are never physical flash destinations. FWSC component
type 100 is not automatically a directly flashable image or a safe OTA loader.
One firmware's memory map must not be generalised to another.

**Rationale:** Device-specific state may be irreplaceable, and package metadata
does not generically define a device write plan.

**Implications:** Recipes and preflight must explicitly define and validate
source ranges, destinations, protected ranges, device identity, prerequisites,
erase behavior and post-write verification. Unknown semantics block authority.

**Prohibited shortcuts:**

- Converting UFW logical offsets into flash addresses.
- Flashing a component because its name or numeric type looks familiar.
- Reusing a memory map across families without verified compatibility evidence.
- Overwriting protected or device-specific state because it is absent from a
  package.

## AD-006 — Restore first

**Status:** Accepted

**Decision:** Prioritise versioned, integrity-checked backups and verified
same-device restoration before experimental new live installation paths. A raw
1 MiB file is not automatically a verified device backup. Do not claim recovery
capability without implementation and validation.

**Rationale:** A safe restoration path limits the consequences of experimental
installation and provides evidence that captured device state can be used
correctly.

**Implications:** Backup manifests must bind content, device provenance,
protected-region policy, integrity information and format version. Restore must
validate same-device constraints and simulate plans before live use.

**Prohibited shortcuts:**

- Calling every one-MiB raw image a backup.
- Enabling experimental live installation before its required restoration path
  is validated.
- Claiming that a backup is restorable merely because it can be read or hashed.

## AD-007 — Initial hardware and bounded resources

**Status:** Accepted

**Decision:** M5Stack Cardputer ADV is the initial hardware target. Cardputer
Zero and other hardware may be considered later. Do not assume PSRAM. Designs
must use bounded memory and be streaming-friendly.

**Rationale:** The ESP32-S3 target has finite RAM and flash, and inspection of
firmware-sized artifacts must not require loading entire images into memory.

**Implications:** Use fixed-capacity reports, registries and plans; bounded
buffers; checked offsets; and streaming integrity operations. New hardware
support must be an explicit approved task.

**Prohibited shortcuts:**

- Unbounded collections or input-sized heap growth in core safety layers.
- Whole-image buffering where a bounded streaming design is practical.
- Assuming PSRAM or silently changing the target to accommodate an oversized
  design.

## AD-008 — Verification and honest reporting

**Status:** Accepted

**Decision:** Each bounded task requires appropriate host tests, regression
checks, Cardputer ADV compilation where applicable, and explicit reporting.
Compilation does not prove physical hardware behavior.

The user runs tests and builds locally in macOS Terminal because the integrated
Codex command runner has repeatedly stalled, even on trivial commands. Do not
run builds or tests in Codex unless explicitly requested. Never claim an
unexecuted test or build passed.

**Rationale:** Verification must be observable and reproducible. Separating
compile/test evidence from physical-device validation prevents overstated safety
claims.

**Implications:** Reports must state who ran verification, the exact commands,
the observed results and any untested hardware assumptions. Hardware behavior
requires explicit physical validation.

**Prohibited shortcuts:**

- Reporting expected results as observed results.
- Treating a successful host test or PlatformIO build as physical-device proof.
- Repeatedly invoking a known-stalled command runner without explicit approval.

## AD-009 — Bounded change control

**Status:** Accepted

**Decision:** Work on one explicitly approved bounded task at a time. Do not
implement later roadmap tasks automatically. Preserve existing workflows unless
the approved task authorises changes. Do not commit, push, change branches,
rewrite unrelated files or erase existing uncommitted work without explicit
approval.

**Rationale:** Small reviewable changes reduce accidental scope expansion and
protect work already present in the repository.

**Implications:** Stop at each task boundary and await review. Report discovered
defects or architecture conflicts instead of silently expanding scope.

**Prohibited shortcuts:**

- Beginning the next roadmap task because its dependency was completed.
- Opportunistic refactoring outside the approved scope.
- Reverting or overwriting unrelated or uncommitted changes.
- Committing, pushing or switching branches without explicit instruction.

## AD-010 — Trust, provenance and distribution

**Status:** Accepted

**Decision:** Trusted recipes and external firmware sources require provenance,
validation and safe authority boundaries. A caller-supplied recognition rule is
not automatically trustworthy. Future Hub transport security and trusted
distribution must be addressed before sensitive live workflows rely on them.

**Rationale:** Extensible data structures accept claims; they do not establish
the trustworthiness of the party supplying those claims. Download integrity is
also distinct from source authenticity and recipe authority.

**Implications:** Future trusted registries and recipes need reviewed provenance,
versioning, integrity protection and an explicit trust policy. Transport,
catalog metadata, artifact hashes and recipe authority must not be conflated.

**Prohibited shortcuts:**

- Treating any injected registry rule as production-trusted evidence.
- Treating an unauthenticated catalog label or download source as recipe
  authority.
- Assuming a matching checksum proves trusted authorship.
- Allowing sensitive live workflows to depend on unresolved Hub transport or
  distribution trust.

## Relationship to subsystem documentation

These decisions govern the more detailed implemented behavior documented in:

- [`FWSC_INSPECTOR.md`](FWSC_INSPECTOR.md)
- [`ARTIFACT_MODEL.md`](ARTIFACT_MODEL.md)
- [`RECOGNITION_ENGINE.md`](RECOGNITION_ENGINE.md)

If a future task discovers a conflict, report it and seek explicit approval to
revise the relevant decision or subsystem documentation. Do not silently weaken
an authority or safety boundary.

<!-- FM1-GOVERNANCE-2026-11 -->

## Product-scope governance clarification

**Extensibility is not unrestricted hardware support.**

FM-1 Flasher Extended primarily serves the M-VAVE FM-1. Reusable artifact, recognition, recipe, preflight, flashing and recovery components exist to support approved firmware ecosystems safely.

A new physical device, microcontroller family, flashing protocol or device-specific backend requires explicit project approval before implementation or inclusion in the roadmap.

JIANT is only an example of unsupported firmware, not a dedicated architectural target.

Unknown firmware and unsupported hardware must fail closed. No flashing or recovery operation should be offered without verified compatibility and a trusted procedure.

This section is a governance clarification. It does not replace or renumber existing architecture decisions.
