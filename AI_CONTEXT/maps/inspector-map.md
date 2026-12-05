# Inspector Map

Navigation index only; source files are authoritative.

### `src/inspection_presenter.cpp` (543 lines)
Includes: `inspection_presenter.h`, `stdio.h`, `string.h`
- L6: `namespace inspection_presenter {`
- L9: `bool copy_text(char *output, size_t output_size, const char *input) {`
- L30: `void set_row(Row *row, const char *label, const char *value, Emphasis emphasis = EMPHASIS_NORMAL) {`
- L37: `const char *structure_name(inspection::StructuralValidity structure) {`
- L46: `const char *integrity_name(inspection::IntegrityStatus integrity) {`
- L54: `const char *status_name(inspection::InspectionStatus status) {`
- L63: `const char *confidence_name(inspection::RecognitionConfidence confidence) {`
- L72: `const char *recognition_name(inspection::Outcome outcome) {`
- L76: `Emphasis outcome_emphasis(inspection::Outcome outcome) {`
- L90: `Emphasis error_emphasis(inspection::ErrorCategory error) {`
- L122: `const char *error_explanation(inspection::ErrorCategory error) {`
- L144: `const char *identity_explanation(const inspection::Result &result) {`
- L169: `uint8_t file_rows(const Model &model) {`
- L179: `bool file_row(const Model &model, uint8_t index, Row *out) {`
- L253: `uint8_t identity_rows(const inspection::Result &result) {`
- L264: `bool identity_row(const inspection::Result &result, uint8_t index, Row *out) {`
- L311: `bool component_records_available(const Model &model) {`
- L316: `bool parts_row(const Model &model, uint8_t index, Row *out) {`
- L337: `bool safety_row(uint8_t index, Row *out) {`
- L359: `void copy_component_name(const inspection::ComponentRecord &component, char *output, size_t output_size) {`
- L373: `const char *installation_meaning(const inspection::ComponentRecord &component) {`
- L381: `bool make_model(const inspection::Result &result, const SourceInfo &source, Model *out) {`
- L388: `bool make_model(const inspection::Result &result, Model *out) {`
- L392: `const char *section_name(Section section) {`
- L397: `uint8_t row_count(const Model &model, Section section) {`
- L400: `case SECTION_FILE: return file_rows(model);`
- L401: `case SECTION_IDENTITY: return identity_rows(*model.result);`
- L408: `bool row_at(const Model &model, Section section, uint8_t index, Row *out) {`
- L413: `case SECTION_FILE: return file_row(model, index, out);`
- L414: `case SECTION_IDENTITY: return identity_row(*model.result, index, out);`

### `src/inspection_presenter.h` (80 lines)
Includes: `stddef.h`, `stdint.h`, `inspection_service.h`
- L11: `namespace inspection_presenter {`
- L18: `enum Section : uint8_t {`
- L25: `enum Emphasis : uint8_t {`
- L33: `enum ComponentAccessStatus : uint8_t {`
- L40: `struct SourceInfo {`
- L45: `struct Row {`
- L54: `struct Model {`
- L59: `bool make_model(const inspection::Result &result, const SourceInfo &source, Model *out);`
- L60: `bool make_model(const inspection::Result &result, Model *out);`
- L62: `const char *section_name(Section section);`
- L63: `uint8_t row_count(const Model &model, Section section);`
- L64: `bool row_at(const Model &model, Section section, uint8_t index, Row *out);`
- L68: `uint8_t component_list_count(const Model &model);`
- L69: `ComponentAccessStatus component_list_row_at(const Model &model, uint8_t component_index, Row *out);`
- L70: `uint8_t component_detail_row_count(const Model &model, uint8_t component_index);`
- L75: `bool format_size(uint32_t bytes, char *output, size_t output_size);`
- L76: `bool truncate_text(const char *input, char *output, size_t output_size);`

### `src/inspection_service.cpp` (491 lines)
Includes: `inspection_service.h`, `stdio.h`, `string.h`, `artifact.h`
- L8: `namespace inspection {`
- L13: `void set_text(char *destination, size_t capacity, const char *text) {`
- L17: `void set_diagnostic(Result *result, DiagnosticCategory category, const char *detail = nullptr) {`
- L23: `void publish_stage(const Options &options, Stage stage) {`
- L27: `class MonitoredStream final : public fw::Stream {`
- L34: `bool read_at(uint32_t offset, uint8_t *buffer, size_t length) override {`
- L62: `bool checkpoint() {`
- L73: `bool poll_cancel() {`
- L81: `bool probe_size() {`
- L107: `class CloseGuard {`
- L118: `void apply_monitor_failure(const MonitoredStream &source, Result *result) {`
- L135: `bool has_code(const fm1pkg::portable::CodeList &codes, fm1pkg::portable::ReportCode wanted) {`
- L159: `void publish_component_records(const fw::PackageContents &contents, Result *result) {`
- L181: `void classify_fwsc_error(const fw::ParserIssue &issue, const char *text, Result *result) {`
- L290: `CloseGuard close_guard(options);`
- L318: `MonitoredStream monitored(source, options);`
- L436: `const char *detection_name(DetectionCategory category) {`
- L446: `const char *outcome_name(Outcome outcome) {`
- L459: `const char *error_name(ErrorCategory error) {`
- L480: `const char *stage_name(Stage stage) {`

### `src/inspection_service.h` (190 lines)
Includes: `stddef.h`, `stdint.h`, `fm1pkg_profile_recognition.h`
- L9: `namespace inspection {`
- L14: `using CancelCallback = bool (*)(void *context);`
- L15: `using SizeProbeCallback = bool (*)(void *context, uint32_t *size);`
- L16: `using CloseCallback = void (*)(void *context);`
- L18: `enum Stage : uint8_t {`
- L26: `using StageCallback = void (*)(void *context, Stage stage);`
- L28: `enum DetectionCategory : uint8_t {`
- L36: `enum InspectionStatus : uint8_t {`
- L43: `enum Outcome : uint8_t {`
- L54: `enum StructuralValidity : uint8_t {`
- L61: `enum IntegrityStatus : uint8_t {`
- L67: `enum RecognitionConfidence : uint8_t {`
- L74: `enum ErrorCategory : uint8_t {`
- L93: `using ErrorProbeCallback = ErrorCategory (*)(void *context);`
- L95: `enum InstallationAuthority : uint8_t {`
- L99: `enum DiagnosticCategory : uint8_t {`
- L110: `struct Diagnostic {`
- L123: `struct ComponentRecord {`
- L135: `struct Options {`
- L149: `struct Result {`
- L174: `struct Workspace {`
- L185: `const char *detection_name(DetectionCategory category);`
- L186: `const char *outcome_name(Outcome outcome);`
- L187: `const char *error_name(ErrorCategory error);`
- L188: `const char *stage_name(Stage stage);`

### `src/inspector_fonts.cpp` (1203 lines)
Includes: `inspector_fonts.h`
- L6: `namespace inspector_fonts {`

### `src/inspector_fonts.h` (11 lines)
Includes: `ui_typography.h`
- L5: `namespace inspector_fonts {`

### `src/inspector_ui.cpp` (1183 lines)
Includes: `inspector_ui.h`, `stdio.h`, `string.h`, `hub_ui.h`, `ui_keys.h`, `ui.h`, `inspector_fonts.h`, `sd_readonly.h`, `sdcard.h`, `ui_typography.h`
- L9: `namespace inspector_ui {`
- L13: `static bool is_firmware_hint(sdreadonly::ExtensionHint extension) {`
- L31: `static void normalize_browser(BrowserState *state, const sdreadonly::FirmwareCatalog &catalog) {`
- L57: `static bool live_is_findings(LiveView view) {`
- L61: `static void normalize_live(LiveState *state, const inspection_presenter::Model *model) {`
- L153: `Input map_key(int key) {`
- L166: `uint16_t browser_item_count(const BrowserState &state, const sdreadonly::FirmwareCatalog &catalog) {`
- L234: `void browser_restore_selection(BrowserState *state, const sdreadonly::FirmwareCatalog &catalog, const char *path) {`
- L253: `uint8_t catalog_issue_line_count(const sdreadonly::CatalogReport &report) {`
- L266: `const char *browser_category_name(BrowserCategory category) {`
- L272: `const char *extension_hint_name(sdreadonly::ExtensionHint extension) {`
- L281: `const char *source_directory_name(uint8_t root_index) {`
- L286: `void format_file_size(uint32_t bytes, char *output, size_t output_size) {`
- L318: `const char *file_metadata_status_name(FileMetadataStatus status) {`
- L328: `void live_inspection_finished(LiveState *state, const inspection::Result &result) {`
- L532: `uint8_t live_selected_row(const LiveState &state) {`
- L537: `uint8_t live_first_visible_row(const LiveState &state) {`
- L574: `namespace inspector_ui {`
- L608: `enum BrowseLoadStatus : uint8_t {`
- L641: `static void begin_screen(const char *title, const char *indicator) {`
- L651: `static void end_screen(const char *footer) {`
- L657: `static void draw_row(int row, bool selected, const char *label, const char *value, uint16_t value_color = COLOR_PRIMARY) {`
- L671: `static const char *issue_line(const sdreadonly::CatalogReport &report, uint8_t wanted) {`
- L699: `static void draw_browser_status(BrowseLoadStatus status) {`
- L710: `static void draw_browser(const BrowserState &state) {`
- L773: `static uint16_t presenter_color(inspection_presenter::Emphasis emphasis) {`
- L783: `static bool component_access_ok(inspection_presenter::ComponentAccessStatus status) {`
- L808: `static void draw_file_metadata(const FileMetadata &metadata) {`
- L820: `static void draw_inspection_running() {`
- L831: `static void draw_live_results(const LiveState &state) {`

### `src/inspector_ui.h` (141 lines)
Includes: `stddef.h`, `stdint.h`, `inspection_presenter.h`, `sd_readonly_core.h`, `ui_typography.h`
- L15: `namespace inspector_ui {`
- L20: `enum Input : uint8_t {`
- L31: `enum BrowserCategory : uint8_t {`
- L38: `enum BrowserEffect : uint8_t {`
- L46: `struct BrowserState {`
- L53: `enum FileMetadataStatus : uint8_t {`
- L59: `struct FileMetadata {`
- L70: `enum LiveView : uint8_t {`
- L83: `enum LiveEffect : uint8_t {`
- L91: `struct LiveState {`
- L104: `Input map_key(int key);`
- L105: `uint16_t browser_item_count(const BrowserState &state, const sdreadonly::FirmwareCatalog &catalog);`
- L110: `void browser_restore_selection(BrowserState *state, const sdreadonly::FirmwareCatalog &catalog, const char *path);`
- L111: `uint8_t catalog_issue_line_count(const sdreadonly::CatalogReport &report);`
- L112: `const char *browser_category_name(BrowserCategory category);`
- L113: `const char *extension_hint_name(sdreadonly::ExtensionHint extension);`
- L114: `const char *source_directory_name(uint8_t root_index);`
- L115: `void format_file_size(uint32_t bytes, char *output, size_t output_size);`
- L118: `const char *file_metadata_status_name(FileMetadataStatus status);`
- L119: `LiveState initial_live_state();`
- L120: `void live_inspection_finished(LiveState *state, const inspection::Result &result);`
- L123: `uint8_t live_selected_row(const LiveState &state);`
- L124: `uint8_t live_first_visible_row(const LiveState &state);`
- L138: `void run();`

### `tests/inspection_presenter_test.cpp` (787 lines)
Includes: `inspection_presenter.h`, `limits.h`, `stdio.h`, `string.h`, `type_traits`
- L23: `struct has_execute : std::false_type {};`
- L25: `struct has_execute<T, std::void_t<decltype(&T::execute)>> : std::true_type {};`
- L31: `inspection::Result base_result() {`
- L70: `bool exact_registered_release() {`
- L95: `bool non_exact_identity_safety() {`
- L127: `bool raw_and_unknown_formats() {`
- L128: `struct Case { inspection::DetectionCategory detection; uint32_t size; const char *format; };`
- L149: `bool fm1pkg_candidate() {`
- L170: `bool failure_outcomes_and_stale_identity() {`
- L171: `struct Case { inspection::Outcome outcome; inspection::ErrorCategory error; const char *label; };`
- L199: `bool parts_are_count_only() {`
- L227: `bool component_list_single_and_multipart() {`
- L266: `bool component_details_are_parser_derived() {`
- L278: `struct Expected {`
- L319: `bool unsupported_component_types_remain_verified() {`
- L350: `bool component_unavailable_zero_and_bounds() {`
- L387: `bool unverified_component_counts_fail_closed() {`
- L410: `bool component_metadata_extremes_and_stale_row_clearing() {`
- L431: `struct Expected {`
- L469: `bool component_maximum_capacity_and_repeatability() {`
- L507: `bool error_explanations() {`
- L533: `bool service_detail_is_preserved() {`
- L546: `bool precise_component_semantic_wording() {`
- L586: `bool diagnostic_row_truncation_and_detail_bounds() {`
- L609: `bool error_offset_and_maximum_values() {`
- L624: `bool safety_is_unconditional() {`
- L647: `bool bounded_formatting_and_sources() {`
- L671: `bool public_contract_helpers() {`
- L696: `bool filename_size_and_embedded_identity_do_not_create_release() {`
- L716: `bool deterministic_scrolling_and_bounds() {`

### `tests/inspection_service_test.cpp` (789 lines)
Includes: `inspection_service.h`, `stdint.h`, `stdio.h`, `string.h`, `limits`, `string`, `type_traits`, `utility`, `vector`
- L27: `struct has_install_allowed : std::false_type {};`
- L29: `struct has_install_allowed<T, std::void_t<decltype(&T::install_allowed)>> : std::true_type {};`
- L44: `struct MemoryStream : fw::Stream {`
- L48: `bool read_at(uint32_t offset, uint8_t *buffer, size_t length) override {`
- L62: `struct SparseStream : fw::Stream {`
- L64: `bool read_at(uint32_t offset, uint8_t *buffer, size_t length) override {`
- L71: `struct TestComponent {`
- L78: `void put16(std::vector<uint8_t> &bytes, size_t offset, uint16_t value) {`
- L83: `void put32(std::vector<uint8_t> &bytes, size_t offset, uint32_t value) {`
- L87: `std::vector<uint8_t> deweave(const std::vector<uint8_t> &physical) {`
- L96: `void reweave(const std::vector<uint8_t> &logical, std::vector<uint8_t> *physical) {`
- L103: `void set_first_component_range(std::vector<uint8_t> *physical, uint32_t offset, uint32_t size) {`
- L170: `struct ProfileFixture {`
- L230: `bool content_detection() {`
- L256: `MemoryStream empty({});`
- L262: `bool fwsc_detection_ignores_filename() {`
- L283: `bool verified_component_records_are_owned_and_ordered() {`
- L322: `bool component_record_capacity_is_exact() {`
- L329: `MemoryStream stream(make_fwsc(components));`
- L343: `bool recognition_levels() {`
- L346: `MemoryStream exact(fixture.bytes);`
- L360: `MemoryStream same_layout(fixture.bytes);`
- L368: `MemoryStream shared(fixture.bytes);`
- L379: `MemoryStream unknown(fixture.bytes);`
- L388: `MemoryStream same_size_different_content(changed_fixture.bytes);`
- L405: `MemoryStream conflicting(fixture.bytes);`
- L413: `bool malformed_corrupted_and_unsupported() {`
- L416: `MemoryStream bad_crc(std::move(corrupted));`
- L429: `MemoryStream malformed(std::move(truncated));`
- L456: `bool precise_component_semantic_diagnostics() {`

### `tests/inspector_ui_test.cpp` (1231 lines)
Includes: `inspector_ui.h`, `inspector_fonts.h`, `ui_keys.h`, `ui_typography.h`, `stdio.h`, `string.h`, `type_traits`, `string`, `utility`, `vector`
- L28: `struct has_execute : std::false_type {};`
- L30: `struct has_execute<T, std::void_t<decltype(&T::execute)>> : std::true_type {};`
- L33: `struct has_flash : std::false_type {};`
- L35: `struct has_flash<T, std::void_t<decltype(&T::flash)>> : std::true_type {};`
- L41: `struct CatalogFilesystem {`
- L42: `struct File {};`
- L43: `struct ListedEntry {`
- L49: `struct Directory {`
- L56: `sdreadonly::DirectoryStatus scan_directory(const char *path, sdreadonly::DirectoryVisitor visitor, void *context) {`
- L70: `sdreadonly::FirmwareCatalog make_catalog(const std::vector<CatalogFilesystem::ListedEntry> &entries) {`
- L80: `bool browser_categories_and_mixed_extensions() {`
- L102: `bool browser_selection_scrolling_and_bounds() {`
- L134: `bool browser_empty_and_issue_reports() {`
- L172: `bool browser_restore_selection_after_rescan() {`
- L189: `bool metadata_presentation() {`
- L222: `inspection_presenter::Model make_live_model(inspection::Result *result) {`
- L243: `void open_live_parts(inspector_ui::LiveState *state, const inspection_presenter::Model &model) {`
- L272: `bool live_workflow_lifecycle() {`
- L295: `bool live_results_navigation_and_detail() {`
- L337: `bool live_failure_cancel_and_repeat_reset() {`
- L367: `bool live_component_browser_entry_and_unavailable() {`
- L405: `bool live_component_list_navigation_and_scrolling() {`
- L452: `bool live_component_detail_navigation_and_restore() {`
- L532: `bool live_component_fields_expand_and_restore() {`
- L606: `bool live_component_field_wrapping_and_scroll_bounds() {`
- L660: `bool live_component_field_invalid_state_fails_closed() {`
- L721: `bool live_component_reset_and_invalid_recovery() {`
- L789: `bool live_component_replacement_lifecycle_matrix() {`
- L798: `struct Replacement {`
- L902: `bool live_malformed_state_recovers_safely() {`
