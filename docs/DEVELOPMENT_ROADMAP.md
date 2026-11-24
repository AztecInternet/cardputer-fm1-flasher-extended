# Development roadmap

This roadmap distinguishes implemented and externally verified work from future
plans, blocked work and research questions. A roadmap entry is not permission to
start it. Dependency order or scope may change only through explicit user
approval.

Architecture and safety requirements are authoritative in
[`ARCHITECTURE_DECISIONS.md`](ARCHITECTURE_DECISIONS.md).

## Status definitions

- **COMPLETED / VERIFIED:** Implementation or research is complete and the
  stated verification evidence was observed.
- **PLANNED:** Approved architecture direction, but implementation has not
  started unless separately stated.
- **BLOCKED:** Work must not proceed until named dependencies or safety gates are
  satisfied.
- **RESEARCH REQUIRED:** Evidence is insufficient for implementation or a
  trustworthy production claim.

## Current sequence

| Task | Status | Scope and verified state | Dependency / gate |
|---|---|---|---|
| Task 002 — FWSC read-only inspector | **COMPLETED / VERIFIED** | Streaming, bounded FWSC/UFW component inspection was previously verified. It preserves unknown components and does not enable multipart writes. | Foundation for content-first artifact inspection. |
| Task 003 — Protocol/package research | **COMPLETED / VERIFIED (research only)** | Research completed. Generic multipart direct flashing was a **NO-GO** because component destinations and semantics were not generically established. Unverified JIANT Bluetooth repair was also a **NO-GO**. No live capability is implied. | Findings constrain later recipes and adapters. |
| Task 004A — Universal artifact model | **COMPLETED / VERIFIED** | Content-first, read-only artifact graph implemented. External verification: artifact host tests **15/15**, FWSC regression tests **11/11**, Cardputer ADV build verified. | Required by recognition and all later policy layers. |
| Task 004B — Recognition/evidence engine | **COMPLETED / VERIFIED** | Bounded read-only recognition, evidence, ambiguity, conflict and role reporting implemented. External verification on **2026-11-23**: recognition **15/15**, artifact **15/15**, FWSC **11/11**, Cardputer ADV build **SUCCESS**, `git diff --check` passed. Production registry intentionally has no trusted real-family signatures. No physical hardware validation is claimed. | Required before trusted recipe resolution. |
| Task 004B-DOC — Architecture and governance | **COMPLETED / VERIFIED (documentation)** | Durable architecture decisions, roadmap and agent instructions were created and accepted. No implementation capability, source inspection result or test result is implied by this documentation status. | Governance baseline for subsequent bounded tasks. |
| Task 004C — Trusted recipe schema | **PLANNED** | Define bounded, versioned, provenance-aware recipe data that grants narrowly scoped operation authority without performing preflight or writes. | Requires approved 004B-DOC and must preserve the inspection/recognition/authority boundary. |
| Task 004D — Immutable preflight planner | **PLANNED** | Independently validate artifact, recipe, target and protection prerequisites and produce a bounded immutable execution plan. | Depends on 004C. No backend execution in this task. |
| Task 004D-UI — Early Read-Only Cardputer Demonstration | **PLANNED** | Provide an early, read-only Cardputer ADV interface to existing artifact inspection and recognition: select firmware files from SD storage and display format, structure, components, integrity, recognition outcome and ambiguity, clearly distinguishing unknown from recognised firmware. It adds no installation authority and no flashing, backup writing, restore execution or OTA operation. | Separately approved milestone after 004D and before 004E. Design mockups require user approval before implementation. Existing live flashing workflows must remain unchanged. Actual Cardputer ADV demonstration and user feedback are the acceptance goal. |
| Task 004E — Versioned backup manifest | **PLANNED** | Define versioned, integrity-checked backup metadata with device provenance and protected-region policy. | Depends on approved safety requirements; required before live experimental paths. |
| Task 004F — Mock direct-write backend | **PLANNED** | Execute validated plans against a deterministic mock/simulator only, with range, ordering, failure and verification tests. | Depends on 004D. Must not communicate with hardware. |
| Task 004G — Same-device restore planner and simulator | **PLANNED** | Validate backup manifests and simulate bounded same-device restoration, including protected state and failure recovery. | Depends on 004D, 004E and appropriate mock support. Required safety gate for later live work. |
| Task 004H — OTA protocol simulation | **PLANNED / RESEARCH REQUIRED** | Model OTA framing, state transitions and failures without live device communication. Protocol claims require independently verified evidence. | Depends on trusted recipes/plans and protocol research. Simulation does not prove device behavior. |
| Task 004I — Cardputer UI integration | **PLANNED** | Present inspection, evidence, ambiguity, recipe and preflight results without bypassing authority boundaries. | Depends on stable read-only and planning APIs. No implicit install decisions. |
| Task 004J — Controlled live backend integration | **BLOCKED** | Integrate narrowly scoped live execution only after plans, backup manifests, same-device restoration, backend behavior and safety gates are validated. | Blocked on 004C–004G at minimum, plus explicit user approval and physical-hardware validation strategy. |
| Task 004K — Cross-family compatibility validation and extensibility | **PLANNED / RESEARCH REQUIRED** | Validate that profiles, recipes and adapters extend across firmware families without preferential architecture. This is explicitly **not JIANT-specific**. | Requires genuine cross-family evidence, mature safety layers and explicit approval. |

### Task 004D-UI boundary and acceptance

Task 004D-UI is a separately approved visual demonstration milestone, not part
of Task 004D implementation and not a substitute for the later Task 004I full UI
integration. Its implementation has not started.

The bounded demonstration may:

- browse or select firmware files from SD storage;
- present existing artifact format, structure, component inventory and integrity
  results;
- present existing recognition outcome, evidence limits and ambiguity where
  available;
- clearly distinguish unknown firmware from recognised firmware.

It must not add or alter flashing, backup writing, restore execution, OTA,
installation authority or existing live flashing workflows. Design mockups must
be reviewed and approved by the user before UI implementation. When photographs
of the existing FM1-Flasher interface are provided, use them as the visual
baseline, preserve familiar navigation, and fit the real Cardputer ADV display
and controls. Acceptance requires an actual hardware demonstration and user
feedback; a mockup, host rendering or successful compilation alone is
insufficient.

## Required recognition-evidence milestone

### Task 004R — Genuine firmware-family evidence registry research

**Status:** RESEARCH REQUIRED

Gather, review and test genuine firmware-family recognition evidence before the
production registry is populated. This milestone may be scheduled as one or more
bounded subtasks, but it does not automatically block schema-only work in 004C.

Required outputs before a production family rule is accepted include:

- lawful, documented artifact provenance;
- reproducible internal markers or trusted exact hashes;
- evidence that markers are firmware-specific rather than generic container or
  hardware labels;
- comparison across families, variants and versions for shared identifiers;
- positive, negative, ambiguous and conflicting test cases;
- explicit review of version and hardware-target claims;
- a trust decision for the registry source.

The current empty production registry is the correct state until this evidence
exists. Synthetic test markers are not production evidence.

## Dependency and safety order

The expected authority path is:

```text
002 FWSC inspection
  -> 004A artifact model
  -> 004B recognition/evidence
  -> 004C trusted recipe schema
  -> 004D immutable preflight plan
  -> 004F mock execution
```

Backup and restoration safety develops alongside that path:

```text
004D preflight + 004E backup manifest
  -> 004G same-device restore planner/simulator
  -> safety gate for 004J controlled live integration
```

OTA simulation, UI integration, recognition-evidence research and cross-family
validation must preserve these authority boundaries. A later task may refine the
dependency graph only with explicit user approval.

## Capabilities not yet established

Unless a later verified entry says otherwise, the roadmap does not claim:

- trusted production recognition of any real firmware family;
- generic multipart direct flashing;
- verified JIANT Bluetooth repair;
- a trusted installation recipe implementation;
- immutable preflight planning;
- versioned restorable backups;
- same-device restoration;
- OTA protocol correctness on physical hardware;
- safe direct SPI or live backend support;
- cross-family compatibility;
- Cardputer Zero support.

## Change control

Work stops after each approved bounded task. Completion of one dependency does
not authorise the next task. Update this roadmap only to record observed results,
approved scope changes or explicitly approved revisions; never convert plans
into completed capabilities based on intent alone.

<!-- FM1-GOVERNANCE-2026-11 -->

## Product boundaries and UI validation

The M-VAVE FM-1 is the primary hardware target. The firmware-management architecture may accommodate multiple FM-1 firmware families, but new physical devices require an explicit project decision.

Do not introduce speculative support for arbitrary ESP32, Arduino, STM32, RP2040 or other microcontroller-based hardware. Architectural reuse is not permission to expand product scope.

UI-02A implementation includes Barlow typography, corrected glyph orientation and Inspector-local one-handed punctuation navigation. Final completion requires passing host tests, a successful Cardputer ADV build and physical validation of the latest implementation.

Future UI milestones, including UI-02B, must preserve one-handed navigation where practical, normal text-entry behaviour, bounded rendering and physical hardware validation.

Maintain evidence-based recognition, trusted recipes, preflight checks and fail-closed behaviour for unknown firmware and unsupported devices.
