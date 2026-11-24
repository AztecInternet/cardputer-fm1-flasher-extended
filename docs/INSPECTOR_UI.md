# Cardputer ADV Firmware Inspector UI shell

`src/inspector_ui.h` and `src/inspector_ui.cpp` implement Task 004D-UI-A's
read-only visual shell. The shell uses fixed demonstration data only. It does
not access SD storage, inspect an artifact, run recognition, resolve a recipe,
call preflight, connect to an FM-1 or expose a firmware operation.

## Integration and navigation

The existing four-card home screen is unchanged. **Firmware Inspector** is a
new item in the existing Advanced list, immediately before **Back to Home
menu**. The prior eight items retain their relative order and existing action
paths.

The Inspector entry menu contains:

1. **Browse Firmware** — opens a placeholder that says `SD inspection coming
   next` and explicitly says no SD file was inspected.
2. **Demo Inspection** — opens the four-section demonstration.
3. **About Inspector** — explains the read-only, demonstration-only boundary.

Inside Inspector, the physical punctuation keys work directly without Fn:
`;` moves Up, `.` moves Down, `,` moves Left and `/` moves Right. Enter selects
and Esc returns. The demonstration uses Left/Right to cycle through FILE,
IDENTITY, PARTS and SAFETY; Up/Down changes the current section's bounded
selection. Detail views use Up/Down for bounded line scrolling. Each section
retains its selection while another section is viewed.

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

The Inspector redraws only after a state transition. Its loop retains the
project's 15 ms idle delay and performs no blocking I/O.

## Native screen reconstruction

The layout targets the initialized Cardputer ADV display at **240 × 135 pixels,
landscape**. `main.cpp` selects rotation 0 and changes to rotation 1 only when
the reported width is less than the height. No claim of pixel-perfect hardware
output is made until physical validation.

Central layout constants in `src/inspector_ui.cpp` are:

| Element | Geometry |
|---|---|
| Screen | `(0,0)`, 240 × 135 |
| Header | y 0–23; separator at y 23 |
| Body | y 24–115 |
| Footer | y 116–134; separator at y 116 |
| Selectable row | x 5, width 230, height 19 |
| First row text top | y 27 |
| Row pitch | 20 pixels |
| Row label x | 10 |
| Row value x | 72 |

There are at most four primary body rows. Selected rows use a restrained dark
highlight with a two-pixel cyan leading marker rather than the previous full
white/cyan bar. One-pixel row dividers keep the data presentation compact.
Ordinary text is never horizontally scrolled. Values are shortened by measured
pixel width with a bounded ASCII ellipsis. Complete demonstration filenames and
component identifiers remain available through detail views.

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
| Warning/DEMO | `ui::YELLOW` = `0xFEA1` |
| Error/blocked | `ui::RED` = `0xF9C6` |
| Verified success (reserved; not used for demo readiness) | `ui::GREEN` = `0x2F2D` |

Headers start at `(6,0)`. The optional page indicator is right-aligned at
`(234,2)`. The outlined DEMO badge is measured from the 15 px font. Footer
hints are centered in y 117–134. The SAFETY status panel occupies `(6,29)` with
size 228 × 30 and displays **NOT EVALUATED** in red plus **No real preflight
performed** below it. Safety detail also states **Flashing: BLOCKED** and retains
**This demo cannot flash**.

## Demonstration fixture

All example evidence is centralized in the file-local immutable `DEMO` fixture
in `src/inspector_ui.cpp`. It is exposed read-only through `demo_fixture()` for
rendering and tests. It uses only conspicuous fictional identifiers:

- `TEST_PACKAGE.fwsc`;
- `TEST_COMPONENT_1` and `TEST_COMPONENT_2`;
- `TEST_DEVICE_A`.

The fixture has `demo_only == true`. It contains no real signatures, offsets,
flash destinations, compatibility statements or genuine firmware-family names.

## State model and safety boundary

The hardware-independent `State` and `transition()` functions use fixed-size
values only. No heap allocation, PSRAM, framebuffer or input-sized collection is
introduced. `executable_action_count()` is compile-time zero. The public state
has no execute or flash member, callback, file handle, stream, target connection,
plan or backend reference.

The module does not call artifact inspection, recognition, recipe validation,
preflight, SD APIs, flash write/erase, OTA, USB host, MIDI soft-key, backup,
restore, reset or bootloader code. Entering or leaving it changes only local UI
state and display contents.

Mutable UI state remains bounded: one small `State`, fixed local text buffers
(largest 48 bytes), renderer scalars and the existing keyboard-library state.
The Barlow bitmap, glyph and kerning tables, fixture, labels and detail strings
are immutable and consume flash. The generated bitmap payload is 3,273 bytes at
15 px plus 4,501 bytes at 18 px before glyph/kerning metadata and compiler
alignment. Exact linked flash/RAM deltas require the external Cardputer build.

## Host tests

`tests/inspector_ui_test.cpp` covers initial state, section navigation,
selection bounds, selection preservation, Enter detail, Esc return, component
selection, bounded detail scrolling, physical-arrow normalization, glyph lookup,
proportional and kerned width measurement, 4-bit RGB565 blending, renderer
clipping, measured ellipsis, explicit demo status and absence of executable
actions.

Run externally from the repository root:

```sh
CXX=/usr/bin/clang++ sh tests/run_inspector_ui_tests.sh
```

The tests and Cardputer build were not run inside the coding environment.

## Known limitations and next-task boundary

- Browse Firmware is intentionally a placeholder and performs no filesystem
  access.
- Every inspection result is fixed DEMO content.
- Display fit, colour appearance, keyboard ergonomics and flicker require
  physical Cardputer ADV review.
- Exact RAM, stack and flash deltas have not been measured.
- Task 004D-UI-B real artifact/recognition/preflight integration has not started.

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

In the current PlatformIO configuration, `firmware.bin` is the application-only image and `firmware.factory.bin` is the combined image. Do not strip 64 KiB from the application image. Validate images before installation.
