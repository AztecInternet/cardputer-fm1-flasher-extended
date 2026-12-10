# FM-1 NINJA — Agreed v1.0 release choices

**10 December 2026 · Replaces the earlier decision draft**

The typical owner buys a Cardputer ADV to download FM-1 firmware, keep a collection
on SD, conveniently switch firmware and recover their instrument where possible,
without needing a computer for normal supported operations. They are a musician,
not a firmware engineer. Deliver a superior product, not a stripped-down copy of
the original FM-1 Flasher.

## Release rule

Reduce outstanding development, not existing product value. Keep useful working
features. Fix real bugs, finish essential gaps and defer unused/nice-to-have
functionality. Safety and reliable recovery matter. Security is proportionate to
actual risk: offline operation is typical, but firmware downloads require trust.
The [active roadmap](DEVELOPMENT_ROADMAP.md) defines the finite release sequence.
No new task, source change or physical write is authorised by this document alone.

## 1. Agreed feature decisions

| Feature | Decision for v1.0 |
|---|---|
| Firmware Hub: categories, browsing, search, direct downloads to SD | Essential. Keep and correct authenticated TLS; do not remove it to save development time. |
| SD firmware library and ordinary installation | Keep; finish reliability and safe supported switching. |
| Device and package checks | Keep; retain existing safety gates and verify relevant behaviour. |
| Guided Rescue / Bootloader Rescue | Keep and physically verify. Destructive rescue is a last resort, not a routine firmware transition. |
| Original M-VAVE firmware | Implement minimum safe stock restoration and physically verify. Use the normal installer if practical. |
| Verified flash backup | Keep. In-app restore is not implemented; do not imply it is. |
| Firmware Inspector, Operation Logs, help | Retain working functions, no unnecessary expansion or redesign. |
| Powered-on USB / USB Key connection utilities and useful Advanced tools | Retain supported functions; reuse them for contextual state assessment. |
| Raw BIN, PC handoff, experimental diagnostics or write paths | Assess only specific existing safety/support questions; preserve safe useful functions. Do not expose unverified/unsafe writes as supported; retain code where practical. |
| General automatic firmware preparation | Shelve. Prefer practical tested intermediate-firmware tips and targeted fixes. |
| Exhaustive compatibility registry/matrix | Not required. Establish a useful tested support scope with fail-closed limits. |
| Existing design and 4, 5, 6 menu navigation | Preserve. Fix actual confusion, fit and navigation defects. |

## 2. Firmware Tips and actual switching failures

A failed firmware change does not necessarily mean a bricked instrument. Known
observations include Shrub failing from JamesOS and ChoralRoot, JamesOS requiring
manual restart, and a Felucca attempt left in update mode after a connection loss.
Other community firmwares have sometimes provided recovery routes in user testing;
no specific intermediate sequence is established by this document. Record proven
workarounds through focused hardware testing. Do not speculate about X/Y/Z routes.

Provide a shared Firmware Tips page via `?` in relevant menus, reusing contextual
help. Include known clashes, proven intermediate firmwares and safe instructions.
A known unsupported transition may display advice before activation. If a failure
occurs after activation, establish the instrument's condition before recommending
another write. Prefer a proven non-destructive route; do not suggest automatic or
blind retries, or unnecessary destructive rescue. A specific future automatic
intermediate step requires separate approval and evidence; not part of v1.0.

## 3. The musician's experience

The user needs to know what Ninja is doing, what succeeded or failed, the apparent
condition of their FM-1 and what they should do next. Show the actual chronological
steps in English rather than protocol codes, addresses and developer terminology.
Examples (only display a stage if it occurs):

| Situation | Example wording or action |
|---|---|
| Connection | Connecting through USB-C… / FM-1 detected |
| File / bootloader checks | Checking firmware file… / Reading bootloader… |
| Write | Installing firmware… / Do not disconnect |
| Expected reconnect | Waiting for FM-1 to reconnect… |
| Final check | Checking installed firmware… |
| Check fails before modification | Failed to read bootloader. Offer the actual existing connected-device utility. Say no changes made only if proven. |
| Update interrupted after activation | Installation interrupted; explain the observed state or uncertainty and offer a safe state check or recovery guidance. |
| Technical details | Available in existing Operation Logs/Details. |

Use the actual names of existing utilities; the examples do not mandate new screens
or key bindings. Contextual options should open the appropriate existing tool and
allow a safe return to the result. Preserve the 4/5/6 menu convention and current
visual design wherever practical, with `?` for Firmware Tips and no unnecessary
shortcut conflicts. Keep text readable on the actual Cardputer ADV display.

ESC and contextual Back must not abandon an active installation, reconnect or
other unsafe-to-exit state. Permit ordinary back navigation when safe. If the user
leaves a failed/interrupted result, preserve enough context to return directly to
troubleshooting via existing results/operation handling. Returning must not restart
an update; verify current device state before any further write. Do not claim that
a responding device is fully healthy. Never imply a brick from a generic failure.
Warn explicitly about firmware, presets and settings that a destructive operation
may erase. No misleading success or reassurance messages.

## 4. Earlier optional choices — disposition

These items remain available for future consideration, not required for release.
Keep existing useful implementations if already working; do not develop these
merely because they appeared in the prior draft.

| Earlier choice | Disposition |
|---|---|
| C01 Delete individual firmware files; C02 delete logs | Deferred unless already working or separately approved as essential. |
| C03 Sort Inspector filenames | Deferred unless required to fix an actual browsing defect. |
| C04 Unregistered but valid firmware wording | R5 only where misleading wording needs fixing; no new recognition system. |
| C05 Additional settings; C06 cosmetic/help expansion | Defer optional work; retain existing settings/help and fix genuine usability defects. |
| L01 Backup restoration | Defer; verified raw capture stays. |
| L02 Guided factory restoration | Minimum verified original firmware restoration brought forward under R3; separate guided UI not required unless essential. |
| L03 File/backup management; L04 internal cleanup | Defer; fix concrete release blockers only. |
| L05 Exact-release recognition registry; L06 experimental flashing/planning | Shelve for v1.0; existing authority and evidence boundaries remain. |
| L07 Firmware librarian; L08 Cardputer Zero/other hardware | Future candidates only. |

## 5. Release order

R1 verify Rescue; R2 fix firmware switching/reconnect; R3 original stock firmware;
R4 authenticated Hub; R5 essential UX and packaging; R6 final acceptance/beta;
then release v1.0. Refer to the active roadmap for detailed acceptance criteria.
No universal compatibility promise, routine destructive workaround or new
architecture programme. Work on one approved bounded task at a time.

## Evidence and limits

Based on the 10 December read-only Codex assessment, the user-supplied 8.6.3-r1
successful build log, original repository documents and the subsequent owner/ChatGPT
scope decisions. No new implementation, test, hardware validation or Git operation
has taken place during this documentation revision. The assessment's proposal to
hide Firmware Hub and its preference for generic transition restrictions over useful
manual workarounds are superseded by these decisions; safety gates remain mandatory.
The precise stock restoration step, safe intermediate firmware routes and latest
physical acceptance remain to be established. Optional items not explicitly selected
are deferred, not deleted. Historical task evidence is retained in the roadmap.
