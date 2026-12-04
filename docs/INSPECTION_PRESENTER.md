# Phase 4.5 read-only inspection results presenter

`src/inspection_presenter.h` and `src/inspection_presenter.cpp` convert one
completed `inspection::Result` into bounded semantic rows for the live Phase 4.6
**FILE / IDENTITY / PARTS / SAFETY** Inspector sections. The module is portable
and has no Arduino, display, filesystem, SD, network, USB, device, recipe,
preflight, backup, writer, flasher or package-builder dependency.

The architecture boundary is:

```text
SD browser -> inspection service -> inspection::Result
            -> inspection_presenter::Model -> Inspector renderer
```

The presenter does not reopen or inspect files, perform recognition, modify the
result, evaluate compatibility or grant installation authority.

## API and lifetime

`inspection_presenter::make_model()` accepts a completed result and optional
non-owning filename/path pointers. `Model` retains only those pointers; the
result and source strings must outlive the model. This avoids duplicating the
approximately 1.6-1.8 KiB Phase 4.7-C result or the approximately 11 KiB SD
catalog. Exact ABI sizes remain external-validation measurements.

`row_count()` and `row_at()` expose bounded, deterministic semantic rows. A row
contains separate fixed-capacity label and value fields, an emphasis hint and a
truncation flag. Phase 4.6 renders any four-row window without pre-rendering
screens or allocating a collection proportional to content.

Phase 4.7-D adds a separate on-demand verified-component interface:

```cpp
uint8_t component_list_count(const Model &model);
ComponentAccessStatus component_list_row_at(const Model &model,
                                            uint8_t component_index, Row *out);
uint8_t component_detail_row_count(const Model &model,
                                   uint8_t component_index);
ComponentAccessStatus component_detail_row_at(const Model &model,
                                              uint8_t component_index,
                                              uint8_t row_index, Row *out);
```

`ComponentAccessStatus` distinguishes success, unavailable records,
out-of-range selection and invalid output arguments. The API reads the owned
`inspection::Result::components` array through the existing non-owning model and
formats only the requested row. It does not retain a component selection or a
formatted component cache.

The presenter has no workspace. Host tests print exact `sizeof(Model)` and
`sizeof(Row)` values; target ABI values must be recorded by external validation.
Only the caller-requested `Row` is formatted at a time.

## Sections

- **FILE** separates source name/path, byte size, content detection, structure,
  integrity, inspection completion, error category or precise structured
  diagnostic, optional read offset and an honest explanation. Extensions are
  not accepted as analysis input.
- **IDENTITY** distinguishes exact registered release, layout candidate, shared
  architecture, unknown, malformed, corrupted, unsupported and cancelled. A
  release/profile is shown only for `OUTCOME_EXACT_REGISTERED_RELEASE`.
  Layout-only family data is explicitly labelled **Candidate family**.
- **PARTS** continues to report only `inspection::Result::component_count` through
  the original section API. Phase 4.7-D does not change its two rows, section
  ordering, navigation contract or live Cardputer behavior. Component records
  are exposed only through the separate component-list/detail API for later UI
  integration.
- **SAFETY** always reports authority `NONE`, compatibility `NOT EVALUATED`,
  connected device `NOT CHECKED`, backup/preflight `NOT PERFORMED`, and no
  firmware writes performed—even for an exact registered release.

FM1PKG remains a candidate signature with full package inspection not supported
yet and integrity not verified.

For a valid FWSC containing declared component type 101 or 102, FILE presents
`Component type N: interpretation not implemented`. IDENTITY adds a bounded
`Limitation` row containing the first affected zero-based table ordinal and
declared type. When the diagnostic count is greater than one, the expanded text
states that additional components are affected rather than implying the first
entry is the only one. The IDENTITY meaning separately states that implemented
container checks and declared CRCs passed, component semantics are not
interpreted, release identity is not established, and compatibility is not
evaluated. These four distinctions fit within the bounded `Meaning` row without
source-value truncation and remain available in its Enter detail view.

This wording does not call the FWSC invalid and does not label any component
compatible, safe, installable or supported for flashing. The SAFETY section is
unchanged and installation authority remains `NONE`.

## Error wording

The presenter primarily maps existing `inspection::ErrorCategory` values and
uses the structured diagnostic only where it provides a narrower established
reason, currently unsupported component semantics. Generic
read, seek and short-read failures are presented as I/O failures, not firmware
corruption. Cancellation never becomes malformed or corrupted. The generic
malformed-header category is described as header, table or bounds validation
because the service does not publish a narrower parser error category.

## Resource and safety boundaries

- no firmware-sized allocation or collection;
- no heap allocation in presenter code;
- no copy of the inspection result or catalog;
- maximum row storage is fixed by `MAX_LABEL_LENGTH` and `MAX_VALUE_LENGTH`;
- out-of-range section/row requests fail without returning stale data;
- long values receive an explicit ASCII `...` truncation marker;
- `executable_action_count()` is compile-time zero.

## Phase 4.6 rendering

The live Cardputer UI requests only visible rows through `row_count()` and
`row_at()`. Enter opens measured wrapped detail for the selected bounded value.
If `Row::truncated` is true, the detail view explicitly labels the source value
as truncated. The UI does not reopen or reparse the file and does not duplicate
recognition/error wording.

## Component-detail presentation boundary

### Component list

`component_list_count()` returns the verified component count only when
`component_records_valid` is true and the count is within
`fw::MAX_COMPONENTS`. Each requested list row is generated on demand:

- label: `Component N`, where `N` is human-readable and begins at 1;
- value: declared name (or `(unnamed)`), declared numeric type, and zero-based
  table ordinal.

The human-readable component number and table ordinal keep entries
distinguishable even when names and types are duplicated. No 32-row formatted
array is stored.

### Component detail

Each valid component exposes 11 bounded rows:

1. human-readable component position (`N of count`);
2. zero-based table ordinal;
3. declared component index;
4. declared numeric type;
5. declared name or `(unnamed)`;
6. logical UFW offset as eight-digit hexadecimal plus decimal;
7. payload length as eight-digit hexadecimal plus decimal bytes;
8. declared CRC16 as four-digit hexadecimal;
9. calculated CRC16 as four-digit hexadecimal;
10. CRC verification status;
11. installation meaning limitation.

Declared and calculated CRCs have separate labels. CRC verification states only
that the parser's implemented declared check passed; it does not assign a role,
destination, compatibility, order or installation authority. For declared type
101 or 102, installation meaning is `NOT IMPLEMENTED OR ESTABLISHED`. Other
types remain `NOT ESTABLISHED`; no type receives inferred semantics.

When records are unavailable, the list count and detail-row count are zero and
row requests return `COMPONENT_ACCESS_RECORDS_UNAVAILABLE` after clearing the
output row. Zero-component valid results and invalid component/row indices return
`COMPONENT_ACCESS_OUT_OF_RANGE`. Stale names and CRC values are never presented.
The top-level PARTS count also fails closed: it reports verified components only
when the record set is valid and within `fw::MAX_COMPONENTS`, so a stale or
over-capacity raw count is not labelled as verified.

Phase 4.7-E integrates these APIs into the live Cardputer renderer without
changing the presenter's top-level PARTS contract. PARTS still exposes its
existing two rows through `row_count()`/`row_at()`; the UI conditionally presents
the second row as a component-browser entry only when `component_list_count()` is
nonzero. List and detail screens request visible rows on demand and retain no
formatted component cache. Installation authority remains outside the presenter
and remains `NONE`.

## Phase 4.7-D resource impact

`Model`, `Row` and `inspection::Result` are structurally unchanged by the
presenter extension. There is no new static RAM, heap allocation, firmware read,
CRC pass or SD pass. A list request uses one 24-byte label buffer, one 64-byte
summary buffer and one 18-byte bounded name copy; a detail request uses one
48-byte scalar-format buffer and, for the name row, one 18-byte bounded name
copy. The caller continues to own the single output `Row`. Exact ABI sizes are printed by
the external host test as `sizeof(Model)`, `sizeof(Row)` and `sizeof(Result)`;
they must not be reported as observed until that command is run externally.

## Host test

Run externally from the repository root:

```sh
CXX=/usr/bin/clang++ sh tests/run_inspection_presenter_tests.sh
```

The suite covers all service outcomes, raw formats, FM1PKG, identity-safety
rules, unchanged count-only PARTS, service error categories, maximum values,
long and missing source text, deterministic section scrolling, bounds and
unconditional safety wording. Phase 4.7-D adds single/multipart component lists,
ordering, human numbering, duplicate names/types, full detail formatting,
types 101/102, unavailable/reset state, zero and exact 32-component capacity,
out-of-range requests and deterministic repeated formatting. Tests and the
Cardputer ADV build were not run in the coding session.