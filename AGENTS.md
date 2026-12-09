# Repository agent instructions

Before planning or implementing work, read:

- [`docs/ARCHITECTURE_DECISIONS.md`](docs/ARCHITECTURE_DECISIONS.md)
- [`docs/DEVELOPMENT_ROADMAP.md`](docs/DEVELOPMENT_ROADMAP.md)
- relevant subsystem documentation, especially
  [`docs/FWSC_INSPECTOR.md`](docs/FWSC_INSPECTOR.md),
  [`docs/ARTIFACT_MODEL.md`](docs/ARTIFACT_MODEL.md) and
  [`docs/RECOGNITION_ENGINE.md`](docs/RECOGNITION_ENGINE.md).

The architecture decisions and roadmap are authoritative. Report conflicts
instead of silently overriding them, and do not confuse plans, compilation or
synthetic tests with completed capability or physical validation.

## Engineering autonomy and scope

- Tasks normally define outcomes, acceptance criteria and constraints. Choose
  suitable implementation methods within those boundaries.
- Reuse existing architecture and components. Prefer direct, straightforward
  solutions over unnecessary abstractions.
- Make small, directly related improvements when they provide a concrete
  benefit. Ask before expanding into unrelated work.
- Work on one explicitly approved bounded task at a time. Do not start later
  roadmap items or create additional milestones merely because more improvement
  is possible.
- Preserve existing uncommitted and unrelated work.

## Task Scope and Allowance Efficiency

Before implementing any task, briefly assess:

- Implementation complexity.
- Number of affected subsystems.
- Required investigation.
- Architectural changes.
- Regression testing requirements.
- Likely reasoning and token consumption.

If a task appears excessively broad, expensive,
poorly defined or inefficient:

1. STOP before implementation.
2. Explain the scope concerns concisely.
3. Recommend smaller, independently testable tasks.
4. Identify dependencies between those tasks.
5. Recommend Low, Medium or High thinking for each.
6. Await approval before proceeding.

Do not perform extensive investigation merely to
estimate task complexity.

For appropriately scoped tasks, proceed immediately
without requesting unnecessary approval.

If unexpected complexity significantly increases
the original scope during implementation, stop at
a safe checkpoint and report the remaining work.

Never silently expand the scope of an approved task.

## Efficient Working Practices

Prefer:
- Small, independently testable changes.
- Reuse of existing components.
- Targeted source inspection.
- Existing AI_CONTEXT indexes.
- Focused regression tests.
- Concise implementation reports.

Avoid:
- Repeated source audits.
- Unnecessary architectural redesign.
- Speculative improvements.
- Unrelated refactoring.
- Excessive documentation and reporting.
- Repeated investigation of established facts.

## Thinking Levels

Low:
Documentation, wording changes and straightforward
housekeeping.

Medium:
Routine implementation, UI changes, regression
tests and ordinary bug fixes.

High:
Complex firmware protocols, USB communications,
flash safety, recovery and architectural decisions.

Flag unnecessarily high or insufficient thinking
levels before starting substantial work.

## Safety and Correctness

Allowance efficiency must never compromise firmware
safety, correctness or essential regression tests.

Do not invent precise allowance consumption estimates.

Challenge task specifications when appropriate,
including those prepared by another AI assistant.

These rules apply even when a task explicitly
requests ACT mode.

## Code quality

- Keep UI, application logic and hardware operations clearly separated.
- Keep functions and files reasonably sized, focused and free of avoidable
  duplication or complexity.
- Follow the repository's existing language, formatting, naming, dependency and
  resource-bounding conventions.
- Introduce dependencies or major architectural patterns only with approval.
- Do not refactor working code without a concrete benefit to the assigned task.

## Safety and product scope

- FM-1 Flasher Extended primarily manages M-VAVE FM-1 firmware on M5Stack
  Cardputer ADV. Extensibility is not permission to add unrelated devices,
  microcontroller families, protocols or speculative backends. JIANT is an
  unsupported-firmware example, not a dedicated target.
- Preserve the authority boundary: inspection describes structure, recognition
  describes claims, recipes grant authority for host-directed writes, preflight
  validates, and backends execute only validated plans. AD-011 separately governs
  established request-driven FM-1 OTA, where the device requests bounded logical
  bytes from a validated package and the host does not invent destinations.
- Preserve firmware compatibility restrictions and all flashing, erasing,
  backup, recovery, protected-region and preflight safeguards.
- Unknown package/protocol classes and devices must fail closed. An unregistered
  release within a validated AD-011 package/protocol class is not unknown merely
  because it lacks a compiled profile. Catalog metadata is not by itself proof
  of compatibility or installation authority.
- Never weaken a safety check merely to simplify implementation.

## Testing and validation

- Add meaningful tests proportionate to risk and prefer behavioural checks over
  implementation-detail tests.
- UI presentation changes need focused regression coverage. Firmware-writing,
  erasing, recovery and protection changes require stronger validation.
- Avoid unnecessary testing infrastructure.
- Under the current workflow, do not run builds, tests or Git commands. The user
  runs one combined command in Terminal to execute the relevant tests, build the
  firmware and copy the application-only binary to the Desktop.
- Never claim unobserved results passed. Cardputer ADV compilation does not prove
  hardware behaviour; physical acceptance testing remains required.

## Delivery and ownership

- Codex implements only the assigned task, then provides a concise completion
  report.
- Every implementation task must update the central development build identifier
  using the format `TASK-rREVISION`. New tasks start at `r1`; corrections to an
  implemented task increment its revision. Recompiling unchanged source does not
  change the identifier.
- Every implementation report must state the development build identifier.
- The development build identifier describes implemented source code only. It
  does not claim successful testing, compilation or physical hardware validation.
- Keep public release versioning separate from the development build identifier.
- Do not commit, push, switch branches or rewrite unrelated files without
  explicit instruction.
- The user owns product requirements and final approval of appearance, usability
  and look and feel. Engineering implementation choices belong to Codex within
  the agreed constraints.
- Existing functionality and safety take precedence over cosmetic consistency.
- Stop at the approved task boundary and await review.

## Cardputer ADV UI rule

Prefer one-handed operation in explicitly defined navigation contexts:
semicolon=Up, period=Down, comma=Left and slash=Right. Preserve normal
punctuation in text-entry contexts, retain Fn-arrow compatibility, and do not
globally remap punctuation.

<!-- FM1-GOVERNANCE-2026-11 -->

## AI context navigation (mandatory for Codex)

Before implementing a task, read `AGENTS.md`, `docs/ARCHITECTURE_DECISIONS.md`, and `AI_CONTEXT/README.md`. Read the **single most relevant** focused map in `AI_CONTEXT/maps/` first. Open only the real source, header, and test files needed to verify and implement the task. Use `AI_CONTEXT/project-map.md` or `AI_CONTEXT/cpp-symbols.md` only if the focused map is insufficient. Do not bulk-read all maps, dump entire directories, or scan the full repository without a specific demonstrated need.

Maps are generated navigation aids, not authoritative evidence. Verify declarations and behaviour in the real code. If maps are stale, ask for `scripts/update-ai-context.sh` to be run outside Codex; do not run scripts, tests, builds, firmware operations, or Git commands unless explicitly authorised under existing project governance. Preserve the existing no-build/no-test/no-Git rules and installation authority restrictions.

