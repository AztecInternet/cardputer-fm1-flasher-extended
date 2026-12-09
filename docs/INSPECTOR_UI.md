# Cardputer ADV Firmware Inspector UI shell

`src/inspector_ui.h` and `src/inspector_ui.cpp` implement the read-only visual
shell, Phase 4.3 SD browser, Phase 4.6 live results workflow and Phase 4.7-E
verified FWSC component browser. Selected files
are inspected by the bounded Phase 4.4 service and rendered only through the
inspection presenter. No recipe, preflight, FM-1 connection, installation or
firmware-writing operation is exposed.

## Integration and navigation

UI-02B-B replaces the prior four-card horizontal Home screen with a compact
2 × 2 Barlow menu: Wi-Fi Hub and SD Flash on the first row, Rescue and Advanced
on the second. The four action indices and dispatch paths are unchanged.
**Firmware Inspector** remains an item in the Advanced list, immediately before
**Back to Home menu**. The prior eight items retain their relative order and
existing action paths.

Opening Inspector enters **Browse SD** directly. It mounts through the
application-level read-only path, independently scans the selected Firmware,
Raw Images or Other Files category into one reused bounded catalogue, opens stable
file information and presents live Overview, Integrity, Contents,
Compatibility and Technical inspection findings. Task 8.5 applies the shared
FM-1 NINJA orange/teal instrument header, battery display, Barlow typography,
contextual 4/5/6 controls and action bar to all Inspector screens.

Inside Inspector, the physical punctuation keys work directly without Fn:
`;` moves Up, `.` moves Down, `,` moves Left and `/` moves Right. Enter selects
and Esc returns. Live results use Left/Right to cycle through Overview,
Integrity, Contents, Compatibility and Technical; Up/Down changes the current
section's bounded selection.
Detail views use Up/Down for bounded line scrolling. Each section retains its
selection while another section is viewed.

The firmware adapter uses the existing `ui::read_key()` edge-driven input and
`ui::wait_released()` synchronization. The installed M5Cardputer 1.1.x key
state exposes Fn and the underlying printable key separately. The ADV TCA8418
reader already remaps its matrix into the common Cardputer coordinates. The
small normalized-input correction therefore maps the manufacturer-defined
physical arrow chords without changing the driver:

- Left: Fn+`,` (`ui_key::LEFT`);
- Right: Fn+`/` (`ui_key::RIGHT`);
- Up: Fn+`;` (`ui_key::UP`);
- Down: Fn+`.` (`ui_key::DOWN`);
- Enter: Cardputer Enter or G0 through the existing UI mapping;
- Esc: Delete or backtick through the existing UI mapping.

The same base punctuation arrives from `ui::read_key()` as ordinary ASCII when
Fn is not held. `inspector_ui::map_key()` interprets it as navigation only while
the Inspector loop is active. Other menus, text entry and firmware workflows
continue to receive unchanged punctuation. Normalized Fn+arrow values and the
legacy J/K navigation aliases remain accepted. Footer help advertises the direct
one-handed punctuation controls.

Selecting a catalog row opens file information; Enter starts **Inspect File** only when
the selected path still exists at the catalog size. The explicit lifecycle is:
browser, metadata, running, results, failure, cancelled and row detail. The
catalog selection remains unchanged when the child workflow returns.

Inspection remains synchronous on the UI task and uses no background task or
extra task stack. The existing service cancellation callback is polled before
That callback polls `ui::read_key()` for Esc or contextual key 4 and refreshes a
stage/activity screen. Displayed stages are genuine service checkpoints;
percentages and byte counts are not shown because the service does not publish
accurate total progress. One in-flight Arduino SD read cannot be interrupted,
so cancellation latency is bounded by the existing read chunk and parser stage.

## Task 8.5 presentation and classification

The modern Overview uses musician-friendly summaries while preserving the
inspection engine's uncertainty. It distinguishes recognised firmware,
unrecognised but structurally valid and integrity-verified FWSC firmware,
damaged firmware, unsupported formats, incomplete I/O inspections and cancelled
inspections. Unrecognised does not mean damaged. Compatibility always remains
explicitly unknown unless separately established; package integrity is not
compatibility or installation authority.

Integrity exposes structure, declared checks and errors. Contents exposes the
verified component count, component browser and parser-derived container facts.
Compatibility repeats the existing no-authority/no-preflight/no-write evidence.
Technical flattens every row from the established FILE/IDENTITY/PARTS/SAFETY
presenter, preserving filenames, paths, identifiers, offsets, CRCs, diagnostics
and structural observations rather than discarding evidence from the simpler
views.

File information, row details and component fields use actual Barlow pixel
measurement, whole-line wrapping and bounded scrolling. The four-row summaries
may use measured ellipsis, but the selected complete bounded value remains
available in Details. Browser selection, per-section selection/window and
component navigation positions survive child detail views.

Inspection progress shows only genuine `inspection::Stage` checkpoints and an
indeterminate activity pulse. No percentage is displayed because the service
does not publish truthful byte-total progress.

### Task 8.5-r2 catalogue correction

Browse SD has four obvious Left/Right categories: **Firmware** (`.fwsc`), **Raw
Images** (`.bin`, including backups), **Other Files** (`.ufw` and other regular
formats) and **Scan Issues**. The header shows the category position (`1/4` to
`4/4`). A trailing `+` marks a category with another bounded catalogue page.

Each category is scanned separately and its extension filter is applied before
the fixed 48-entry catalogue insertion policy. Backups and unrelated files
therefore cannot displace FWSC packages from Firmware. The existing catalogue
allocation is cleared and reused when categories or pages change; no second full
catalogue and no global capacity increase is introduced.

When a category exceeds 48 matches, Down at the final row loads the next
lexicographic page and Up at the first row loads the previous page. Forward and
reverse scans use exclusive path cursors, preserve deterministic order and keep
navigation bounded. Capacity exhaustion is also reported in Scan Issues rather
than silently hiding additional matches. Per-category selected paths and list
windows are restored when possible after category changes and rescans.

Install Firmware intentionally scans FWSC files with a 2 MiB maximum. Inspector
uses its existing 16 MiB inspection maximum. Firmware therefore includes every
FWSC visible to Install Firmware while also retaining access to larger FWSC
packages that remain within the Inspector limit. Files above 16 MiB are reported
as scan issues and are not claimed inspectable.

## Native screen reconstruction

The layout targets the initialized Cardputer ADV display at **240 × 135 pixels,
landscape**. `main.cpp` selects rotation 0 and changes to rotation 1 only when
the reported width is less than the height. No claim of pixel-perfect hardware
output is made until physical validation.

Permanent UI rule: no meaningful user-facing information may be permanently
clipped or inaccessible. Every screen must provide measured wrapping, scrolling
or another explicit way to read its complete content without reducing the
established font sizes.

Central layout constants in `src/inspector_ui.cpp` are:

| Element | Geometry |
|---|---|
| Screen | `(0,0)`, 240 × 135 |
| Header | y 0–23; separator at y 23 |
| Body | y 24–108 |
| Contextual action bar | y 109–134 |
| Selectable row | x 5, width 230, height 19 |
| First row text top | y 27 |
| Row pitch | 20 pixels |
| Row label x | 10 |
| Row value x | 72 |

There are at most four primary body rows. Selected rows use the shared pale-teal
instrument selection with a two-pixel orange leading marker. One-pixel teal row
dividers keep the data presentation compact.
Ordinary text is never horizontally scrolled. Values are shortened by measured
pixel width with a bounded ASCII ellipsis. Complete presenter values remain
available through detail views.

Live results use the same four-row geometry. Headers identify the active
five-section result page and show selected-row/count plus section
position. Cyan triangles indicate hidden rows. Presenter emphasis controls
muted, verified, warning and error colours; the UI does not reproduce recognition
or error wording.

In live results, `,` and `/` switch sections, `;` and `.` move through rows,
Enter opens the selected presenter's bounded value, and Esc returns to metadata.
The detail view wraps the already bounded presenter value by measured Barlow
width, scrolls whole lines, preserves the selected section/row, and displays
`SOURCE VALUE TRUNCATED` when the presenter reports source truncation. It never
reopens the firmware file.

## Phase 4.7-G verified component browser and expandable fields

For a completed FWSC inspection with `component_records_valid == true`, the
second Contents row opens **Components** while the first row retains the
existing verified component count. Selecting that row and pressing Enter opens
the component list. If verified records are unavailable, the original truthful
PARTS details-unavailable row remains and Enter opens its ordinary row detail;
no component browser is offered from a count alone.

The component list requests only the four visible rows through
`component_list_row_at()`. Its header shows the selected component position and
total count. Each row uses the presenter-generated human component number,
declared name, numeric type and table ordinal. Measured Barlow ellipsis keeps a
long summary inside the 240-pixel screen; the UI does not maintain a formatted
32-row cache. Cyan triangles indicate hidden rows above or below.

Component-list controls are:

- `;` / normalized Fn Up / K: previous component;
- `.` / normalized Fn Down / J: next component;
- Enter: open the selected component's detail rows;
- Esc: return to Contents with the Components row still selected;
- Left/Right: no operation, so section changes cannot occur inside the browser.

The Component Detail overview requests its four visible rows through
`component_detail_row_at()` and selects across all 12 presenter-defined rows:
component position, table ordinal, declared index/type/name, logical UFW offset,
payload length, declared/calculated CRC16, CRC verification, Inspector handling
and direct-flash support. The header retains the selected component number and
selected field position. Up/Down moves the selected field and keeps it inside the four-row
window, Enter opens the selected field, Esc returns to the component list, and
Left/Right are no-ops.

The expanded Component Field view reuses the ordinary live row-detail renderer:
it fetches the selected row again through `component_detail_row_at()`, displays
the complete presenter-generated label followed by its complete bounded value,
wraps by measured Barlow width across 222 pixels, and scrolls whole lines when
more than four lines are available. Up/Down scrolls within bounds; Esc returns
to the same Component Detail selection and window; Enter and Left/Right are
no-ops. Returning from Component Detail to the list preserves its component
selection and list window. Returning to Contents preserves the top-level
Components row selection.

Expanded content is limited by the existing presenter `Row` contract:
`MAX_LABEL_LENGTH` and `MAX_VALUE_LENGTH` bound the available label and value.
The UI does not claim access to source bytes already discarded by the presenter.
Component-detail rows currently fit within those presenter buffers and retain
their emphasis, CRC wording and authority boundaries. No expanded
component text is taken from the ellipsized four-row overview.

Opaque components, including types 101 and 102, remain browseable when the
service publishes verified records. Their actual name, numeric type and CRC
metadata are displayed as verified table facts. The UI labels their Inspector
handling `OPAQUE; BYTES PRESERVED` and their host-directed direct-flash operation
`UNSUPPORTED`. This does not reject the package: generic request-driven OTA can
preserve and serve opaque bytes after separate target/protocol preflight. The UI
does not infer a firmware role, flash destination, device compatibility, order,
procedure, authority or successful installation.

Every new inspection result clears component selection, list offset, selected
detail field, overview offset and expanded-text scroll. Failure and cancellation
also clear them. If records become unavailable,
the count exceeds the presenter's fixed capacity, or a selected record/detail is
no longer accessible, normalization returns to a safe PARTS result and clears
stale component state. Rendering checks every `ComponentAccessStatus` and never
uses a row after a non-OK result.

Malformed expanded-field state closes the expansion before clamping an invalid
component or field index, so stale text cannot be replaced silently by another
record's content. Missing models recover to metadata; unavailable records recover
to bounded PARTS findings. Result replacement, cancellation and failure always
close an expanded field.

Phase 4.7-F hardening also normalizes malformed live-view, section, selection and
detail-return state before navigation. Invalid component state without a current
presenter model returns to metadata, preserving an Esc path back to the browser;
with a valid model it returns to bounded findings. Regression coverage exercises
replacement by success, cancellation, malformed input, read failure and
unsupported input, including replacement while the list or detail view is open.

Inspector typography uses independently generated Barlow Semi Condensed
SemiBold assets:

- headings and emphasized safety status: native 18 px, 22 px line height;
- rows, details, badges and footer hints: native 15 px, 18 px line height;
- printable ASCII only, proportional advances, sparse whole-pixel kerning and
  packed 4-bit grayscale antialiasing;
- native proportional spacing for headings and data rows, with approximately
  one-pixel tracking reserved for short uppercase badges/status labels.

`src/ui_typography.cpp` performs bounded glyph lookup, measurement, clipping,
RGB565 alpha blending and ellipsis without runtime font parsing, heap allocation,
framebuffers, PSRAM or background tasks. Font data is immutable and flash
resident. The source TTF and OFL are retained in `third_party/barlow/`; generated
font assets remain under SIL OFL 1.1 rather than the repository's MIT licence.
The macOS generator normalizes CoreGraphics' bitmap scanlines into the top-down
row order consumed by the firmware renderer. Host tests check asymmetric `F`,
`P` and `L` coverage so vertically inverted generated assets are rejected.

The RGB565 colour constants are:

| Use | Value |
|---|---|
| Near-black background | `0x0000` |
| Dark panel | `0x0841` |
| Selected row | `0x10A2` |
| Thin separators | `0x2945` |
| Cyan selection marker | `ui::CYAN` = `0x065F` |
| Primary text | `0xEF7D` |
| Muted text | `0x8C51` |
| Warning | `ui::YELLOW` = `0xFEA1` |
| Error/blocked | `ui::RED` = `0xF9C6` |
| Verified success | `ui::GREEN` = `0x2F2D` |

Headers start at `(6,0)`. The optional page indicator is right-aligned at
`(234,2)`. Footer hints are centered in y 117–134.

## State model and safety boundary

The hardware-independent browser and live state transitions use fixed-size
values only. No heap allocation, PSRAM, framebuffer or input-sized collection is
introduced. `executable_action_count()` is compile-time zero. The public state
has no execute or flash member, callback, file handle, stream, target connection,
plan or backend reference.

The SD selection path calls only `sd_mount_read_only_status()`, the catalog,
`sdreadonly::SdFileStream`, `sdreadonly::inspect_file()` and the portable
inspection/FWSC/profile-recognition dependencies. It does not call recipe
validation, preflight, flash write/erase, package building, network, USB host,
MIDI soft-key, backup, restore, reset or bootloader code.

Mutable UI state remains bounded: one static catalog reused for the active
category/page, small fixed per-category cursor/selection/report state, one static inspection
workspace, one static result, one copied selected metadata record, one three-pointer
presenter model, one on-demand presenter row, small lifecycle scalars and fixed
wrapping/render buffers. No file remains open after service completion.
Phase 4.7-E added the component list/detail views and three `uint8_t` state fields.
Phase 4.7-G adds one live-view enum value and one `uint8_t` field for the selected
Component Detail row; the existing `uint16_t detail_scroll` is reused for expanded
field text. It adds no static
component copy, heap allocation, SD read, parser pass, CRC pass, framebuffer or
background task. Exact `sizeof(LiveState)` and linked resource changes remain
external host/build measurements.
The Barlow bitmap, glyph and kerning tables, labels and detail strings
are immutable and consume flash. The generated bitmap payload is 3,273 bytes at
15 px plus 4,501 bytes at 18 px before glyph/kerning metadata and compiler
alignment. Exact linked flash/RAM deltas require the external Cardputer build.

## Host tests

`tests/inspector_ui_test.cpp` covers shared catalogue filtering and dispatch,
independent FWSC/BIN/UFW-other scans, displacement by more than 48 backup and
unrelated files, forward/reverse capacity pages, larger inspectable FWSC files,
category switching, key-4/Esc cancellation, browser navigation and bounds,
file-detail and inspection actions, selection and
scroll preservation, empty directories, every modern result classification,
five-section navigation, unknown compatibility, complete Technical evidence,
long filename/path wrapping, measured action/title fit, Esc return, verified
component-browser entry/unavailability, single and exact 32-component bounds,
list selection/window scrolling, Enter expansion and exact content selection for
all 12 detail rows, measured full-value wrapping, expanded scroll bounds, nested
Esc restoration, repeated boundary keys, malformed-state normalization, types 101/102,
invalid-result recovery, reset on success/cancellation/malformed/read-failure/
unsupported replacement, duplicate and long names, physical-arrow normalization,
glyph lookup, proportional and kerned width measurement, 4-bit RGB565 blending,
renderer clipping, measured ellipsis and absence of executable actions.
Presenter tests additionally cover empty and unterminated
names, maximum integer metadata, CRC16 endpoints and stale-row clearing for every
non-success access path that receives an output row.

Run externally from the repository root:

```sh
CXX=/usr/bin/clang++ sh tests/run_inspector_ui_tests.sh
CXX=/usr/bin/clang++ sh tests/run_inspection_presenter_tests.sh
CXX=/usr/bin/clang++ sh tests/run_inspection_service_tests.sh
CXX=/usr/bin/clang++ sh tests/run_home_ui_tests.sh
CXX=/usr/bin/clang++ sh tests/run_development_build_tests.sh
pio run -e cardputer-adv
sh scripts/update-ai-context.sh
```

The tests and Cardputer build were not run inside the coding environment.

## Known limitations and next-task boundary

- Phase 4.7-F passed the externally reported 244 host tests and physical
  regression baseline. Phase 4.7-G host tests, Cardputer ADV build/resource
  measurements and physical expanded-field acceptance remain external.
- Inspector remains read-only and presents live SD selections, including
  unsupported and unknown files, without installation authority.
- Physical Phase 4.7-G validation must confirm expanded-field readability,
  wrapping, footer fit, key ergonomics, scroll indicators, state restoration and
  flicker on the 240 × 135 Cardputer ADV display.
- FM1PKG remains signature detection only; full package inspection is unsupported.
- Presenter values remain bounded by the existing fixed `Row` contract. Technical
  preserves all evidence available through that contract but cannot recover source
  text already truncated before presentation.
- Display fit, colour appearance, keyboard ergonomics and flicker require
  physical Cardputer ADV review.
- Exact Phase 4.7-G `LiveState`, stack, linked RAM and flash deltas have not been
  measured externally.
- Task 004D-UI-B real artifact/recognition/preflight integration has not started.
- UI-02B-B/C Home display fit, colours, keyboard ergonomics, help scrolling and
  flicker have not yet been physically validated.

## UI-02B-B Home foundations

The Home renderer uses the existing Barlow 18 px title and 15 px label/status/
footer assets through `ui_typography`. It has a 24 px header, two rows of
113 × 41 px cards, and a 19 px footer. The selected card uses the shared cyan
accent, one thin outline and a leading marker; Rescue does not use decorative
red.

Home-local controls are `;` Up, `.` Down, `,` Left, `/` Right, normalized Fn
arrows, Enter/G0 Select and number shortcuts `1`–`4`. Boundaries do not wrap.
Legacy W/K, S/J/Space, A/H and D/L aliases remain as directional controls. No
punctuation handling changed outside Home.

## UI-02B-C contextual Home help

`src/help_ui.h` and `src/help_ui.cpp` provide a bounded read-only help viewer.
Home and the Advanced menu map lower-case `i` (the value returned for either
physical `I` case) to a help effect without changing the highlighted item or returning an action. The
viewer maps `I` and Esc to Close, `;` and normalized Fn Up to scroll Up, and `.`
and normalized Fn Down to scroll Down. Closing waits for key release and Home is
redrawn with the original selection, preventing the closing key from activating
a Home action.

The four immutable topics describe Wi-Fi Hub, SD Flash, Rescue and Advanced.
They explicitly separate catalog selection from compatibility/authority, avoid
promising unknown-device support, warn that Rescue can erase firmware/settings/
presets, and identify the Inspector's current demonstration boundary. Help has
no callbacks, firmware actions, network access or SD writes.

Body text is wrapped using Barlow 15 proportional pixel measurements into a
fixed `24 × 64` character line store. Five whole lines are visible, scrolling is
bounded, and cyan triangles indicate hidden text above or below. Help remains
unavailable inside Advanced operations, the SD browser, Inspector, text entry,
communication, backup, download, flashing, recovery, confirmations and
error/restart screens. UI-02B-E separately adds Help to the three idle Hub
navigation contexts only.

## UI-02B-D Advanced menu

The Advanced menu now uses Barlow 18 for its title and Barlow 15 for four visible
rows, the `n/9` position indicator and footer. Rows have a 22-pixel pitch,
measured ellipsis, thin separators, a dark selected fill and cyan leading marker.
The list scrolls only when needed to retain selection visibility; cyan triangles
show hidden rows above or below. Selection and first-visible-row state survive
help and child operations that return to the menu.

Advanced-local navigation is `;`/Fn Up/K for Previous and `.`/Fn Down/J for
Next, without wrapping. Comma, slash and normalized Fn Left/Right are no-ops.
Enter/G0 selects, Esc returns Home and `I` opens contextual help. Existing M, F,
W, H, P and T operation shortcuts remain. The former direct `I = Inspector`
shortcut is removed; Inspector remains the eighth entry and opens with Enter.

Nine static help topics describe USB Key, USB-MIDI, SD Flash, Wi-Fi Hub, PC
Handoff, Pin Test, Pulse Test, Inspector and Home. They preserve the verified
connection-state distinctions and unplugged diagnostic precautions, retain
flashing checks/warnings, separate inspection results from authority, and state
that both SD inspection and the separate fictional demo remain read-only. The
shared viewer now also accepts an explicitly supplied immutable topic; it still
has no callback or operational action model.

Run the UI-02B host checks externally from the repository root:

```sh
CXX=/usr/bin/clang++ sh tests/run_help_ui_tests.sh
CXX=/usr/bin/clang++ sh tests/run_home_ui_tests.sh
CXX=/usr/bin/clang++ sh tests/run_advanced_ui_tests.sh
CXX=/usr/bin/clang++ sh tests/run_inspector_ui_tests.sh
```

These tests and the Cardputer ADV build were not run inside the coding
environment.

## UI-02B-E Wi-Fi Firmware Hub readability

The existing Hub catalog, filtering, search data, network requests, downloads,
SD writes, SHA-256 verification and flasher handoff are unchanged. UI-02B-E
modifies only the three idle navigation presentations: categories, browser and
firmware details. Catalog metadata still does not establish compatibility or
installation authority.

The category screen retains its existing six-item order and 3 × 2 card layout:
All, Synth, Groove, Drums, Tracker and Chords+. The vector category artwork is
not replaced or regenerated. Its per-card preview is reduced from **24 × 20**
to **20 × 16 pixels**, preserving the existing drawing routine and aspect. Card
labels and counts use Barlow 15. The card size remains 74 × 43 pixels.

The former browser split screen used nine 11-pixel Font0 rows in a 109-pixel
list pane plus a 46 × 36 live preview. That width could not accommodate readable
Barlow names, so the approved full-width fallback is used. The browser now shows
four 22-pixel rows. The selected firmware name uses Barlow 18; other names use
Barlow 15. Selection uses a dark fill and category-coloured leading marker,
with thin separators and cyan overflow triangles. Firmware order, category
filtering, search results, selected entry identity and Enter-to-detail behavior
remain unchanged. Category artwork is shown on the detail screen rather than
duplicated in the browser.

The detail preview is reduced from **78 × 56** to **34 × 24 pixels**. The
firmware name uses Barlow 18; version/author, metadata and description use
Barlow 15. Metadata uses human-readable category names and spaced file units,
for example `Groovebox   595 KB`. Since the generated Barlow assets contain
printable ASCII only, the rating star is drawn with existing line primitives
and followed by the unchanged catalog count. Missing metadata is omitted rather
than replaced. If the actual category, size, rating and chip tag cannot fit one
line, the chip tag moves to a second line instead of shrinking or silently
truncating a value.

Descriptions are wrapped by proportional Barlow pixel measurement. Rendering
scans the complete stored catalog description on demand into a fixed temporary
line buffer; it does not copy descriptions into the help viewer's 24-line store
and introduces no arbitrary UI line limit. Two or three whole lines are visible
depending on metadata fit. Scrolling is bounded to the real measured line count,
clipped above the footer, and cyan triangles indicate hidden lines.

Hub-local controls are:

| Context | Controls |
|---|---|
| Categories | `;`/Fn Up/K Up, `.`/Fn Down/J/S Down, `,`/Fn Left/A/H Left, `/`/Fn Right/D/L Right, Enter/G0 open, C chip filter, U update, W Wi-Fi setup, I help, Esc Home |
| Browser | `;`/Fn Up/K previous, `.`/Fn Down/J next, Enter/G0 details, S search, C chip filter, U update, I help, Esc categories; Left/Right are no-ops |
| Details | `;`/Fn Up/K description up, `.`/Fn Down/J description down, Enter/G0 existing download action, I help, Esc browser; Left/Right are no-ops |

The browser's former `/` search shortcut is removed so slash remains the local
Right direction; literal slash remains available in text entry. `S` now opens
search only from the idle browser. The category menu's legacy `W` conflict is
fixed: W reaches the existing Wi-Fi setup action and is no longer consumed by
Up navigation. No global key mapping changed.

Three immutable Hub help topics use the shared `help_ui` viewer. Help is
available only on categories, browser and details. Closing with I or Esc redraws
the same category, browser selection/window or description offset. Help exposes
no download or firmware action. It remains unavailable in credential/search
text entry, requests, downloads, SD writes, flashing, confirmations and errors.

Run the focused Hub checks externally from the repository root:

```sh
CXX=/usr/bin/clang++ sh tests/run_hub_ui_tests.sh
CXX=/usr/bin/clang++ sh tests/run_help_ui_tests.sh
CXX=/usr/bin/clang++ sh tests/run_home_ui_tests.sh
CXX=/usr/bin/clang++ sh tests/run_advanced_ui_tests.sh
CXX=/usr/bin/clang++ sh tests/run_inspector_ui_tests.sh
pio run -e cardputer-adv
```

A successful Cardputer ADV build automatically copies the unmodified
application image from `.pio/build/cardputer-adv/firmware.bin` to
`~/Desktop/FM1-NINJA.bin`, verifies byte identity, and prints the destination
and SHA-256. The merged `firmware.factory.bin` is not used for this export.

These commands were not run in-session. Physical Cardputer ADV validation is
still required for category-label fit, browser selection readability, metadata
fallback, description clipping and bounds, footer fit, key ergonomics, help
restoration, flicker, and unchanged download/flasher transitions. UI-02B-F has
not started.

<!-- FM1-GOVERNANCE-2026-11 -->

## Hardware navigation and typography validation

Within the Firmware Inspector, unmodified punctuation keys provide one-handed navigation:

| Key | Action |
| --- | --- |
| `;` | Up |
| `.` | Down |
| `,` | Left |
| `/` | Right |
| Enter | Select |
| Esc | Back |

Fn-arrow combinations and existing compatibility aliases remain supported. These punctuation mappings are Inspector-local and must not affect text-entry contexts elsewhere.

The Barlow font generator must emit top-down bitmap rows matching the renderer. Regression tests should check asymmetric glyph orientation as well as clipping, dimensions and pixel coverage.

Physical testing is required to confirm readability, correct orientation, keyboard ergonomics and successful M5Launcher startup.

In the current PlatformIO configuration, `firmware.bin` is the application-only image and `firmware.factory.bin` is the combined image. `FM1-NINJA.bin` is an automatically verified copy of `firmware.bin`. Do not strip 64 KiB from the application image. Validate images before installation.
