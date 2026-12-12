# Release readiness

**Review date:** 2026-12-04  
**Target:** Development-milestone assessment for FM-1 Flasher Extended on
Cardputer ADV; this is not approval for a production release

## Current project status

The repository contains the legacy operational core plus a separate generic,
request-driven FM-1 FWSC installer governed by AD-011. The generic path validates
bounded multipart packages, preserves opaque logical components, serves only
device-requested package ranges, rediscovers USB after expected restarts and
performs post-reconnect identity/protocol validation. It does not infer physical
flash destinations or depend on Inspector recognition and host write recipes.

Physical development-milestone testing has completed installation and final
verification for Shrub, JIANT and ChoralRoot packages. The JIANT package's
factory patches worked through the generic installer. JamesOS installed after a
manual restart, but automatic restart/reconnection and final automatic
verification remain unresolved for that package. These results are physical
evidence for the tested AD-011 path, not broad production-release approval.

The newer artifact, recognition, recipe and preflight layers are separate from
the live flasher. Artifact and recognition work has recorded host/build evidence
in the roadmap. Recipe and preflight source and host-test scripts also exist,
but the roadmap still describes those milestones as planned and they are not
integrated into live execution. The production recognition registry is empty.

The Firmware Inspector includes a bounded live read-only SD workflow and a
separate fixed-data demonstration. It can detect supported content, exactly
recognise three reviewed source releases through the portable profile registry,
cooperatively cancel during bounded reads, and render FILE/IDENTITY/PARTS/SAFETY
findings. It provides no compatibility, recipe, preflight or installation authority.

## A — Release blockers

### 1. Live flashing does not consistently fail closed

The operational SD/Hub flasher does not use production recognition, trusted
recipes or preflight. After connecting, an unknown device is not explicitly
rejected by `flasher.cpp`. Unknown/custom FWSC identities may continue after a
note, and raw `.bin` files are accepted by size/shape before app-area CRC checks.
Those checks establish structural plausibility and chip-key compatibility, not
firmware-family identity or installation authority. This conflicts with the
accepted fail-closed and layered-authority rules.

Before release, the supported live-flashing scope must be made explicit and
enforced. Unknown devices, unrecognised firmware and ambiguous compatibility
must not reach a write confirmation.

### 2. Hub trust is insufficient for a firmware-writing workflow

> **Superseded implementation finding:** development build `8.6.3-r10` removes
> production Hub `setInsecure()` use and adds authenticated CA-bundle TLS plus
> HTTPS-only bounded redirects. External build, integration and physical
> validation remain pending, so release readiness is not yet claimed.

Both catalog and package HTTPS clients use `setInsecure()`. Package SHA-256 is
checked, but the expected hash comes from the same unauthenticated catalog, so it
protects against accidental corruption rather than a network attacker replacing
both catalog and package. This conflicts with the distribution-trust decision
for sensitive live workflows.

The Hub must either gain an approved trust mechanism before it can hand off to
flashing, or the initial release must disable/clearly separate Hub installation
from trusted live flashing.

### 3. Release-wide validation remains incomplete

The latest Home, Help, Advanced and Hub UI changes are marked implemented with
validation pending. The generic request-driven FWSC installer now has physical
end-to-end evidence for Shrub, JIANT and ChoralRoot, plus the documented partial
JamesOS result, but no current combined release-wide host-test/build result or
complete physical acceptance matrix is recorded for the whole product. The
legacy writer, direct flasher and guided rescue paths also have no equivalent
current release-wide acceptance record.

A release candidate requires an observed clean test/build run and physical
validation of connection, backup, cancel/failure handling, protected ranges,
SD flash, Hub download, verification and rescue on the supported hardware.

### 4. Release packaging and public claims are not aligned with the product

The CI workflow and release notes still package and describe a
`synth-rescue` product and publish only the merged factory image, while the
current product documentation describes FM-1 Flasher Extended and both merged
and application-only images. Release naming, version, artifacts, installation
offsets and claims must be reconciled before publication. The documented
application-only image must be copied without stripping its first 64 KiB.

## B — Important but non-blocking

- **Restorable backups:** Current flashing creates a CRC-checked 1 MiB raw backup
  plus a text sidecar, but there is no versioned manifest, in-app restore or
  validated same-device restoration. Release notes must state that backup
  creation is implemented but restoration is not. A validated restore path is
  high-priority follow-up work.
- **Rescue limitations:** Guided Rescue installs a verified embedded boot area
  and deliberately erases firmware/settings while preserving defined protected
  regions. It returns the unit to MIDI installation mode; it is not full backup
  restoration and should be described narrowly.
- **Recognition evidence:** The production registry has no verified real-family
  signatures. Genuine evidence research is important before claiming broad
  firmware-family recognition, but a narrowly scoped release can proceed once
  the live flasher independently enforces an approved supported set.
- **Recipe/preflight reconciliation:** Source exists but roadmap status and live
  integration do not match it. Reconcile documentation and observed test status
  later; do not present these modules as production write authority yet.
- **Current UI validation:** Physical display fit, key ergonomics, flicker and
  M5Launcher startup remain important acceptance checks, even where host UI
  regression tests exist.
- **Generic OTA scope:** Physical success is currently recorded for Shrub, JIANT
  and ChoralRoot. JamesOS requires manual restart and does not yet complete
  automatic final verification. Untested package/protocol classes and devices
  continue to fail closed.

## C — Optional

- UI-02B-F and further cosmetic consistency work.
- Future verified component-record detail for the Firmware Inspector; the current
  live UI intentionally reports only the verified count.
- Cross-family hardware support, Cardputer Zero support and speculative hardware
  backends. The implemented generic multipart FWSC installer remains narrowly
  scoped to the accepted FM-1 package/protocol classes.
- Architectural cleanup or refactoring without a demonstrated release benefit.

## Known limitations

- Only Cardputer ADV is the supported host target.
- Firmware-family production recognition is currently unavailable.
- Inspector remains read-only and component offsets are not flash destinations.
  Separately, the AD-011 request-driven installer can preserve and serve complete
  validated multipart logical packages, including opaque components, without
  assigning host-side destinations.
- Backups are integrity-checked raw captures, not validated restorable backup
  packages.
- Hub chip tags and catalog descriptions are metadata, not compatibility proof.
- Hub operation without SD can cache only a bounded subset in RAM; flashing a
  downloaded package still requires SD storage.
- Inspector opens the live Phase 4.6 Browse SD results workflow directly with
  installation authority `NONE`. Phase 4.6 external tests/build/resource
  measurements and physical acceptance remain pending.
- Physical generic-OTA evidence is limited to the tested Shrub, JIANT and
  ChoralRoot cases plus the partial JamesOS case. It does not establish both
  FM-1 flash-chip variants, every initial USB connection mode,
  the latest UI, power-loss recovery or all community firmware.

## Minimum path to a release candidate

1. **Close the live-flashing authority gap:** reject unknown devices and define
   an evidence-backed, enforced set of firmware artifacts allowed to write.
2. **Resolve Hub trust:** authenticate the catalog/package trust chain or remove
   Hub-to-flash authority from the initial release.
3. **Run the user-owned combined release verification command:** relevant host suites,
   Cardputer ADV build, which automatically verifies and copies the unmodified
   application-only `firmware.bin` to `~/Desktop/FM1-NINJA.bin`.
4. **Perform a written physical acceptance pass:** both FM-1 flash variants where
   available, powered-off USB key, powered-on MIDI soft-key, mandatory backup,
   SD flash, Hub download, cancellation/error paths, protected data, rescue and
   M5Launcher startup.
5. **Align release materials:** product/version naming, factory and app-only
   artifacts, checksums, installation offsets, supported scope and limitations.

## Prioritised next tasks

1. Define and implement the bounded fail-closed policy for the existing live
   SD/Hub flasher.
2. Decide and implement the initial-release Hub trust boundary.
3. Execute and record the combined release-wide test/build command and complete
   the remaining physical acceptance matrix, including the JamesOS automatic
   restart/verification limitation.
4. Align release workflow, artifacts, README and release notes.
5. Plan versioned same-device restore as the first major post-RC safety feature.

UI-02B-F is not required for the initial release candidate.