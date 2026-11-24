# Repository agent instructions

Before planning or implementing any task, read:

- [`docs/ARCHITECTURE_DECISIONS.md`](docs/ARCHITECTURE_DECISIONS.md)
- [`docs/DEVELOPMENT_ROADMAP.md`](docs/DEVELOPMENT_ROADMAP.md)
- the relevant subsystem documentation, especially
  [`docs/FWSC_INSPECTOR.md`](docs/FWSC_INSPECTOR.md),
  [`docs/ARTIFACT_MODEL.md`](docs/ARTIFACT_MODEL.md) and
  [`docs/RECOGNITION_ENGINE.md`](docs/RECOGNITION_ENGINE.md) when applicable.

Operational rules:

- Check the requested work against the architecture decisions. Report conflicts
  instead of silently overriding or weakening them.
- Work on one explicitly approved bounded task at a time. Do not start later
  roadmap items automatically.
- Preserve safety and authority boundaries: inspection describes structure,
  recognition describes claims, recipes grant authority, preflight validates,
  and backends execute only validated plans.
- Do not confuse planned work, compile success or synthetic tests with completed
  capability or physical hardware validation.
- Preserve existing uncommitted and unrelated work. Do not change branches,
  commit, push or rewrite unrelated files without explicit approval.
- The user normally runs tests and Cardputer builds locally in Terminal because
  the integrated command runner has repeatedly stalled. Do not run tests/builds
  unless explicitly requested, and never claim unobserved results passed.
- Stop at the approved task boundary and await review.

The two linked governance documents are authoritative; do not duplicate their
full specifications here.

<!-- FM1-GOVERNANCE-2026-11 -->

## Product scope and hardware UI rules

FM-1 Flasher Extended is primarily a firmware manager for the M-VAVE FM-1, running on the M5Stack Cardputer ADV.

Extensibility does not imply unlimited device support. Do not add unrelated devices, microcontroller families, flashing protocols or speculative backends without explicit approval. JIANT is an example of unsupported firmware, not a dedicated architectural target.

Preserve evidence-based firmware recognition, trusted recipes, preflight checks, backup/restore safeguards and fail-closed handling of unknown firmware.

For Cardputer ADV navigation, prefer one-handed operation. Within explicitly defined navigation contexts, the physical punctuation keys may act as directions: semicolon=Up, period=Down, comma=Left, slash=Right. Preserve normal punctuation in text-entry contexts and retain Fn-arrow compatibility. Do not globally remap punctuation.

Do not declare hardware-related milestones complete solely from host tests or successful builds. Physical device validation is required.
