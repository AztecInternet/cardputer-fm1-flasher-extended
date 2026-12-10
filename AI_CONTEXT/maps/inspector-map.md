# Inspector Map

Navigation index only; source files are authoritative.

### `src/inspection_presenter.cpp` (546 lines)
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
- L123: `const char *error_explanation(inspection::ErrorCategory error) {`
- L145: `const char *identity_explanation(const inspection::Result &result) {`
- L168: `uint8_t file_rows(const Model &model) {`
- L178: `bool file_row(const Model &model, uint8_t index, Row *out) {`
- L249: `uint8_t identity_rows(const inspection::Result &result) {`
- L260: `bool identity_row(const inspection::Result &result, uint8_t index, Row *out) {`
- L307: `bool component_records_available(const Model &model) {`
- L312: `bool parts_row(const Model &model, uint8_t index, Row *out) {`
- L333: `bool safety_row(uint8_t index, Row *out) {`
- L357: `void copy_component_name(const inspection::ComponentRecord &component, char *output, size_t output_size) {`
- L373: `bool make_model(const inspection::Result &result, const SourceInfo &source, Model *out) {`
- L380: `bool make_model(const inspection::Result &result, Model *out) {`
- L384: `const char *section_name(Section section) {`
- L389: `uint8_t row_count(const Model &model, Section section) {`
- L392: `case SECTION_FILE: return file_rows(model);`
- L393: `case SECTION_IDENTITY: return identity_rows(*model.result);`
- L400: `bool row_at(const Model &model, Section section, uint8_t index, Row *out) {`
- L405: `case SECTION_FILE: return file_row(model, index, out);`
- L406: `case SECTION_IDENTITY: return identity_row(*model.result, index, out);`
- L407: `case SECTION_PARTS: return parts_row(model, index, out);`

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

### `src/inspection_service.cpp` (489 lines)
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
- L162: `void publish_component_records(const fw::PackageContents &contents, Result *result) {`
- L185: `void classify_fwsc_error(const fw::ParserIssue &issue, const char *text, Result *result) {`
- L288: `CloseGuard close_guard(options);`
- L316: `MonitoredStream monitored(source, options);`
- L434: `const char *detection_name(DetectionCategory category) {`
- L444: `const char *outcome_name(Outcome outcome) {`
- L457: `const char *error_name(ErrorCategory error) {`
- L478: `const char *stage_name(Stage stage) {`

### `src/inspection_service.h` (191 lines)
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
- L136: `struct Options {`
- L150: `struct Result {`
- L175: `struct Workspace {`
- L186: `const char *detection_name(DetectionCategory category);`
- L187: `const char *outcome_name(Outcome outcome);`
- L188: `const char *error_name(ErrorCategory error);`
- L189: `const char *stage_name(Stage stage);`

### `src/inspector_fonts.cpp` (1203 lines)
Includes: `inspector_fonts.h`
- L6: `namespace inspector_fonts {`

### `src/inspector_fonts.h` (11 lines)
Includes: `ui_typography.h`
- L5: `namespace inspector_fonts {`

### `src/inspector_ui.cpp` (1518 lines)
Includes: `inspector_ui.h`, `stdio.h`, `string.h`, `hub_ui.h`, `ui_keys.h`, `firmware_catalog_owner.h`, `ui.h`, `inspector_fonts.h`, `sd_readonly.h`, `sdcard.h`
- L9: `namespace inspector_ui {`
- L18: `static void normalize_browser(BrowserState *state, const sdreadonly::FirmwareCatalog &catalog) {`
- L31: `static bool live_is_findings(LiveView view) {`
- L35: `static void normalize_live(LiveState *state, const inspection_presenter::Model *model) {`
- L127: `Input map_key(int key) {`
- L145: `uint16_t browser_item_count(const BrowserState &state, const sdreadonly::FirmwareCatalog &catalog) {`
- L207: `void browser_restore_selection(BrowserState *state, const sdreadonly::FirmwareCatalog &catalog, const char *path) {`
- L216: `uint8_t catalog_issue_line_count(const sdreadonly::CatalogReport &report) {`
- L229: `const char *browser_category_name(BrowserCategory category) {`
- L237: `sdreadonly::FilterMask browser_category_filter(BrowserCategory category) {`
- L246: `const char *extension_hint_name(sdreadonly::ExtensionHint extension) {`
- L255: `const char *source_directory_name(uint8_t root_index) {`
- L259: `void format_file_size(uint32_t bytes, char *output, size_t output_size) {`
- L280: `const char *file_metadata_status_name(FileMetadataStatus status) {`
- L288: `ResultClassification result_classification(const inspection::Result &result) {`
- L307: `const char *result_classification_name(ResultClassification classification) {`
- L316: `const char *section_name(Section section) {`
- L349: `static const char *overview_meaning(const inspection::Result &result) {`
- L434: `static uint8_t technical_row_count(const inspection_presenter::Model &model) {`
- L462: `uint8_t section_row_count(const inspection_presenter::Model &model, Section section) {`
- L478: `case SECTION_TECHNICAL: return technical_row_count(model);`
- L488: `case SECTION_OVERVIEW: return overview_row(model, index, out);`
- L520: `case SECTION_TECHNICAL: return technical_row(model, index, out);`
- L563: `void live_inspection_finished(LiveState *state, const inspection::Result &result) {`
- L780: `uint8_t live_selected_row(const LiveState &state) {`
- L785: `uint8_t live_first_visible_row(const LiveState &state) {`
- L824: `namespace inspector_ui {`
- L854: `enum BrowseLoadStatus : uint8_t {`
- L883: `static void begin_screen(const char *title, const char *indicator) {`
- L889: `static void end_screen(const contextual_ui::Actions &actions) {`

### `src/inspector_ui.h` (187 lines)
Includes: `stddef.h`, `stdint.h`, `inspection_presenter.h`, `sd_firmware_browser_ui.h`, `sd_readonly_core.h`, `ui_typography.h`
- L16: `namespace inspector_ui {`
- L21: `enum Section : uint8_t {`
- L30: `enum ResultClassification : uint8_t {`
- L39: `enum Input : uint8_t {`
- L51: `enum BrowserCategory : uint8_t {`
- L59: `enum BrowserEffect : uint8_t {`
- L71: `struct BrowserState {`
- L84: `enum FileMetadataStatus : uint8_t {`
- L90: `struct FileMetadata {`
- L101: `enum LiveView : uint8_t {`
- L114: `enum LiveEffect : uint8_t {`
- L122: `struct LiveState {`
- L136: `Input map_key(int key);`
- L137: `bool inspection_cancel_key(int key);`
- L138: `uint16_t browser_item_count(const BrowserState &state, const sdreadonly::FirmwareCatalog &catalog);`
- L143: `void browser_restore_selection(BrowserState *state, const sdreadonly::FirmwareCatalog &catalog, const char *path);`
- L144: `uint8_t catalog_issue_line_count(const sdreadonly::CatalogReport &report);`
- L145: `const char *browser_category_name(BrowserCategory category);`
- L146: `sdreadonly::FilterMask browser_category_filter(BrowserCategory category);`
- L147: `const char *extension_hint_name(sdreadonly::ExtensionHint extension);`
- L148: `const char *source_directory_name(uint8_t root_index);`
- L149: `void format_file_size(uint32_t bytes, char *output, size_t output_size);`
- L152: `const char *file_metadata_status_name(FileMetadataStatus status);`
- L153: `ResultClassification result_classification(const inspection::Result &result);`
- L154: `const char *result_classification_name(ResultClassification classification);`
- L155: `const char *section_name(Section section);`
- L156: `uint8_t section_row_count(const inspection_presenter::Model &model, Section section);`
- L165: `LiveState initial_live_state();`
- L166: `void live_inspection_finished(LiveState *state, const inspection::Result &result);`
- L169: `uint8_t live_selected_row(const LiveState &state);`

### `tests/inspection_presenter_test.cpp` (792 lines)
Includes: `inspection_presenter.h`, `limits.h`, `stdio.h`, `string.h`, `type_traits`
- L23: `struct has_execute : std::false_type {};`
- L25: `struct has_execute<T, std::void_t<decltype(&T::execute)>> : std::true_type {};`
- L31: `inspection::Result base_result() {`
- L71: `bool exact_registered_release() {`
- L96: `bool non_exact_identity_safety() {`
- L128: `bool raw_and_unknown_formats() {`
- L129: `struct Case { inspection::DetectionCategory detection; uint32_t size; const char *format; };`
- L150: `bool fm1pkg_candidate() {`
- L171: `bool failure_outcomes_and_stale_identity() {`
- L172: `struct Case { inspection::Outcome outcome; inspection::ErrorCategory error; const char *label; };`
- L200: `bool parts_are_count_only() {`
- L228: `bool component_list_single_and_multipart() {`
- L267: `bool component_details_are_parser_derived() {`
- L279: `struct Expected {`
- L321: `bool opaque_component_types_remain_verified() {`
- L356: `bool component_unavailable_zero_and_bounds() {`
- L393: `bool unverified_component_counts_fail_closed() {`
- L416: `bool component_metadata_extremes_and_stale_row_clearing() {`
- L437: `struct Expected {`
- L476: `bool component_maximum_capacity_and_repeatability() {`
- L514: `bool error_explanations() {`
- L540: `bool service_detail_is_preserved() {`
- L553: `bool opaque_component_wording() {`
- L589: `bool diagnostic_row_truncation_and_detail_bounds() {`
- L612: `bool error_offset_and_maximum_values() {`
- L627: `bool safety_is_unconditional() {`
- L652: `bool bounded_formatting_and_sources() {`
- L676: `bool public_contract_helpers() {`
- L701: `bool filename_size_and_embedded_identity_do_not_create_release() {`
- L721: `bool deterministic_scrolling_and_bounds() {`

### `tests/inspection_service_test.cpp` (810 lines)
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
- L231: `bool content_detection() {`
- L257: `MemoryStream empty({});`
- L263: `bool fwsc_detection_ignores_filename() {`
- L284: `bool verified_component_records_are_owned_and_ordered() {`
- L331: `bool component_record_capacity_is_exact() {`
- L338: `MemoryStream stream(make_fwsc(components));`
- L352: `bool recognition_levels() {`
- L355: `MemoryStream exact(fixture.bytes);`
- L371: `MemoryStream same_layout(fixture.bytes);`
- L379: `MemoryStream shared(fixture.bytes);`
- L390: `MemoryStream unknown(fixture.bytes);`
- L399: `MemoryStream same_size_different_content(changed_fixture.bytes);`
- L416: `MemoryStream conflicting(fixture.bytes);`
- L424: `bool malformed_corrupted_and_opaque() {`
- L427: `MemoryStream bad_crc(std::move(corrupted));`
- L440: `MemoryStream malformed(std::move(truncated));`
- L471: `bool opaque_component_diagnostics() {`

### `tests/inspector_ui_test.cpp` (1555 lines)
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
- L91: `bool browser_categories_and_mixed_extensions() {`
- L117: `bool browser_selection_scrolling_and_bounds() {`
- L153: `bool browser_empty_and_issue_reports() {`
- L192: `bool browser_restore_selection_after_rescan() {`
- L215: `bool independent_category_scans_prevent_fwsc_displacement_and_page_capacity() {`
- L276: `bool category_switching_paging_and_cancel_controls() {`
- L301: `bool shared_catalog_views_filter_and_dispatch() {`
- L321: `bool metadata_presentation() {`
- L354: `bool metadata_wraps_and_scrolls_without_inaccessible_text() {`
- L391: `inspection_presenter::Model make_live_model(inspection::Result *result) {`
- L412: `void open_live_parts(inspector_ui::LiveState *state, const inspection_presenter::Model &model) {`
- L429: `bool result_classifications_are_distinct_and_truthful() {`
- L430: `struct Case {`
- L485: `bool modern_sections_preserve_evidence_and_unknown_compatibility() {`
- L552: `bool live_workflow_lifecycle() {`
- L575: `bool live_results_navigation_and_detail() {`
- L617: `bool live_failure_cancel_and_repeat_reset() {`
- L647: `bool live_component_browser_entry_and_unavailable() {`
- L685: `bool live_component_list_navigation_and_scrolling() {`
- L734: `bool live_component_detail_navigation_and_restore() {`
- L830: `bool live_component_fields_expand_and_restore() {`
