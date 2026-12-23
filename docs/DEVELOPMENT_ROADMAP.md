# Development roadmap

## Active 9.0.0 development milestone — creator-origin catalogue foundation

**Approved 13 December 2026.** This bounded milestone begins the next major
development source while the intended first public release remains v1.0.0. It
supersedes the R1-R6 schedule only for separately approved 9.0.0 tasks. The
architecture decisions, v1.0 product choices, installation authority, package
validation, target checks and every firmware-writing safety gate remain in force.

### Current position and evidence limits

- Current implemented development source: `9.0.0-r34`.
- Public beta candidate version: `1.0.0-beta`. The Home header displays
  `1.0.0 Beta`; the internal development identifier remains separate.
- No public release or hardware validation of r34 is claimed.
- Owner-run r1 compilation recorded RAM use of 142,760 / 327,680 bytes (43.6%)
  and flash use of 1,701,331 / 3,342,336 bytes (50.9%). These are confirmed r1
  compile metrics, not r2 measurements or physical acceptance evidence.
- Owner reports successful corrected r2 Cardputer operation, including catalogue
  creation, responsive browsing and direct downloads/installations. Exact r2
  compilation resource figures and measured timings were not supplied.
- The r2 source also corrects HUB3 catalogue finalisation to use
  the temporary string file's logical write position rather than buffered filesystem
  size metadata. Catalogue failures remain visible until acknowledged, and focused
  regressions cover HUB3 string offsets, exact validation and fail-safe promotion.
  It also retains the fully validated active catalogue descriptor and a bounded
  one-byte-per-record browsing index. Category changes and the existing filter derive
  their counts and raw indices from that index; navigation reads only visible records,
  and a changed search performs one sequential record scan rather than another full
  validation. The descriptor and index are invalidated on catalogue replacement, SD
  remount/generation changes, RAM catalogue release and access failures. The development
  identifier for those corrections was `9.0.0-r2`.


### Task 9.0.0-r34 — First beta version branding

**Status: IMPLEMENTED / HOST AND PHYSICAL VALIDATION PENDING**

- Set the public application version to `1.0.0-beta` and show
  `1.0.0 Beta` on Home. Retain the internal revision in diagnostics.
- Account for the longer human-readable version in the existing Home
  header and update the focused label and geometry regression checks.
- No changes to firmware management, safety, Hub or diagnostic behaviour.

### Task 9.0.0-r33 — Bounded general diagnostic logs

**Status: IMPLEMENTED / OWNER VERIFIED ON-CARD ROTATION**

- The general diagnostic log was append-only. The owner's 23 December
  log is 1,125,520 bytes; it has no existing size or age retention limit.
- Route boot markers and normal diagnostic lines through a shared writer.
  Limit the active log to 2 MiB, rotating to `/fm1/log.previous.txt`
  before an append would exceed the limit. Keep one previous archive;
  normal combined diagnostic storage is at most 4 MiB. An existing legacy
  log already larger than 2 MiB is archived intact once rather than silently
  discarded, then replaced on the next rotation.
- Close files before remove/rename; only the reserved diagnostic log paths
  are affected. If rotation or an SD write fails, do not extend the full
  log. Console, serial and the independent latest-20 installation-attempt
  log retention remain unchanged. New rotated logs include a build marker.
- Host regressions exercise exact limits, repeated rotation, failures,
  legacy oversized input and directory protection. On 23 December the
  owner reported successful rotation and showed a 2 MB previous archive
  and a new 113-byte active log; full failure-path hardware coverage is
  not implied.

### Task 9.0.0-r32 — Responsive SD library scrolling

**Status: IMPLEMENTED / HOST AND PHYSICAL VALIDATION PENDING**

- Owner verified r31 loads successive 48-file pages; a subsequent page takes
  about two or three seconds and shows the catalogue loading screen.
- Capture one compact RAM-only session index during the existing directory
  scan. Store each exact path and size once with descriptive category and
  favourite flags. Read the Hub's cached category data once per index build;
  compute favourites using the existing exact size and digest rules.
- Reuse the r31 bounded page/view and navigation logic against the snapshot:
  page transitions and filtering need no new SD reads or loading screen.
  The counter shows the actual position and total in the current indexed view.
- The optional index is capped at 512 records and a 16 KiB path pool, with
  heap headroom checks. If unavailable, incomplete or over either bound, keep
  live r31 pagination with no loss of eligible files. Release the index when
  the browser leaves or before Raw BIN installation, and rebuild following
  deletion, explicit Raw BIN refresh/return or SD generation change. The
  snapshot never authorises installation, deletion or package identity.
- Regression checks cover both extension filters across multiple pages,
  one actual directory pass, exact counters, category conflicts, favourites,
  deletion invalidation and both overflow bounds. Timing and RAM headroom
  on actual Cardputer ADV hardware remain to be verified.
- Owner reported the indexed scrolling was much better on r32. The supplied
  23 December log confirms five consecutive r32 downloads including Guru-600,
  all with SHA-256 success; after each attempt free heap returned to 83,088
  bytes and largest block to 38,900. No progressive loss in that sequence.
  This is encouraging physical acceptance evidence, not proof that every
  intermittent failure or every hardware variant has been eliminated.

### Task 9.0.0-r31 — Full SD installer browsing

**Status: IMPLEMENTED / HOST AND PHYSICAL VALIDATION PENDING**

- Owner reproduced the SD FWSC list stopping at gabare-0.15.fwsc in both r29
  and r30 despite further files being present on the card. The installer used
  the bounded 48-entry catalogue without the existing Inspector page cursors.
- Both the FWSC and Advanced Raw BIN installers now scroll forward/reverse
  across bounded pages, with an inclusive anchor for rescans and later retry
  paths. Preserve extension/size/eligibility filters, exact selected paths,
  favourites, category hints, and existing deletion and install safety gates.
  The retained catalogue size is unchanged; no full-directory RAM allocation.
- Host regressions exercise multiple pages, mixed roots, boundary navigation,
  later retry paths, deletion/rescans and favourite filters. Owner-run tests,
  build and physical scrolling/selection/deletion checks remain required.

### Task 9.0.0-r30 — Hub HTTPS allocation failure recovery

**Status: IMPLEMENTED / HOST AND PHYSICAL VALIDATION PENDING**

- Owner's r28 log records Guru-600 1.9.0 GET failing after an authenticated
  redirect (SSL -32512; 78,272 bytes free, largest block 32,756). A subsequent
  Arctic Scream download and a later Guru-600 download succeeded. The log
  establishes allocation failure, not a confirmed leak or fragmentation cause.
- Release the preceding HTTP/TLS connection before allocating redirect scratch,
  and release scratch before opening the redirected handshake. Record free
  heap and largest block before GET, after redirect teardown and after each
  complete firmware request attempt.
- Permit at most one fresh authenticated retry of the original route for a
  pre-transfer negative GET, including memory allocation failure. Certificate
  errors, unsafe/over-limit redirects, server responses and SD/transfer/hash
  failures are not retried. No change to the trusted origins, redirect limits,
  size/SHA-256 checks, safe promotion, catalogue reservation or install gates.
- Wrap terminal transfer details within the existing screen without covering
  the name or footer. Focused host checks cover the retry policy and message fit.
  Owner must run tests/build and repeated uncached downloads on actual hardware;
  the intermittent allocation failure cannot be declared fixed by source alone.
- Owner subsequently reported all 42 focused host checks passed, successful
  compilation/export and seven or eight consecutive successful Hub downloads.
  The Guru-600 uncached retest was interrupted by the separate SD list bug;
  extended physical validation of the intermittent TLS failure remains pending.

### Task 9.0.0-r29 — Lucide category artwork and Hub tiles

**Status: IMPLEMENTED / HOST AND PHYSICAL VALIDATION PENDING**

- Replace the hand-drawn category glyphs with 14-pixel antialiased Lucide
  coverage masks, retaining row text colour, alignment and favourite star.
- Display the same icons beside counts on the six Hub category tiles.
  Chords+ uses the chord/music icon; All uses layers. Preserve generic
  inspector artwork and existing category matching, browsing and safety logic.
- Include upstream icon sources, licences and reproducible mask generator.

### Task 9.0.0-r28 — Firmware category icons

**Status: IMPLEMENTED / HOST AND PHYSICAL VALIDATION PENDING**

- Six compact original category icons (synth, groovebox, drums, tracker, chords,
  tools) plus the existing generic chip for other/unknown. The solid favourite
  star overrides the category in both Hub and SD; fixed row alignment, theme,
  right-hand labels and action bars remain unchanged.
- SD uses optional read-only cached Hub filename/size category hints, batched
  in one pass for the retained normal list and reused on filter switches.
  Ambiguous/missing/invalid hints fall back to the chip; favourites-only needs
  no lookup. No new firmware hashes, network requests, cache repairs or writes.
- Metadata hints never grant installation authority. Preserve Inspector and
  BIN browsing and all existing installer, favourites and transport behaviour.

### Task 9.0.0-r27 — Favourites responsiveness

**Status: IMPLEMENTED / HOST AND PHYSICAL VALIDATION PENDING**

- Reuse the existing animated catalogue Please Wait screen for SD list loading,
  filtering, rescans and favourite changes, and Hub favourite changes. Service
  the animation during actual reads; no artificial hold.
- Sequential mbedTLS SHA-256 for SD browsing, with an optional bounded 48-entry
  digest cache scoped to the mounted browser session. Exact path/size/generation
  lookup, cleared on deletion attempts or browser exit; explicit favourite
  changes rehash their selected file. Cache is only a browsing hint and never
  participates in installation validation. Allocation failure retains reads.
- Hub uses an optional one-byte-per-record candidate bucket to avoid scanning
  the entire catalogue on favourite changes; full SHA-256 matching still
  determines favourite status, including duplicate entries and collisions.
- Preserve existing storage formats, filters and all installation safeguards.
  Category icons deferred to a following revision.

### Task 9.0.0-r26 — Shared SD and Firmware Hub favourites

**Status: IMPLEMENTED / HOST AND PHYSICAL VALIDATION PENDING**

- Share the existing 32 NVS slots by exact package size and SHA-256, retaining
  the r25 record layout and existing favourites. Hub favourites need no download.
  SD matches actual bytes, including renamed files, hashing only matching-size
  candidates on catalogue scans or explicit toggle; never hash on each redraw.
- Hub rows reserve a fixed star cell and retain category / On SD labels.
  F toggles; browser Options offers Search, Favourite/Unfavourite and
  Favourites Only/Show All. S still searches. Sort By offers Favourites
  as a view filter without changing the underlying sort ordering.
- Favourites intersect existing category, search and installable filters; the
  favourite-only view resets when entering Hub. Different versions do not
  inherit stars unless the exact bytes match; no catalogue filename matching.
- One favourite bit in the existing browse index, no cache format change,
  no network operation for toggling, and no installation or deletion authority.
- Category icons remain deferred to a later revision.

### Task 9.0.0-r25 — SD firmware favourites

**Status: IMPLEMENTED / HOST AND PHYSICAL VALIDATION PENDING**

- SD FWSC browser: F toggles favourites; Options provides File Details,
  Favourite/Unfavourite and Favourites Only/Show All, including empty-filter recovery.
- Filled star replaces the chip in the existing icon cell and uses the row foreground.
- Up to 32 records in separate Cardputer NVS storage; path and size are browsing
  hints, SHA-256 is recorded when saving. No identity or installation authority
  follows from favourite status. No automatic rename or cross-catalogue matching.
- Filter before the existing catalogue capacity limit; default browsing remains
  unchanged. Missing files are not displayed; each new browser starts unfiltered.
- Firmware Hub favourites and category icons are deferred to separate tasks.
  Preserve Inspector, BIN browsing, file deletion and all installation gates.

### Task 9.0.0-r24 — Permanent catalogue test fixture

- Retain the verified 13 December catalogue in tests/fixtures.
- Remove dependence on temporary macOS files.
- No firmware functionality changes.

### Task 9.0.0-r23 — Arduino copyright notice

**Status: IMPLEMENTED / HOST AND PHYSICAL VALIDATION PENDING**

- Add the verified Arduino Team copyright, LGPL-2.1-or-later identifier and
  reference to the full LGPL licence in the release downloads to the existing
  Licence & Copyright document. Preserve all existing attribution and MIT terms.
- Retain the existing document viewer, typography, navigation and installer.
  Extend the existing notice and full-document wrapping regression.
- Release packaging, remaining SDK notices and corresponding-source/rebuild
  validation remain separate distribution checks.

### Task 9.0.0-r22 — Copyright presentation correction

**Status: IMPLEMENTED / HOST AND PHYSICAL VALIDATION PENDING**

- Present Paul Randall's FM-1 Ninja copyright first, with original and inherited
  copyright notices separately identified and retained. Keep MIT terms unchanged.
- No layout, navigation or installer changes.

### Task 9.0.0-r21 — About, credits and licensing

**Status: IMPLEMENTED / HOST AND PHYSICAL VALIDATION PENDING**

- Add offline About & Credits and Licence & Copyright screens to Advanced.
  Reuse the Help viewer and existing typography; longer documents have their
  own bounded temporary buffer. Preserve menu order, shortcuts and operations.
- Retain inherited licence notices, credit contributors, and include Barlow OFL
  and repository notices in release assets. Exact linked dependency notices
  and applicable source-distribution obligations must be verified against the
  actual public-release build before distribution.
- Owner reports r20 host tests, build, DUB-1, Niagara Drift, Felucca, Spampy and
  Open-to-DUB migration passed. Incoming Open installation remains untested.

### Task 9.0.0-r20 — Correct version-encoded community FWSC classification

**Status: IMPLEMENTED / HOST AND PHYSICAL VALIDATION PENDING**

- Stop treating every `FM-1_8` identity followed by six decimal digits as
  official Open firmware. Confirmed community releases DUB-1 1.6.2
  (`FM-1_8010602`) and Niagara Drift 0.5 (`FM-1_8000500`) now use the existing
  generic `FM-1_<digits>` community classification. Exact `FM1_OFFICIAL_OPEN`
  retains the Open classification and its build-identifier requirements.
- Retain the existing bounded community rule that permits fewer than 32 omitted
  terminal stored-alignment bytes only after the complete CRC-covered component
  payload fits. Do not synthesize padding or expand the logical package. Existing
  checksum, component-range, source-revision, package-read, target, USB, transport
  and hardware safety checks are unchanged.
- Focused host regressions cover the affected 29-byte and 3-byte omissions,
  physically present padding, the 31-byte acceptance boundary, 32-byte rejection,
  exact Open strictness, community classification, migration selection and package
  read bounds. Existing Felucca reference-fixture coverage remains in place;
  DUB-1, Niagara Drift and Spampy physical installation still require owner testing
  with the actual packages and FM-1 hardware.

### Task 9.0.0-r19 — Return to SD after Hub connection timeout

**Status: IMPLEMENTED / PHYSICAL VALIDATION PENDING**

- Owner reports the r18 timeout Details message works. On BACK from that
  specific pre-write USB connection timeout following a Hub-origin selection,
  retain the USB-reset restart but open the SD firmware browser instead of Hub
  categories. Highlight the exact saved path when present, including when the
  bounded list is full. The one-shot boot request is ignored on power-on and
  cleared after consumption. No network request or automatic installation.
- Successful installs, deliberate cancellation, other failures and download-only
  navigation remain unchanged. A new selection uses normal package and target
  checks. No changes to USB transport or installation authority.

### Task 9.0.0-r18 — Concise timeout screen and full Details guidance

**Status: IMPLEMENTED / PHYSICAL VALIDATION PENDING**

- The USB connection timeout screen now displays two short lines, directing
  the musician to Details. Details displays the owner's complete explanation,
  with the catalogue/profile firmware name when known, or filename otherwise.
  Word-wrap to the actual Details width and retain four visible scrollable rows.
- No changes to timeout detection, USB handling, navigation or write authority.

### Task 9.0.0-r17 — Explain connection timeout and saved firmware

**Status: IMPLEMENTED / PHYSICAL VALIDATION PENDING**

- When the USB device connection wait expires, explain that the selected firmware
  remains on SD, was not installed, and can be reopened via Install Firmware > SD
  Card. Keep the name visible and the four body lines above the action bar.
- Other identity and compatibility failures retain their distinct guidance.
  No installation authority, USB or navigation changes.

### Task 9.0.0-r16 — Installation preparation failure screens

**Status: IMPLEMENTED / PHYSICAL VALIDATION PENDING**

- Owner observed misleading blocked/invalid-package wording after a missing FM-1
  connection and a clipped fifth row in Details. Present missing identity,
  unsuccessful target checks and unavailable installation selection separately.
- Confirm no changes were made only on the pre-installation failure screen;
  preserve the existing gates and technical operation logs. Four complete rows
  fit above the footer; shorten Details titles. No write or transport changes.

### Task 9.0.0-r15 — Final wording and Help polish

**Status: IMPLEMENTED / PHYSICAL VALIDATION PENDING**

- Simplify file-check, connection, confirmation and progress wording while
  retaining every installation gate, stage, action and warning. Show the
  firmware filename on confirmation; technical identity and mode remain in Details.
- Fit the confirmation safety messages and Inspector Help beside navigation
  arrows. Retain Settings with the orange/teal theme and Hub Options guidance.
- Hide zero star counts and chip abbreviations in Hub details without changing
  compatibility checks. Update ordinary contextual Help and open the Options
  Help from Options. No acquisition, write, backup or recovery logic changes.
- Owner acceptance on the Cardputer is required before release-candidate work.

### Task 9.0.0-r14 — Return to Firmware Hub after acquisition or installation

**Status: OWNER REPORTED 9/9 PHYSICAL NAVIGATION CHECKS PASSED**

- Owner reports 21/21 fresh r13 downloads passed (19 creator routes, JamesOS
  and KAWA), followed by commit/push.
- A newly verified download stays on its completion screen with BACK and
  INSTALL. BACK preserves the active list/search/selection and avoids USB
  preparation or restarting. Cached packages retain the existing direct
  preparation flow. INSTALL checks the saved file again before existing
  validation, target checks and confirmation. No write-authority changes.
- The necessary USB-reset restart after Hub-origin installation preparation
  or terminal results now returns to Hub categories. No catalogue request on
  resume, no automatic installation. Ordinary power-on, SD and Advanced
  destinations remain unchanged. Owner reports all nine physical navigation checks
  passed, followed by commit/push.

### Task 9.0.0-r13 — Audited creator-origin paths and bounded fallback

**Status: OWNER REPORTED SUCCESSFUL HARDWARE DOWNLOADS**

- Owner reports successful r11 compilation (RAM 146,248 / 327,680 bytes, flash
  1,752,787 / 3,342,336 bytes) and six successful uncached release-tag downloads.
- Owner's Mac audits on 15 December matched 21 of the remaining 22 catalogue
  packages to creator-hosted files by exact size and SHA-256. Exclude FMDj and
  InfeKt-FM1 (additional developer-installer steps) and JIANT FM (hash mismatch).
- A bounded read-only table of 19 audited creator paths is matched by repository.
  The original URLs remain available for exact audited packages. Later versions
  use the same fixed path or bounded version/filename patterns, verified against
  the current catalogue size and SHA-256, never the old digest. Established
  GitHub release-tag patterns can resolve renamed release assets. PULHRA's later
  version path assumes its build file remains available on the default branch;
  the audited version retains its proven commit-specific URL. These are download
  candidates, not proof that future releases will retain the same layout.
- Cache-first. Then a numeric asset ID, a supplied release tag, a known creator
  URL, and (for known GitHub release layouts) an inferred tag if distinct. Only
  missing files, complete size/digest mismatches, or an exact tag with no matching
  asset advance to another route. TLS/redirect errors, rate limits, malformed or
  ambiguous metadata, interrupted transfers and SD failures stop. Numeric assets
  and release tags are not repeated within the fallback sequence. No runtime
  website scraping or arbitrary URL trust. Unknown creator layouts remain manual
  without standard asset/tag metadata. Original binary URL metadata from the Hub
  could expand automatic coverage without additional rules.
- The same cache-first downloader uses authenticated HTTPS, no redirects for
  repository/Pages files, and only the existing release-asset host for redirects
  from audited GitHub release links. Existing size/hash, SD promotion and OTA
  validation are unchanged. No cache schema or catalogue-request policy changes.
- Saved catalogue: 471/474 potential direct download candidates, three manual or
  specialist routes. This is acquisition coverage, not universal physical OTA
  compatibility. Host tests and prior Mac downloads do not prove Cardputer TLS,
  redirect or installation behaviour; verify representative fresh downloads from
  each route and existing asset/tag paths before committing. Future-version URL
  generation and fallback ordering have synthetic host regression coverage, not
  live future-release or controlled hardware fallback acceptance. This correction
  uses the next numeric revision (r13) to preserve the build identifier policy.

### Task 9.0.0-r11 — Resolve missing GitHub asset IDs by release tag

**Status: OWNER REPORTED SUCCESSFUL HARDWARE DOWNLOADS**

- Owner reports r10 commit/push. Retain cache-first acquisition; existing asset IDs
  use the unchanged binary API. For entries with no asset ID, use the retained
  repository and exact safe release tag; no hardcoded firmware mappings.
- Six additional candidates (452/474 in the saved 13 December catalogue) become
  eligible in the SD and RAM browse indexes without network requests during browsing.
  Existing HUB3 cache needs no refresh. Unsupported tag path forms remain manual.
- Only on a cache miss, request GitHub's authenticated release-by-tag JSON endpoint.
  No redirects on this metadata request. Parse complete JSON in a bounded stream
  (64 KiB maximum, 512-byte input window, 25-second body deadline, bounded nesting).
  Match exact tag, uploaded FWSC asset, expected size and supplied SHA-256 digest
  where available; prefer a unique digest match, otherwise require a unique
  candidate without a digest. Reject ambiguous, malformed or truncated responses.
  No guessed filenames or URLs from JSON. Close TLS before the existing binary
  acquisition, which verifies exact bytes and SHA-256 before installer handoff.
- No catalogue update policy, cache layout, stack allocation, flash authority,
  or alternative download source changes. Local cached packages still work offline.
- Host fixture and synthetic resolver tests are not proof of live GitHub responses
  or Cardputer operation. Subsequent owner report confirms all six uncached
  tag-only downloads passed, including PIGEON and K-WASUB.

### Task 9.0.0-r10 — Catalogue request etiquette and attribution

**Status: IMPLEMENTED / PHYSICAL VALIDATION PENDING**

- Owner reports r9 physical acceptance and commit/push.
- All catalogue entry points share a rolling 24-hour attempt gate. Save the
  UTC attempt timestamp to device NVS before sending a catalogue request;
  failures count, and missing/invalid time or failed persistence cannot bypass
  the gate. When a valid clock permits an early denial, no Wi-Fi setup is
  needed. A cold boot may need network time before deciding. Existing cached
  browsing is unaffected by a denied attempt. No-SD RAM cache cannot survive
  power loss; it may remain empty until the next allowed catalogue request.
- Show the next eligible local day and time (rounded up to a whole minute) in
  two centred lines of identical font and colour, with a rounded-up countdown
  if the timezone is unknown. Use the fixed authenticated GeoJS single-IP
  endpoint during an existing network connection, at most once per 24 hours,
  persisting the timezone identifier and separate lookup-attempt time. Retain
  neither the IP nor coordinates; no redirects, no credentials, bounded response.
  Offline lookup uses the generated IANA 2026b timezone transition table (UTC
  2024 through 2040), including fractional offsets and daylight saving. Refresh
  the bundled rules before releases using scripts/generate-local-time-zones.py
  and current Python tzdata. Out-of-range/unknown zones use the countdown.
  GeoIP can be wrong with VPNs or travel until the next lookup. Help discloses
  GeoJS. The exact 24-hour gate, UTC clock, TLS, backup timestamps and installation
  policy are unchanged; do not claim that the catalogue is current following a
  failed attempt. Geolocation remains optional and cannot block downloads.
- Send an identifiable FM-1-Ninja User-Agent on catalogue GETs including
  allowed HTTPS redirects. Keep firmware downloads and their security unchanged.
- Credit The Firmware Hub and its address in category Help (CC BY 4.0), and
  show the retained creator name and repository address in scrollable Details.
  Preserve existing descriptions. Legacy HUB2 lacks repository information.
  Catalogue credit: [The Firmware Hub](https://thefirmwarehub.com),
  [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/); Ninja filters
  and sorts the FM-1 entries. Creator descriptions remain their own.
- Host tests cover first attempt, rolling boundary, reboots, clock rollback,
  failed persistence, wait wording and attribution. Physical validation of
  NVS/SNTP, request behavior, screen fit and offline browsing remains required.

### Task 9.0.0-r9 — Hold Up/Down to scroll

**Status: IMPLEMENTED / PHYSICAL VALIDATION PENDING**

- Existing navigation keys move one item immediately, then repeat after 500 ms
  and at 100 ms intervals while held. No catch-up burst after a slow redraw.
- Use an opt-in navigation reader in menus, firmware browsers, Wi-Fi lists,
  Inspector, Help, logs and scrollable details. Keep punctuation and Fn arrows.
  No repeat for action keys, letter shortcuts, text entry, operation polling,
  destructive confirmations or acknowledgement screens. Reset on release and
  screen-entry release waits. Move redraw-only release waits to screen entry.
- No new UI labels, settings, heap allocation or changes to installation policy.
- Host timing and key-policy regressions; compile and verify hold/release and
  ordinary single-press actions on the Cardputer.

### Task 9.0.0-r8 — Delete individual SD firmware packages

**Status: OWNER-REPORTED PHYSICAL ACCEPTANCE**

- Explicit housekeeping in SD Install Details (6 DELETE), and Hub Details
  (5 DELETE for a matching local file; 6 remains OPEN). Help remains on i.
  The shared confirmation uses existing Ninja presentation, the exact filename,
  4 CANCEL and 6 DELETE; long filenames can be scrolled before confirming.
- Only a selected regular FWSC in the three existing library roots may be
  removed. Recheck filename, size and mount generation before removal. No
  automatic deletion, directory removal, backup deletion or FM-1 writes.
  Inspector and raw BIN Details remain read-only. Return to the refreshed
  library after a delete attempt; Hub rebuilds the local availability index
  so duplicate references and counts are accurate. A failure remains visible.
- Host checks cover path scope, confirmation keys, layout, adapter rejection
  on size/mount change, failed removal and individual version selection.
  Actual SD behavior and hardware presentation remain to be validated.
- Owner reports successful r7 operation and commit/push.

### Task 9.0.0-r7 — Hub list loading feedback and bounded metadata reads

**Status: OWNER-REPORTED PHYSICAL ACCEPTANCE**

- Owner reports a roughly five-second delay entering Hub with r6. Preserve fresh
  validation and local SD availability discovery at entry, rather than retaining
  potentially stale indexes across storage/library changes.
- Show the existing orange/teal instrument header, Barlow loading message,
  moving indeterminate progress bar and PLEASE WAIT footer immediately before
  establishing a new catalogue view. Service the bar during bounded string,
  directory, record and sort-key reads. Ordinary category navigation does not
  draw the waiting screen. No added delay or network requests.
- Use a 1 KiB repository read window during full catalogue discovery to reduce
  string-pool seek/refill overhead; retain the 256-byte window for individual
  selections. No change to offset validation, file checks, catalogue format or
  persistent allocations. Log the two load-stage durations to the existing log.
- Host regression measures repository window reads against the 474-entry fixture
  and checks scanner geometry, timing and string-pool servicing. Physical load
  time and responsiveness remain owner checks; blocking SD calls cannot be
  animated until they return. Firmware deletion is a separate task, not included.

### Task 9.0.0-r6 — Show locally available firmware in Hub

**Status: IMPLEMENTED / VALIDATION PENDING**

- Show On SD in the existing right-hand list column when the current catalogue
  package's expected filename and size match a regular file in `/fm1/firmware`.
  This is a candidate indicator, not proof of matching SHA-256. Uncached entries
  retain their category or Manual install label. Reuse a spare bit in the
  existing one-byte browsing index; no new persistent storage or heap allocation.
- Enumerate the local library once when establishing a HUB3 browse index. A
  temporary 128-byte size prefilter avoids probing hundreds of absent packages;
  every indicated package still requires an exact filename and size check.
  Preserve exact checks for local-only entries and legacy HUB2. No extra SD
  operations during redraws, sorting, filtering or category navigation.
- Refresh the selected row after successful verified acquisition, including
  when installation is cancelled. Clear the hint after failed acquisition or
  failed local-only hash verification. Scope updates to the current SD index
  generation. Hub re-entry and catalogue/storage changes rebuild the index.
- Existing cache-first size/SHA-256 checks and installation authority are unchanged.
  Test correct and older files, wrong sizes, cached manual entries, same-size
  corruption, new downloads, re-entry, and normal speed on the Cardputer.
- Owner reports successful r5 operation and commit/push. No measured hardware
  timings or exact compilation figures were supplied.

### Task 9.0.0-r5 — Direct search and contextual sorted lists

**Status: OWNER-REPORTED PHYSICAL ACCEPTANCE**

- Submitting a nonempty search from Options, the category shortcut or a browser
  goes directly to the All-category matching list. Editing a search stays in
  the same browser loop; Back returns to the category grid. Cancellation keeps
  the query and current selection; empty submission clears and returns to the grid.
- Search matches the existing fields plus package basename and version. The
  existing query-match flags, availability filter and sorted order remain in use.
- Confirming a sort returns to the six-category grid; cancelling or failing to
  sort returns to Options. The active query, if any, remains active until cleared.
- Browser headers identify category and selected sort (e.g. Synths Most Installed,
  Groove Trending). Search titles identify the query instead. Existing Barlow
  fonts and battery geometry are preserved, and the position counter is retained
  when there is room for the whole title. No new catalogue or heap allocation.
- Host regressions cover query outcomes, matching and actual-font title widths;
  physical navigation, responsiveness and compilation remain owner checks.
- No changes to download, cache trust, installation or sorting algorithm.

### Task 9.0.0-r4 — Persistent catalogue sorting

**Status: IMPLEMENTED / PHYSICAL VALIDATION PENDING**

- Add Sort By in Hub Options; the current order is displayed in the row and a
  check mark identifies it in the five-choice menu. Default Recently Updated;
  also offer Most Installed, Trending (7 Days), New to the Hub and A-Z.
- Persist the selected mode in Preferences (`fm1hub/sort_order`). Invalid
  preference values use the default. No network requests or catalogue refresh
  are required to change sort mode.
- Numeric modes use retained published UTC, installs, installs7 and added days
  respectively. Known zero sorts above missing values. A-Z compares ASCII names
  case-insensitively. Ties retain original catalogue order. Legacy HUB2 numeric
  modes retain catalogue order because these metadata fields are absent.
- One bounded raw-index order (2,052 bytes including state) is reused for all
  categories, search results and Installable Only filtering. Build once per
  validated catalogue session or changed sort, using a sequential record scan
  and temporary keys (8 bytes per record for numeric modes, 32 for A-Z).
  Scratch keys are released before returning, never retained during networking.
  Invalidate the order with the browsing index; preserve the previous order on
  allocation failure when changing modes. If initial allocation fails, notify
  the user and browse in catalogue order rather than block access.
- Host regressions exercise all modes on the complete 474-entry fixture,
  missing/zero values, stable ties, failed reads, maximum capacity, filtered
  views and menu labels/navigation. Compilation and physical preference,
  responsiveness, memory and selection/download checks remain required.
- No change to HUB2/HUB3 layouts, download security, compatibility or installer
  handoff. Direct search navigation and future acquisition modes remain separate.
  Top Rated remains deferred because GitHub stars are not user ratings.

### Task 9.0.0-r3 — Installable Only browsing preference

**Status: OWNER-REPORTED PHYSICAL ACCEPTANCE**

Owner reports the r3 patch worked perfectly and approved the commit. Individual
physical test measurements were not supplied.

- Owner reports the corrected r2 catalogue/navigation is fast and JamesOS, Felucca
  and Miku-FM have been successfully downloaded and installed. No measured r2
  timings or compile resource figures are supplied.
- Replace the chip-based NEW/ALL filter with a persistent Installable Only
  checkbox, default on. Retain the C shortcut; no change to installer compatibility.
- Reuse the existing one-byte index. Determine direct acquisition from validated
  repository/asset metadata and safe filename; read repositories through a bounded
  256-byte window. Local-only entries with matching filename/size remain candidates;
  verify their full SHA-256 before offering Open and again before installer handoff.
- Unticking reveals informational entries marked Manual install, with descriptions,
  developer/SD guidance and no Open action. No new cache format or heap allocation.
- Sorting, direct search navigation, release-tag resolution and alternative sources
  remain separate tasks. The original provisional r3 tag task is deferred to a
  later revision number to distinguish this independently testable build from r2.
- Owner validation: default/persistent checkbox, all categories and search counts,
  manual-entry action gating, valid/corrupt local packages, responsiveness, existing
  direct downloads and SD installer. Host tests do not establish physical behaviour.

### Task 9.0.0-r2 — Direct creator-origin GitHub firmware acquisition

**Status: IMPLEMENTED / VALIDATION PENDING**

Implemented bounded scope:

- Check an existing SD package against the catalogue's exact byte size and SHA-256
  before Wi-Fi, time synchronization or TLS activity. A valid cache enters the
  unchanged installer handoff without a network request.
- Retain the selected HUB3 repository and checked 64-bit asset ID before releasing
  catalogue allocations, then request
  `https://api.github.com/repos/{owner}/{repo}/releases/assets/{asset_id}` with
  `Accept: application/octet-stream`. Firmware Hub package URLs and release-tag
  resolution are not used as fallbacks.
- Follow at most three firmware redirects, separately from catalogue redirects,
  and permit only exact HTTPS `api.github.com` and
  `release-assets.githubusercontent.com` hosts. Reject credentials, explicit ports,
  fragments, malformed and unrelated URLs; release each HTTP/TLS connection before
  opening the redirected connection; preserve signed query parameters without
  logging them.
- Download into a sibling `.part`, enforce the catalogue size bound while streaming
  through the existing 2 KiB buffer, require exact final size and SHA-256, then use
  a recoverable destination/`.previous` rename sequence. Partial or invalid files
  are never dispatched to the installer.
- Keep HUB3 version and packed layouts unchanged. HUB2 retains offline browsing and
  may use an already valid cached package, but cannot start a direct download because
  it has no creator-origin metadata.
- Strictly normalize approved GitHub release/download package URLs to safe `.fwsc`
  basenames. The retained 13 December fixture now emits all 474 FM-1 entries,
  restoring Miku-FM, FM-2000, OG Synth and πToresQ.
- Add focused portable coverage for repository/API validation, trusted redirects,
  cache-first acquisition policy, unavailable/rate-limited responses, filename
  safety, origin URL normalization and the 474-entry fixture result. Update the
  minimal firmware connection wording to identify secure GitHub access.
- Preserve `APP_VERSION 0.2.0`, the 32 KiB loop stack, deferred catalogue allocation
  release, no-SD behavior, all package/target/preflight validation, and the existing
  `flasher::flash_path(..., SOURCE_FIRMWARE_HUB)` installation handoff.
- Finalize HUB3 temporary catalogues from the logical string-stream position, retain
  exact header/record/string validation before promotion, preserve or restore the
  previous valid cache on failure, and keep catalogue failures on screen until the
  user acknowledges them.
- Reuse a fixed-size validated catalogue session descriptor for browser redraw and
  selection. Directional navigation opens the established cache and reads only the
  required visible records; catalogue replacement, SD remounts and access failures
  invalidate the descriptor. Initial discovery, replacement and recovery perform
  complete HUB2/HUB3 validation using sequential record reads and a bounded buffered
  string-pool scan that rejects short reads and malformed offsets. A 1,024-byte
  record index retains category, existing filter and current search-match state so
  category/filter rebuilds require no catalogue scan; a changed query performs one
  sequential record scan and reuses its match bits. No catalogue capacity, heap
  allocation or loop-stack change is introduced, and Hub exit no longer rebuilds.

Owner-supplied direct API evidence before implementation:

- ABYSS: HTTP 200, 610,299 bytes, expected SHA-256 passed.
- Guru-600: HTTP 200, 695,828 bytes, expected SHA-256 passed.
- OG Synth: HTTP 200, 693,780 bytes, expected SHA-256 passed.
- All three finished at `release-assets.githubusercontent.com` and required no
  Firmware Hub package request. This validates the intended external service route,
  not the r2 Cardputer implementation.

Required owner validation before this task can be called verified:

- Run the focused Hub catalogue, security, UI, development-build and Home UI host
  regressions, followed by affected identity and installation regressions.
- Compile the Cardputer ADV target and record r2 RAM/flash use; confirm the loop task
  remains 32 KiB and that TLS succeeds with the catalogue allocations released.
- Physically verify HUB2 valid-cache use and no-origin rejection, HUB3 valid-cache
  use before network, responsive repeated browser navigation, descriptor invalidation
  after SD removal/remount or catalogue replacement, responsive category/filter
  switching without repeated validation, direct GitHub downloads, exact
  size/hash rejection, 404/410,
  rate-limit/refusal wording, redirect-host rejection, interrupted transfer cleanup,
  FAT rename failure/recovery, no-SD insertion flow and unchanged installer handoff.
- Repeat representative SD/FAT tests on actual media. Compilation and host tests do
  not establish hardware, network, FAT rename or installation behavior.

### Task 9.0.0-r1 — Creator-origin catalogue metadata foundation

**Status: IMPLEMENTED / VALIDATION PENDING**

Implemented bounded scope:

- Retain top-level `repo`, checked 64-bit asset ID, `tag`, `release` and optional
  `assetPkg`, plus `installs`, `installs7`, `added` and `published`.
- Preserve missing-versus-zero installation statistics and reject malformed or
  overflowing values rather than converting them to zero.
- Parse only top-level firmware fields; nested `fmhub`, `provenance` and other
  metadata cannot overwrite the firmware record.
- Include only downloadable entries whose devices explicitly contain
  `m-vave-fm-1`; incomplete eligible entries reject the complete update.
- Preserve the existing 488-byte Hub core, package path, size, SHA-256, chip and
  identity lookup behaviour. Catalogue metadata grants no installation authority.
- Add versioned HUB3 caches while retaining read-only HUB2 compatibility. HUB3
  updates use temporary and backup files so a failed parse, write or FAT rename
  preserves or recovers the previous valid cache.
- Raise the bounded SD catalogue capacity from 256 to 1024 entries. Keep the
  no-SD catalogue at 60 entries with a deferred 6 KiB normalized-string arena.
- Preserve streaming input, the existing 1 KiB line/network buffers, deferred
  TLS-adjacent allocation and the 32 KiB loop stack.
- Add portable parser/cache regression coverage, including direct validation
  against the retained `/tmp/fwh-catalog.json` structure. The source fixture has
  474 FM-1 entries with complete package size and SHA-256 fields; r1 emits 470
  relative-path entries. Miku-FM, FM-2000, OG Synth and πToresQ are explicitly
  witnessed with their GitHub package URLs, asset IDs, sizes, SHA-256 values and
  `assetPkg` metadata, then temporarily excluded rather than treated as malformed
  or silently lost. The six current release-tag-only candidates lack `assetPkg`;
  retained metadata does not make future resolution depend on that field.
- The four creator-origin entries are not inherently non-downloadable. All four
  must be reconsidered in `9.0.0-r2` when creator-origin downloading is introduced;
  r1 intentionally does not implement their download path.

Resource requirements from the implemented structures:

- SD-backed static view index: 2,048 bytes, an increase of 1,536 bytes.
- No-SD heap requests: 31,200 bytes for 60 HUB3 records plus 6,144 bytes for the
  string arena = 37,344 bytes, an increase of 8,064 bytes over the old core-only
  cache. Combined requested RAM increase including the view index is 9,600 bytes,
  excluding allocator bookkeeping and unchanged existing buffers.
- The supplied worst 60-entry normalized payload is 4,001 bytes. Four possible
  NUL terminators per entry raise the bound to 4,241 bytes, leaving 1,903 bytes
  free in the 6 KiB arena.
- A 470-entry r1 HUB3 cache uses 32 + (470 x 520) = 244,432 fixed bytes. With the
  independently derived 21,949 normalized string bytes and at most 1,880 NUL
  terminators, expected storage is 266,381-268,261 bytes. The exact file size is
  recorded in the HUB3 header and validated before promotion.

Required owner validation before this task can be called verified:

- Run the focused Hub catalogue, Hub UI, Hub security, development-build and Home
  UI host tests, followed by affected identity/backup and installation regressions.
- Compile the Cardputer ADV target and record actual RAM/flash use.
- Exercise valid HUB2 offline browsing, valid HUB3 browsing, corrupt-active backup
  recovery, interrupted update preservation, no-SD update and 1024/1025 capacity
  behavior on representative FAT media.
- Physical validation remains required for SD/FAT behavior and Hub browsing; no
  networking, download-origin or installation claim is made by r1.

---

**Active release plan — approved scope decisions, 10 December 2026**

FM-1 Ninja v1.0 is a self-contained Cardputer ADV firmware manager and rescue
utility for M-VAVE FM-1 owners. Deliver a demonstrably useful, superior product
without making the original roadmap a prerequisite for release.

Read the agreed [release choices](FM1-NINJA-RELEASE-CHOICES.md) and repository
[agent instructions](../AGENTS.md). This active section supersedes earlier
scheduling and feature priorities. [Architecture decisions](ARCHITECTURE_DECISIONS.md)
and existing installation authority, device protection and safety gates remain
in force. Report conflicts; do not bypass those gates. Nothing here authorises
an implementation task or a physical write without separate user approval.

## Current position and evidence limits

- Pre-9.0.0 release-plan source snapshot: `8.6.3-r17`; the physically tested,
  committed and pushed baseline is `8.6.3-r8`. The latest detailed build metrics
  retained here remain from `8.6.3-r1`: RAM 172,632 / 327,680
  bytes (52.7%), flash 1,615,275 / 3,342,336 bytes (48.3%), application SHA-256
  `819ba9fd7729b817247ac6c49a716e962d0ba86b7e82db71bba4c17205384fd5`.
  This is build evidence, not a new test run or physical acceptance record.
- The 10 December Codex read-only release gap assessment reports the active
  request-driven FWSC installer, SD browser, Hub, verified raw backup, Guided
  Rescue, Advanced tools, Inspector, Operation Logs and help are implemented.
  Current release-wide hardware acceptance is not established.
- Shrub, JIANT and ChoralRoot have recorded successful physical OTA installation
  and final verification; JIANT's packaged factory patches worked. JamesOS
  required manual restart, without automatic final verification. Direct
  `FM-1_9673539` JamesOS to `FM-1_901` Shrub failed with both FM-1 Ninja and
  Shrub's official web installer. The manual JamesOS -> Felucca -> Shrub route
  was physically verified multiple times. Felucca had a separate
  lost-connection/update-mode failure. These are observations, not blanket claims
  about every version or transition.
- Factory firmware restoration is not implemented. The exact missing protocol
  action is an unresolved technical question. Guided Rescue installs a rescue
  boot area and erases application/settings space while preserving protected
  data; its complete current physical acceptance is not established.
- The Hub reportedly uses unauthenticated TLS. Fix it; retain the Hub as a core
  release feature. Public packaging/version and documentation need alignment.
- No source or hardware has been inspected or tested as part of this roadmap
  edit. Findings above are based on the supplied assessment and build evidence.

## Active sequence — only remaining v1.0 work

| Milestone | Status | Bounded work | Acceptance / stopping point |
|---|---|---|---|
| R1 — Rescue verification | **NEXT / VALIDATION REQUIRED** | Verify existing Guided Rescue, target rejection, verified backup, protected-state preservation, restart and subsequent supported installation. Establish a safe recovery baseline first. | Controlled physical evidence of rescue and a subsequent working firmware installation; before/after protected-data verification; limitations recorded. Fix only demonstrated blockers. |
| R2 — Reliable firmware installation and switching | **PLANNED** | Resolve remaining real transition/restart/reconnect defects. Reuse existing preflight and loader evidence. Establish a useful, bounded supported firmware scope and proven intermediate routes. The documented direct JamesOS-to-Shrub limitation is handled by targeted pre-install guidance and is not a v1.0 release blocker. | Supported advertised paths work and verify as applicable; known unsafe/unsupported or unestablished paths cannot activate; demonstrated compatibility limitations have plain-English next steps; no generic automatic preparation or exhaustive Cartesian transition matrix. |
| R3 — Original M-VAVE firmware | **PLANNED / RESEARCH REQUIRED** | Establish the exact missing stock restoration step and implement the smallest safe path, ideally through the existing installer. | Exact approved stock package only; physically demonstrated, verified return to original firmware; actual restoration/preset effects documented. No unsupported direct writes. |
| R4 — Firmware Hub | **PLANNED** | Correct server authentication and preserve browsing, categories, search and direct downloads to SD. Retain firmware validation and installation gates. | Catalogue and download routes authenticate the server; trust failures are rejected with understandable guidance; downloaded supported file can be installed. No removal of core Hub functionality as a scope reduction. |
| R5 — Essential UX and release preparation | **PLANNED** | Plain-English progress/results; contextual troubleshooting using existing utilities; shared Firmware Tips; 4/5/6 navigation and ESC/return safeguards; essential display fixes; packaging, public version, README, supported scope, licences and credits. Retain useful existing features; hide only unsafe/unfinished operations where warranted. | Real Cardputer display/controls accepted; users understand state and safe next steps; unresolved result context can be reopened safely; correct distributable image and checksums; documentation matches tested scope. |
| R6 — Final acceptance and beta | **PLANNED** | One consolidated release test/build/export pass, focused physical acceptance and proportionate real-world beta; fix release blockers only. | All release criteria below met, supported hardware and firmware limits documented; affected tests rerun after fixes; explicit owner release approval. |
| v1.0 — Public release | **NOT RELEASED** | Publish tested artifacts and instructions. Stop initial-release development. | Approved acceptance record and published release. Optional work stays deferred. |

Implement related user guidance within R1–R4 when required to make an operation
safe; consolidate remaining presentation work in R5. Do not duplicate that work.
The R labels supersede old scheduling, not existing task/build history. Use the
existing `TASK-rREVISION` build identifier convention for future implementation
(e.g. `R2-r1` for an approved implementation task); documentation-only work and
unchanged recompilation do not change the identifier.

### Next action — R1

Use the existing 8.6.3-r1 build and the current connection/backup utilities.
Start with non-destructive device identification and verified backup, preserving
logs and the protected-state baseline. Before any destructive rescue test,
establish an agreed test device/state, verified backup, known working installation
file, safe power/USB conditions, and a documented recovery fallback. If protected
state cannot be checked with current tools or the fallback is not credible, stop
and identify the specific evidence gap. No deliberate bricking, arbitrary erases,
power interruption experiments or undocumented loader writes are authorised.
The user performs physical operations; provide a short test plan and wait for
observed results before proposing any repair. Existing Rescue's no-backup warning
is not permission to perform a no-backup experiment during R1.

### R2 — supported firmware and troubleshooting policy

Investigate demonstrated defects first. Prefer protocol/state evidence and a
small representative set of verified routes, not a new exact-release registry
or a requirement to test every possible pair. A structurally valid or recognised
package is not itself proof of a safe transition. Unknown devices, unsupported
protocol classes and transitions whose safety cannot be established fail closed.
Do not promise universal support; avoid arbitrary exact-release restrictions when
existing validated evidence establishes a supported route. Record tested packages,
source states, workarounds and limits. An unregistered release is not automatically
an unknown protocol class under AD-011.

For known difficult transitions, show Firmware Tips before retrying where useful.
Recommend an intermediate firmware only after that route and the current device
condition have been established as safe. Failure after activation requires
state-aware troubleshooting, not a blind attempt to flash X, Y or Z. General
automatic preparation is deferred; any future automatic intermediate write needs
separate approval, evidence and user confirmation. Do not routinely use destructive
Rescue to change firmwares.

Confirmed targeted limitation: direct installation from JamesOS identity
`FM-1_9673539` to validated Shrub package identity `FM-1_901` fails in both
FM-1 Ninja and Shrub's official web installer. The manually performed route
JamesOS -> Felucca -> Shrub has been physically verified multiple times. Ninja
must warn for that exact identity pair before installation and allow Back or
Continue. It must not infer this limitation from filenames, generalise it to
other releases, or install Felucca automatically. With that warning and documented
workaround, direct JamesOS-to-Shrub installation is not a v1.0 release blocker.

### R5 — essential user experience

Keep the existing interface and 4/5/6 navigation wherever practical. Use existing
help, logs, persistent results and connection utilities. Provide `?` Firmware Tips
in relevant menus, without silently breaking existing shortcuts. Show actual steps
in plain English: connecting, detecting the FM-1, checking the file/bootloader,
installing, reconnecting, verifying — only when those stages actually occur.
A failure identifies the step, the apparent device state, whether modification is
known not to have begun, and a safe next action. Technical details remain available.
Offer direct contextual navigation to the named existing utility, not a new
parallel diagnostic system. ESC/Back must not abandon active operations; safe
exit from unresolved results must preserve a clear route back to troubleshooting.
Reopening results is not restarting a write; reassess state before any retry.

## Disposition of previous outstanding work

The following decisions apply to v1.0 only. Retain useful source and historical
records; do not implement deferred work automatically.

| Original task(s) | v1.0 disposition |
|---|---|
| 004D-UI; UI-02B-B/C/D/E; 4.6; 8.3/8.4/8.5 | Retain working features; verify relevant release paths; only fix genuine defects. No duplicate demonstration or redesign. |
| 004C/004D | Retain existing host modules; no new production integration. |
| 004E/004G; phase 10 | Defer manifest/backup restoration; verified backup creation stays. |
| 004F/004H/004I/004J/004K | Shelve generic mock/simulation, planner UI, experimental live backend and cross-family extensibility. Existing authority restrictions remain. |
| 004R | Defer broad recognition registry; preserve evidence rules for any real claim. |
| 8.6.3a | Accepted diagnostic milestone; not proof of a switching fix. |
| 8.6.3b | Superseded: no generic automatic preparation; use tested manual tips and targeted fixes under R2/R5. |
| 8.6.4/8.6.5 | R2: real reconnect and transition reliability work, bounded support. |
| 8.6.6; phase 15 | Consolidated in R6, with relevant physical tests during R1–R4. |
| 8.7 | R5: plain-English progress, state-aware guidance and essential UI fixes. |
| 9 | Shelve cleanup/refactoring unless required to fix a specific approved defect. |
| 11 | R3: minimum safe stock restoration; no dedicated workflow unless required. |
| 12/13; UI-02B-F | Defer optional file/settings/visual improvements; no undefined release blocker. |
| 14 | R5: release packaging and documentation. |
| Earlier C01–C06 / L01–L08 choices | See release choices for disposition; not separate release milestones. |

## Finite release acceptance checklist

- [ ] R1: Guided Rescue physically demonstrated, protected data unchanged,
  backup verified and supported firmware installed afterwards; limitations clear.
- [ ] R2: useful supported firmware switching demonstrated, known failures
  resolved or safely restricted; return to a supported earlier firmware tested.
- [ ] Existing device, package, write, reconnect and verification safeguards pass
  relevant positive and negative tests. Unestablished/unsupported operations fail
  closed. No unsupported hardware or universal firmware/recovery claims.
- [ ] R3: verified original M-VAVE firmware restoration demonstrated.
- [ ] R4: authenticated Firmware Hub catalogue/download, SD library and supported
  downloaded firmware installation demonstrated.
- [ ] R5: actual installation stages and failed-step guidance understandable;
  contextual routes, Firmware Tips, 4/5/6 and ESC/recovery return behaviour checked
  on the actual display. No misleading success, damage or reassurance claims.
- [ ] Existing useful Inspector, backup creation, logs, help and supported Advanced
  operations retained and checked. Unsupported raw/experimental write paths are
  not offered as supported operations; no unsafe alternate entry route.
- [ ] Supported FM-1 hardware variants tested, or scope explicitly restricted and
  enforced where technically possible; no claim for untested variants.
- [ ] Correct release binary, public version, checksums, installation procedure,
  supported scope, known limitations, credits and licences. M5Launcher install and
  normal startup demonstrated; no misleading legacy release branding.
- [ ] User-run combined regression/build/export succeeds; current binary and
  checksum recorded. Focused physical acceptance and proportionate beta complete;
  release-blocking defects fixed and affected checks rerun.
- [ ] Owner approves v1.0. Stop initial release work.

No checklist item is marked passed by this documentation update. Test coverage
must match risk; do not commission another broad audit or invent extra release
milestones. Any change to the agreed release scope requires owner approval.

---

## Historical roadmap — preserved evidence, not an active work queue

The original roadmap follows for historical task identifiers, implementation
records, architecture dependencies and evidence. Its planned/required/blocked
labels describe the old sequence, not current scheduling. The active R1–R6
plan above determines release scope; technical authority and safety gates are
not relaxed by this change. Do not resume the historical sequence automatically.

##### Original roadmap record (pre-10 December scope revision)

This roadmap distinguishes implemented and externally verified work from future
plans, blocked work and research questions. A roadmap entry is not permission to
start it. Dependency order or scope may change only through explicit user
approval.

Architecture and safety requirements are authoritative in
[`ARCHITECTURE_DECISIONS.md`](ARCHITECTURE_DECISIONS.md).

#### Status definitions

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

#### Current sequence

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
| Task 8.6.3-r9 — Meaningful backup filenames and metadata | **IMPLEMENTED / VALIDATION PENDING** | All existing manual and automatic backup entry points retain the shared verified full-flash capture while using one bounded naming/metadata implementation. The continuation adds descriptive installed-firmware recognition without installation authority: the existing powered-on soft-key route captures read-only `0x11` identity and best-effort `0x31` build evidence before download mode; exact verified JamesOS and rescue-bootloader observations are supported; verified installations can persist a bounded SD-backed correlation between observed post-install identity/build evidence and an exact cached-Hub or reviewed-profile package description. Future Hub releases can therefore become recognisable after verified installation without a Ninja rebuild. Reused/conflicting identities remain ambiguous and `Unknown-FM1`; package identity, filename, catalogue label and arbitrary flash strings are not treated as installed identity. RTC/sequence naming, matching `.txt` sidecars, CRC32/SHA-256 and fail-soft metadata handling remain as implemented. | Run focused firmware-identity, backup-metadata, development-build and Home UI host tests, compile all firmware targets, and physically validate powered-on identity capture, verified-install learning, offline later backup naming, ambiguous identity fallback, RTC/fallback naming, duplicate prevention, all four backup paths, metadata-write failure, CRC/SHA-256 evidence and legacy backup visibility. Confirm hardware-start/download-mode paths still back up successfully as unknown when no installed identity is available. The 32 KiB loop stack, r8 catalogue lifetimes, Hub TLS allocation discipline, backup bytes, CRC/readback gates, mandatory backup policy, protected data and write authority remain unchanged. |
| Task 8.6.3-r10 — Automatic UTC clock and authenticated Firmware Hub HTTPS | **IMPLEMENTED / VALIDATION PENDING** | Firmware Hub Wi-Fi availability now configures standard framework SNTP and waits up to 10 seconds only when ESP32 system time is invalid. Backups use the live system clock in UTC, label metadata `UTC`, retain sequential offline fallback after cold boot/power loss, and rely on the existing FAT/VFS system-time integration for new file timestamps. Catalogue and package requests use the framework-maintained built-in root CA bundle with certificate-chain, hostname and validity-date verification. Automatic redirects were replaced by an explicit maximum-three-hop HTTPS-only same-Hub policy; unsafe package paths, external hosts and HTTP downgrades fail closed. SHA-256, package validation, installation authority and every local/offline workflow remain unchanged. | Run focused system-time, Hub-security, backup-metadata, Hub UI and development-build host tests plus all existing release regressions; compile the Cardputer ADV target and record flash/RAM impact. Physically verify first Wi-Fi synchronization, already-connected Wi-Fi, authenticated catalogue/package download, correct UTC backup names/metadata and FAT timestamps, offline cold-boot sequential fallback, continued time after Wi-Fi shutdown, timeout UX, certificate/hostname/date rejection where safely testable, redirect rejection, low-memory failure reporting, and absence of any production `setInsecure()` Hub path. Host policy tests do not prove real TLS or SNTP behaviour. |
| Task 8.6.3-r11 — Firmware Hub Options menu | **IMPLEMENTED / VALIDATION PENDING** | The existing six-tile Hub category screen retains its layout, counts, NEW/ALL indicator and navigation while contextual key 5 opens a bounded five-item Options list containing Update Catalogue, Search Firmware, the NEW/ALL filter toggle, Wi-Fi Settings and Help. The menu uses the established Ninja list presentation, three-row scrolling, contextual navigation and fixed-size state. | Validation is included with the subsequent Hub search and Wi-Fi interface milestone. Existing catalogue, search, filter, Wi-Fi, download, installation-authority and offline-cache behaviour remained unchanged by this menu milestone. |
| Task 8.6.3-r12 — Firmware Hub search improvements and Wi-Fi interface modernisation | **IMPLEMENTED / VALIDATION PENDING** | The Hub Options list now expands from five to six items during an active search, adding immediate Clear Search and Edit Search actions. Search is retained through categories, lists and Details, but is cleared locally when leaving Hub so re-entry is unfiltered; the independent NEW/ALL selection remains unchanged. Search editing uses a fixed temporary buffer so Escape preserves the active query, Enter submits, empty submission clears and Fn+Delete clears the field without consuming numeric keys. Active search is shown in the measured header, using the complete term when it fits and an unambiguous SEARCH indicator otherwise. The legacy Wi-Fi scanning, network selection, manual SSID, password, saved-network connection, progress, success and failure presentation now uses the Ninja orange/teal Barlow interface, three-row scrolling list, battery indicator and contextual footer while preserving the existing scan, credential, timeout, retry and connection implementation. | Run focused Hub UI, Home UI and development-build host tests plus existing Hub/security/time/backup/OTA/recovery/install regressions; compile and physically verify search lifetime, dynamic Options navigation, exact-fit headers, category count refresh, numeric/punctuation text entry, every Wi-Fi route, long SSIDs, masking, cancellation/retry, saved-network fallback and offline cached browsing. Authenticated HTTPS, UTC synchronization, package validation, downloads, installation authority, credential format, network policies, memory allocation policy and the 32 KiB loop-task stack are unchanged. |
| Task 8.6.3-r13 — Bounded post-restart identity readiness correction | **IMPLEMENTED / VALIDATION PENDING** | Final application identity verification now retains the existing 750 ms query cadence but permits 16 bounded attempts after application USB reconnection. Pre-installation, loader and active-transfer reconnect identity checks remain limited to three attempts. Exact expected identity still completes immediately; a mismatch remains terminal, and tagged/open firmware still requires the existing final family, updater-state and build-hash verification. Final identity silence after established transfer completion and application reconnection is presented and logged as `Installation not verified` under `Unable to Verify`, not as verified success or a confirmed failed flash. Verified-installation learning remains gated on `RESULT_COMPLETE`, so an unverified outcome cannot become firmware recognition evidence. No firmware-specific exception or logging-queue change was added. | Run focused OTA state-machine/transport, installation UI, firmware-identity, development-build and Home UI tests plus affected installation regressions; compile the Cardputer ADV target. Physically verify delayed Guru-600 readiness from Hub and SD, prompt firmware without added fixed delay, all-attempt timeout wording/log details, exact-identity mismatch, reconnect timeout and tagged build-hash failure. Host tests and compilation cannot establish the actual Guru-600 readiness duration or physical USB behaviour. |
| Task 8.6.3-r14 — Correct installation logging event loss | **IMPLEMENTED / VALIDATION PENDING** | The fixed 24-entry callback queue is retained. FWSC installation now clears pre-transfer diagnostics before USB-MIDI starts and drains queued callback diagnostics at safe stage boundaries after the active USB interface has closed and before reconnect I/O begins. Progress and transport callbacks remain memory-only; no SD write was added to USB transfer callbacks or the pending-transfer cancellation poll. Original event timestamps and ordering are retained, including significant progress, disconnect/reconnect, verification and terminal error details. Installation, verification, recovery behaviour and the 32 KiB loop-task stack are unchanged. Focused logger coverage records representative multi-stage sequences exceeding 24 total events without an omission marker while preserving chronological timestamps and important diagnostics. | Run focused installation-log, OTA transport/hardware-dispatch, installation UI, development-build and Home UI tests plus affected installation regressions; compile the Cardputer ADV target. Physically install representative loader and direct-application packages from Hub and SD, confirm complete ordered progress through reconnect and verification/error outcomes, absence of queue-full omissions, no USB timing regression, and fail-soft behaviour if SD logging becomes unavailable. |
| Task 8.6.3-r15 — Accurate post-installation firmware mismatch reporting | **IMPLEMENTED / VALIDATION PENDING** | After application transfer completion and application USB reconnection are established, a syntactically valid final identity that differs from the exact package identity remains a terminal protocol mismatch but is presented in amber as `Firmware Mismatch` / `Installation not verified`, rather than as a failed transfer. The result explanation states that transfer completed but the firmware identity differs from what was expected. Operation Logs and Installation Details record the exact expected and received identities. Exact identity matching remains mandatory for verified success; earlier-stage unexpected identities remain installation failures; verified-installation learning remains restricted to `RESULT_COMPLETE`; no firmware-specific exception or partial matching was added. The r13 bounded readiness window and r14 safe callback-queue drains are unchanged. | Run focused OTA state-machine/transport, installation UI, installation-log, firmware-identity, development-build and Home UI tests plus affected installation regressions; compile the Cardputer ADV target. Physically install Loom v0.34 from Hub and SD and confirm functional reconnection produces the amber mismatch result with expected `FM-1_10003400` and received `FM-1_100` in Details and the log. Also verify exact-match success, earlier loader/application mismatch failure, delayed identity, identity silence, reconnect timeout, tagged build-hash failure, complete ordered logging and no USB timing regression. Host tests and compilation cannot establish physical firmware function, USB timing or display acceptance. |
| Task 8.6.3-r16 — Musician-facing installation completion screen | **IMPLEMENTED / VALIDATION PENDING** | Verified and completed-but-unverified installations now share a friendly completion screen with eight sequential rotating headlines, the selected package's exact cached-catalogue or reviewed-profile display name and a filename fallback. The fixed counter advances once per displayed completion and uses RTC-retained memory to survive the existing internal software restart without flash or SD writes; invalid or unavailable retained state restarts at the first headline. Long names use the full body width and measured wrapping. Unverified completions retain a discreet amber `Check firmware` indication. Technical verification status and expected/received identities remain in Operation Logs; result classifications, exact-match verification, verified-install learning and all failure/reconnect screens are unchanged. | Run focused installation UI, OTA, installation-log, development-build and Home UI tests; compile the Cardputer ADV target. Physically verify all eight headlines and wraparound across repeated installations, redraw/navigation stability, catalogue/profile and filename names, long-name wrapping, the DONE-only footer, amber unverified indication, unchanged genuine failure screens and complete technical logs. RTC retention is best-effort across software resets and is not persistent across power loss. |
| Task 8.6.3-r17 — Modern Firmware Hub download progress | **IMPLEMENTED / VALIDATION PENDING** | Firmware package downloads and catalogue updates now use a stable Ninja-themed Barlow progress screen with branded header, battery indicator, firmware/catalogue identity, plain-English activity, measured byte progress when a reliable total is available and the existing indeterminate scanner style otherwise. Static elements are drawn once; activity, percentage, progress and battery regions update selectively. Package completion is shown only after the existing SHA-256 comparison passes. Technical HTTPS, DNS, byte and hash diagnostics remain in existing logs rather than the normal screen. | Run focused Hub UI, Hub security, development-build and Home UI tests; compile the Cardputer ADV target. Physically verify known/unknown content lengths, smooth partial updates, package and catalogue stage order, long names/versions, battery/header/footer geometry, cancellation and musician-friendly failures. HTTPS validation, SHA-256, caching, Wi-Fi behaviour, cancellation/error control flow, installation, memory protections and the 32 KiB loop stack are unchanged. |
| Task 8.6.3-r18 — Immediate Firmware Hub search results improvement | **PLANNED** | Improve the immediacy and clarity of Firmware Hub search results as a separate bounded user-interface task. | Explicitly deferred from r17; do not combine it with download/catalogue progress presentation. |
| Phase 4.4 — Content detection and read-only inspection dispatch | **COMPLETED / VERIFIED (software)** | External validation reported 154 host tests passed, zero failures and a successful Cardputer ADV build: 122,392 / 327,680 bytes RAM (37.4%), 1,569,679 / 3,342,336 bytes flash (47.0%), application SHA-256 `f277d6354e542a106ae0bf8b06060ae5065d3971f11873f823bebdce963cd339`. Physical Phase 4.4 SD acceptance remains unclaimed. | Foundation for the Phase 4.5 presenter. |
| Phase 4.5 — Read-only inspection results presenter | **COMPLETED / VERIFIED (software)** | Portable non-owning model converts `inspection::Result` plus optional source labels into bounded FILE/IDENTITY/PARTS/SAFETY semantic rows. User-supplied validation evidence records a successful Cardputer ADV build at 122,392 / 327,680 bytes RAM (37.4%) and 1,569,679 / 3,342,336 bytes flash (47.0%), with application SHA-256 `ace30eb3e60ce55d8dc02b1e9505779f98f91d35f973cb9c3b22d575f8921b93`. The submitted excerpt did not independently expose each individual host-test result. | Foundation for Phase 4.6. Physical presenter fit remained unclaimed. |
| Phase 4.6 — Live read-only firmware inspection interface | **IMPLEMENTED / VALIDATION PENDING** | Browse SD now opens stable file metadata, starts the existing read-only inspection service on Enter, cooperatively accepts Esc cancellation during bounded reads, and renders the Phase 4.5 FILE/IDENTITY/PARTS/SAFETY rows with four-row scrolling and bounded row detail. Demo Inspection and existing SD Flash dispatch remain separate and unchanged. No installation action is exposed. | External host/regression tests, Cardputer ADV build/resource measurement, copy verification and physical 240 × 135 acceptance are required. Stop before Phase 4.7. |

##### Task 004D-UI boundary and acceptance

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

#### Required recognition-evidence milestone

##### Task 004R — Genuine firmware-family evidence registry research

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

#### Dependency and safety order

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

#### Capabilities not yet established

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

#### Change control

Work stops after each approved bounded task. Completion of one dependency does
not authorise the next task. Update this roadmap only to record observed results,
approved scope changes or explicitly approved revisions; never convert plans
into completed capabilities based on intent alone.

<!-- FM1-GOVERNANCE-2026-11 -->

#### Product boundaries and UI validation

The M-VAVE FM-1 is the primary hardware target. The firmware-management architecture may accommodate multiple FM-1 firmware families, but new physical devices require an explicit project decision.

Active SMK-37 support has been removed. SMK-37 flash/calibration identification remains solely as a
fail-closed device rejection safeguard; it grants no backup-target, installation, rescue or recovery
authority.

Do not introduce speculative support for arbitrary ESP32, Arduino, STM32, RP2040 or other microcontroller-based hardware. Architectural reuse is not permission to expand product scope.

UI-02A implementation includes Barlow typography, corrected glyph orientation and Inspector-local one-handed punctuation navigation. UI-02B-B applies the same bounded typography and Home-local punctuation navigation to a 2 × 2 Home menu without changing operational dispatch. UI-02B-C adds read-only contextual help on Home, UI-02B-D extends the same bounded viewer to the redesigned Advanced menu, and UI-02B-E improves the existing Hub category, browser and detail presentation without changing catalog or firmware operations. Final completion requires passing host tests, a successful Cardputer ADV build and physical validation of the latest implementation.

Future UI milestones, including UI-02B, must preserve one-handed navigation where practical, normal text-entry behaviour, bounded rendering and physical hardware validation.

Maintain evidence-based recognition, trusted recipes, preflight checks and fail-closed behaviour for unknown firmware and unsupported devices.

## Physical recovery acceptance — 2026-12-10

Status: PASS on original FM-1 hardware (JEDEC 0x856014).
Development build: 8.6.3-r2.

- Verified full flash backup.
- Successful Guided Rescue using 8.6.3-r1.
- Verified m-bootloader 2.3-6BC8F45 recognition.
- Successful post-rescue Shrub V1.27 installation using 8.6.3-r2.
- Automatic restart and USB reconnection.
- Final installation verification passed.
- Sound output and multiple presets physically tested successfully.
- Protected factory region 0xFF000–0xFFFFF unchanged throughout.
- Recovery completed without an external FM-1 installer.

Protected region SHA-256:
f47a8ec3e9aff2318d896942282ad4fe37d6391c82914f54a5da8a37de1300c6

Accepted firmware binary SHA-256:
82d2160a60f133e7278dbbdc24f136fa478245fbcac32d4b286c0856d101f286

End-to-end recovery accepted on the tested hardware variant.
Other hardware variants remain unverified.
No further Rescue development required unless a genuine defect is identified.
