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
- **IMPLEMENTED / VALIDATION PENDING:** The bounded code change is present, but
  required external tests, build or physical hardware checks are still unobserved.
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
| Task 003 — Protocol/package research | **COMPLETED / VERIFIED (research only)** | Research completed. Generic multipart **host-directed direct flashing** was a **NO-GO** because component destinations and semantics were not generically established. A proposed host-directed JIANT Bluetooth repair was also an unverified **NO-GO**. The later AD-011 request-driven OTA milestone does not override those direct-write findings: its tested JIANT package applied factory patches through device-requested logical package bytes without a host destination map or dedicated JIANT repair recipe. | Findings constrain later recipes and adapters while remaining compatible with the separate AD-011 path. |
| Task 004A — Universal artifact model | **COMPLETED / VERIFIED** | Content-first, read-only artifact graph implemented. External verification: artifact host tests **15/15**, FWSC regression tests **11/11**, Cardputer ADV build verified. | Required by recognition and all later policy layers. |
| Task 004B — Recognition/evidence engine | **COMPLETED / VERIFIED** | Bounded read-only recognition, evidence, ambiguity, conflict and role reporting implemented. External verification on **2026-11-23**: recognition **15/15**, artifact **15/15**, FWSC **11/11**, Cardputer ADV build **SUCCESS**, `git diff --check` passed. Production registry intentionally has no trusted real-family signatures. No physical hardware validation is claimed. | Required before trusted recipe resolution. |
| Task 004B-DOC — Architecture and governance | **COMPLETED / VERIFIED (documentation)** | Durable architecture decisions, roadmap and agent instructions were created and accepted. No implementation capability, source inspection result or test result is implied by this documentation status. | Governance baseline for subsequent bounded tasks. |
| Task 004C — Trusted recipe schema | **HOST DEVELOPMENT MODULE RETAINED** | A bounded schema and host regression tests remain available for future host-directed work, but the module is excluded from the production Cardputer build and grants no authority to the active AD-011 installer. | Any future production integration requires a separately approved bounded task and must preserve the inspection/recognition/authority boundary. |
| Task 004D — Immutable preflight planner | **HOST DEVELOPMENT MODULE RETAINED** | The general planner and host regression tests remain available for future host-directed work, but it is not the active `fm1_ota_preflight` implementation and is excluded from the production Cardputer build. | Any future production integration depends on an approved trusted-recipe path. No executor is implied. |
| Task 004D-UI — Early Read-Only Cardputer Demonstration | **PLANNED** | Provide an early, read-only Cardputer ADV interface to existing artifact inspection and recognition: select firmware files from SD storage and display format, structure, components, integrity, recognition outcome and ambiguity, clearly distinguishing unknown from recognised firmware. It adds no installation authority and no flashing, backup writing, restore execution or OTA operation. | Separately approved milestone after 004D and before 004E. Design mockups require user approval before implementation. Existing live flashing workflows must remain unchanged. Actual Cardputer ADV demonstration and user feedback are the acceptance goal. |
| Task 004E — Versioned backup manifest | **PLANNED** | Define versioned, integrity-checked backup metadata with device provenance and protected-region policy. | Depends on approved safety requirements; required before live experimental paths. |
| Task 004F — Mock direct-write backend | **PLANNED** | Execute validated plans against a deterministic mock/simulator only, with range, ordering, failure and verification tests. | Depends on 004D. Must not communicate with hardware. |
| Task 004G — Same-device restore planner and simulator | **PLANNED** | Validate backup manifests and simulate bounded same-device restoration, including protected state and failure recovery. | Depends on 004D, 004E and appropriate mock support. Required safety gate for later live work. |
| Task 004H — OTA protocol simulation | **PLANNED / RESEARCH REQUIRED** | Model OTA framing, state transitions and failures without live device communication. Protocol claims require independently verified evidence. | Depends on trusted recipes/plans and protocol research. Simulation does not prove device behavior. |
| Task 004I — Cardputer UI integration | **PLANNED** | Present inspection, evidence, ambiguity, recipe and preflight results without bypassing authority boundaries. | Depends on stable read-only and planning APIs. No implicit install decisions. |
| Task 004J — Controlled live backend integration | **BLOCKED** | Integrate narrowly scoped live execution only after plans, backup manifests, same-device restoration, backend behavior and safety gates are validated. | Blocked on 004C–004G at minimum, plus explicit user approval and physical-hardware validation strategy. |
| Task 004K — Cross-family compatibility validation and extensibility | **PLANNED / RESEARCH REQUIRED** | Validate that profiles, recipes and adapters extend across firmware families without preferential architecture. This is explicitly **not JIANT-specific**. | Requires genuine cross-family evidence, mature safety layers and explicit approval. |
| Task 4.12A — Reference-compatible FWSC package handling and physical OTA milestone | **COMPLETED / VERIFIED (bounded development milestone)** | Generic bounded multipart FWSC preparation, opaque logical-component serving, request-driven transport, automatic USB rediscovery and post-reconnect target validation are implemented for the accepted M-VAVE/Adafruit package/protocol classes. The Cardputer ADV build enables the physical path while native builds remain hardware-disabled. User-reported physical testing completed installation and final verification for Shrub, JIANT and ChoralRoot; JIANT factory patches worked. JamesOS installed after a manual restart, but its automatic restart/reconnection and final automatic verification remain unresolved. | This verifies the bounded AD-011 mechanism on the tested packages, not a production release, broad firmware-family recognition, all hardware variants, power-loss recovery, stock restoration, or host-directed multipart flashing. |
| UI-02B-B — Home redesign and shared visual foundations | **IMPLEMENTED / VALIDATION PENDING** | 2 × 2 Barlow Home menu, bounded directional navigation, unchanged action mapping, and minimal reusable presentation helpers implemented on **2026-11-24**. Tests, Cardputer ADV build and physical hardware validation have not yet been run. | External host tests/build and physical display/input validation are required before verified completion. |
| UI-02B-C — Contextual help viewer and Home integration | **IMPLEMENTED / VALIDATION PENDING** | Bounded static Home topics, measured Barlow wrapping, whole-line scrolling, local `I` open/close behavior and exact Home selection restoration implemented on **2026-11-24**. No operational callbacks or firmware behavior were added. | External help/Home/Inspector host tests, Cardputer ADV build and physical display/input validation are required. Expansion beyond Home is tracked by separately approved UI tasks. |
| UI-02B-D — Advanced menu redesign and contextual help | **IMPLEMENTED / VALIDATION PENDING** | Four-row scrolling Barlow Advanced menu, bounded no-wrap navigation, preserved operation mapping/shortcuts, approved `I` help reassignment and nine static help topics implemented on **2026-11-24**. Operational screens and firmware behavior were not redesigned. | External Advanced/help/Home/Inspector host tests, Cardputer ADV build and physical display/input validation are required. |
| UI-02B-E — Wi-Fi Firmware Hub readability improvements | **IMPLEMENTED / VALIDATION PENDING** | Existing 3 × 2 category artwork retained with smaller previews and Barlow labels; browser changed to a four-row full-width Barlow list; details use smaller artwork, compact metadata and measured bounded description scrolling. Hub-local `I` help, `S` search and the repaired category `W` Wi-Fi action were implemented on **2026-11-24**. Catalog, network, download, SD-write and flashing behavior were not changed. | External Hub/help/Home/Advanced/Inspector host tests, Cardputer ADV build and physical Hub display/input validation are required. UI-02B-F remains unstarted. |
| Task 8.3 — Unified Backup and Recovery Interface | **IMPLEMENTED / VALIDATION PENDING** | Advanced Flash Backup, mandatory raw-install backup, rescue backup stages, Guided Rescue and Advanced Bootloader Rescue use one bounded FM-1 NINJA progress/result model. Readability correction `8.3-r2` shortens measured-fit titles and fixed result copy, limits result summaries to four concise rows, and adds pixel-measured wrapping, long-string breaking, vertical scrolling, indicators and contextual Back for complete retained diagnostics. Persistent acknowledgement and connected keepalive remain active. | External focused host tests, Cardputer ADV build/export and physical validation of every presentation state and Details boundary are required. USB Key timing/signalling, loader transport, backup/write algorithms and safety policy were not changed. The inherited explicitly confirmed no-SD rescue path remains unchanged. |
| Task 8.4 — Persistent Operation Logging | **IMPLEMENTED / VALIDATION PENDING** | Development build `8.4-r1` generalizes the retained installation logs into fail-soft operation logs for FWSC installation, raw BIN installation and mandatory backup, standalone flash backup, Guided Rescue and Advanced Bootloader Rescue. Logs retain bounded metadata, available device identity, input and backup filenames, callback diagnostics, verification, cancellation/error, restart, final outcome and elapsed-time records. Existing SD filenames, directory, 20-file retention and viewer architecture are preserved and relabelled `Operation Logs`. Callback capture is memory-only; SD flushes occur only at safe workflow boundaries. | External logger/viewer/UI host tests, Cardputer ADV build/export and physical validation of all five operation paths, long diagnostics, retention, SD/log failures and result wording are required. No backup, writer, USB, protected-range, device-identity or installation-authority algorithm was changed. |
| Task 8.5 — Firmware Inspector Modernisation | **IMPLEMENTED / VALIDATION PENDING** | Development build `8.5-r2` retains the FM-1 NINJA Inspector presentation and corrects catalogue displacement found in physical testing. Firmware (FWSC), Raw Images (BIN), Other Files (UFW/other) and Scan Issues are independently scanned into one reused 48-entry catalogue. Category filters apply before insertion; bounded forward/reverse pages expose matches beyond capacity, including inspectable FWSC files up to the Inspector's 16 MiB limit. Contextual key 4 and Esc both cancel an active inspection. | External Inspector/read-only SD/presenter/service/UI host tests, Cardputer ADV build/export and physical 240 × 135 validation are required. Parsers, recognition, compatibility policy, installation authority, USB, backup/recovery, writing and operation logging are unchanged. |
| Phase 4.4 — Content detection and read-only inspection dispatch | **COMPLETED / VERIFIED (software)** | External validation reported 154 host tests passed, zero failures and a successful Cardputer ADV build: 122,392 / 327,680 bytes RAM (37.4%), 1,569,679 / 3,342,336 bytes flash (47.0%), application SHA-256 `f277d6354e542a106ae0bf8b06060ae5065d3971f11873f823bebdce963cd339`. Physical Phase 4.4 SD acceptance remains unclaimed. | Foundation for the Phase 4.5 presenter. |
| Phase 4.5 — Read-only inspection results presenter | **COMPLETED / VERIFIED (software)** | Portable non-owning model converts `inspection::Result` plus optional source labels into bounded FILE/IDENTITY/PARTS/SAFETY semantic rows. User-supplied validation evidence records a successful Cardputer ADV build at 122,392 / 327,680 bytes RAM (37.4%) and 1,569,679 / 3,342,336 bytes flash (47.0%), with application SHA-256 `ace30eb3e60ce55d8dc02b1e9505779f98f91d35f973cb9c3b22d575f8921b93`. The submitted excerpt did not independently expose each individual host-test result. | Foundation for Phase 4.6. Physical presenter fit remained unclaimed. |
| Phase 4.6 — Live read-only firmware inspection interface | **IMPLEMENTED / VALIDATION PENDING** | Browse SD now opens stable file metadata, starts the existing read-only inspection service on Enter, cooperatively accepts Esc cancellation during bounded reads, and renders the Phase 4.5 FILE/IDENTITY/PARTS/SAFETY rows with four-row scrolling and bounded row detail. Demo Inspection and existing SD Flash dispatch remain separate and unchanged. No installation action is exposed. | External host/regression tests, Cardputer ADV build/resource measurement, copy verification and physical 240 × 135 acceptance are required. Stop before Phase 4.7. |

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

AD-011 adds a separate ordinary FM-1 OTA branch: validated reference-compatible
FWSC source -> independently verified target protocol -> deliberate confirmation
-> request-driven transport -> final verification. It does not remove the
004C-004G gates for direct writes, restore, ROM recovery or other host-directed
backends. Task 004J does not block this separately approved, bounded
request-driven OTA branch. The branch has now been exercised physically with
Shrub, JIANT and ChoralRoot packages through final verification. JamesOS remains
a documented partial result because installation required a manual restart and
automatic final verification did not complete.

## Capabilities not yet established

Unless a later verified entry says otherwise, the roadmap does not claim:

- trusted production recognition of any real firmware family;
- generic multipart direct flashing;
- a general host-directed JIANT Bluetooth repair recipe or dedicated JIANT
  target (the tested generic OTA path did apply the package's factory patches);
- a trusted installation recipe implementation;
- immutable preflight planning;
- versioned restorable backups;
- same-device restoration;
- OTA correctness for untested package/protocol classes, every FM-1 hardware
  variant, JamesOS automatic restart/final verification, or power-loss recovery;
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

Active SMK-37 support has been removed. SMK-37 flash/calibration identification remains solely as a
fail-closed device rejection safeguard; it grants no backup-target, installation, rescue or recovery
authority.

Do not introduce speculative support for arbitrary ESP32, Arduino, STM32, RP2040 or other microcontroller-based hardware. Architectural reuse is not permission to expand product scope.

UI-02A implementation includes Barlow typography, corrected glyph orientation and Inspector-local one-handed punctuation navigation. UI-02B-B applies the same bounded typography and Home-local punctuation navigation to a 2 × 2 Home menu without changing operational dispatch. UI-02B-C adds read-only contextual help on Home, UI-02B-D extends the same bounded viewer to the redesigned Advanced menu, and UI-02B-E improves the existing Hub category, browser and detail presentation without changing catalog or firmware operations. Final completion requires passing host tests, a successful Cardputer ADV build and physical validation of the latest implementation.

Future UI milestones, including UI-02B, must preserve one-handed navigation where practical, normal text-entry behaviour, bounded rendering and physical hardware validation.

Maintain evidence-based recognition, trusted recipes, preflight checks and fail-closed behaviour for unknown firmware and unsupported devices.
