# Flashing And Safety Map

Navigation index only; source files are authoritative.

### `src/backup_metadata.cpp` (199 lines)
Includes: `backup_metadata.h`, `ctype.h`, `stdarg.h`, `stdio.h`, `string.h`, `strings.h`
- L9: `namespace backup_metadata {`
- L12: `bool leap_year(int year) {`
- L16: `int days_in_month(int year, int month) {`
- L22: `const char *month_name(int month) {`
- L30: `bool append(char *output, size_t output_size, size_t *used, const char *format, ...) {`
- L41: `bool paths_available(const Paths &paths, Exists exists, void *context) {`
- L45: `bool reserved_fat_name(const char *value) {`
- L59: `bool set_paths(const char *stem, uint16_t suffix, Paths *paths) {`
- L75: `bool valid_date_time(const DateTime &value) {`
- L83: `void sanitise_component(const char *input, const char *fallback, char *output, size_t output_size) {`
- L108: `bool generate_paths(const NamingRequest &request, Exists exists, void *context, Paths *paths) {`
- L145: `bool format_record(const Record &record, char *output, size_t output_size) {`
- L193: `Completion completion(bool binary_verified, bool metadata_written) {`

### `src/backup_metadata.h` (77 lines)
Includes: `stddef.h`, `stdint.h`
- L6: `namespace backup_metadata {`
- L14: `struct Identity {`
- L21: `struct DateTime {`
- L30: `struct NamingRequest {`
- L35: `struct Paths {`
- L42: `using Exists = bool (*)(void *context, const char *path);`
- L44: `struct Record {`
- L65: `enum Completion : uint8_t {`
- L71: `bool valid_date_time(const DateTime &value);`
- L72: `void sanitise_component(const char *input, const char *fallback, char *output, size_t output_size);`
- L73: `bool generate_paths(const NamingRequest &request, Exists exists, void *context, Paths *paths);`
- L74: `bool format_record(const Record &record, char *output, size_t output_size);`
- L75: `Completion completion(bool binary_verified, bool metadata_written);`

### `src/backup_recovery_ui.cpp` (375 lines)
Includes: `backup_recovery_ui.h`, `string.h`, `stdio.h`, `help_ui.h`, `inspector_fonts.h`, `ui.h`, `ui_presentation.h`
- L5: `namespace backup_recovery_ui {`
- L7: `uint8_t measured_percent(uint32_t done, uint32_t total) {`
- L15: `const char *backup_title(Operation operation) {`
- L20: `const char *operation_title(Operation operation) {`
- L32: `bool backup_operation(Operation operation) {`
- L79: `contextual_ui::Actions progress_actions(const ProgressPresentation &presentation) {`
- L167: `contextual_ui::Actions result_actions(const ResultPresentation &presentation) {`
- L172: `ResultEffect result_effect(int key, const ResultPresentation &presentation) {`
- L181: `Outcome recovery_failure_outcome(const char *diagnostic) {`
- L190: `int header_title_width(const ui_type::Font &status_font, const char *status) {`
- L217: `uint16_t details_line_count(const ui_type::Font &font, const DetailsText &text) {`
- L244: `uint16_t details_maximum_scroll(uint16_t line_count) {`
- L249: `bool scroll_details(DetailsViewport *viewport, int delta, uint16_t line_count) {`
- L263: `bool details_back_requested(int key) {`
- L279: `namespace backup_recovery_ui {`
- L282: `void draw_body_line(int y, const char *value, uint16_t color) {`
- L290: `void draw_progress(const ProgressPresentation &presentation, bool low_battery) {`

### `src/backup_recovery_ui.h` (125 lines)
Includes: `stddef.h`, `stdint.h`, `contextual_ui.h`, `ui_typography.h`
- L9: `namespace backup_recovery_ui {`
- L29: `enum Operation : uint8_t {`
- L38: `enum Stage : uint8_t {`
- L46: `enum Outcome : uint8_t {`
- L57: `struct ProgressPresentation {`
- L66: `struct ResultPresentation {`
- L76: `struct DetailsText {`
- L81: `struct DetailsViewport {`
- L85: `enum ResultEffect : uint8_t {`
- L91: `uint8_t measured_percent(uint32_t done, uint32_t total);`
- L94: `contextual_ui::Actions progress_actions(const ProgressPresentation &presentation);`
- L101: `contextual_ui::Actions result_actions(const ResultPresentation &presentation);`
- L102: `ResultEffect result_effect(int key, const ResultPresentation &presentation);`
- L103: `Outcome recovery_failure_outcome(const char *diagnostic);`
- L104: `int header_title_width(const ui_type::Font &status_font, const char *status);`
- L109: `uint16_t details_line_count(const ui_type::Font &font, const DetailsText &text);`
- L112: `uint16_t details_maximum_scroll(uint16_t line_count);`
- L113: `bool scroll_details(DetailsViewport *viewport, int delta, uint16_t line_count);`
- L114: `bool details_back_requested(int key);`
- L117: `void draw_progress(const ProgressPresentation &presentation, bool low_battery = false);`

### `src/flasher.cpp` (579 lines)
Includes: `flasher.h`, `M5Cardputer.h`, `stdio.h`, `string.h`, `backup_recovery_ui.h`, `battery_monitor.h`, `battery_protection.h`, `engine.h`, `firmware_catalog_owner.h`, `firmware_dispatch.h`
- L24: `namespace flasher {`
- L31: `struct SdStream : fw::Stream {`
- L33: `bool open(const char *path) {`
- L39: `void close() {`
- L42: `bool read_at(uint32_t offset, uint8_t *buf, size_t len) override {`
- L49: `static void scan_sd(sdreadonly::FirmwareCatalog &catalog) {`
- L58: `static bool key_poll(const usbkey::KeyStats *) {`
- L70: `static void backup_progress(engine::BackupStage stage, uint32_t done, uint32_t total) {`
- L78: `static void compare_progress(uint32_t done, uint32_t total) {`
- L82: `static void write_progress(uint32_t done, uint32_t total) {`
- L88: `static int wait_choice(const char *keys) {`
- L151: `struct FlashSourceCtx {`
- L156: `static bool flash_read_sector(void *ctx_ptr, uint32_t addr, uint8_t out[writer::SECTOR], char *err, size_t errlen) {`
- L165: `static void flash_selected(const sdreadonly::CatalogEntry &entry) {`
- L475: `void flash_path(const char *path) {`
- L479: `void flash_path(const char *path, FirmwareSource source) {`
- L509: `void run() {`

### `src/flasher.h` (20 lines)
- L9: `namespace flasher {`
- L11: `enum FirmwareSource {`
- L16: `void run();`
- L17: `void flash_path(const char *path);`
- L18: `void flash_path(const char *path, FirmwareSource source);`

### `src/fm1_ota_preflight.cpp` (227 lines)
Includes: `fm1_ota_preflight.h`, `stdio.h`, `string.h`
- L6: `namespace fm1_ota_preflight {`
- L9: `void copy_text(char *out, size_t capacity, const char *text) {`
- L19: `bool same_ascii_case_insensitive(const char *a, const char *b) {`
- L186: `bool preparation_ready(const PackageReport &package, const TargetReport &target) {`
- L202: `const char *package_status_name(PackageStatus status) {`
- L206: `const char *target_status_name(TargetStatus status) {`
- L215: `const char *capability_status_name(CapabilityStatus status) {`

### `src/fm1_ota_preflight.h` (119 lines)
Includes: `stddef.h`, `stdint.h`, `fm1_fwsc_package.h`, `fm1_loader_classifier.h`, `official_legacy_ota.h`
- L12: `namespace fm1_ota_preflight {`
- L17: `enum PackageStatus : uint8_t {`
- L22: `enum CapabilityStatus : uint8_t {`
- L32: `enum TargetStatus : uint8_t {`
- L39: `struct ComponentSummary {`
- L49: `struct PackageReport {`
- L69: `struct Workspace {`
- L73: `struct TargetReport {`
- L86: `enum ConfirmationState : uint8_t {`
- L93: `enum ConfirmationInput : uint8_t {`
- L112: `bool preparation_ready(const PackageReport &package, const TargetReport &target);`
- L115: `const char *package_status_name(PackageStatus status);`
- L116: `const char *target_status_name(TargetStatus status);`
- L117: `const char *capability_status_name(CapabilityStatus status);`

### `src/preflight.cpp` (729 lines)
Includes: `preflight.h`, `stdio.h`, `string.h`
- L6: `namespace preflight {`
- L9: `struct Draft {`
- L19: `struct State {`
- L33: `static void copy_text(char *dst, size_t len, const char *src) {`
- L53: `static bool report_shape_valid(const artifact::Report &report) {`
- L66: `static bool recognition_shape_valid(const recognition::Report &report, uint16_t artifact_node_count) {`
- L128: `static bool evidence_reaches(const recognition::Report &report, recognition::EvidenceLevel minimum) {`
- L135: `static void validate_bindings(const Inputs &inputs, Draft &draft, State &state) {`
- L200: `static void validate_recipe(const Inputs &inputs, Draft &draft, State &state) {`
- L223: `static void validate_recognition(const Inputs &inputs, Draft &draft, State &state) {`
- L245: `static void validate_artifact_requirements(const Inputs &inputs, Draft &draft, State &state) {`
- L304: `static void validate_component_requirements(const Inputs &inputs, Draft &draft, State &state) {`
- L322: `static void validate_target(const Inputs &inputs, Draft &draft, State &state) {`
- L393: `static const SourceBinding *find_source_binding(const Inputs &inputs, uint8_t operation) {`
- L526: `static void validate_operations(const Inputs &inputs, Draft &draft, State &state) {`
- L596: `static void validate_backup_recovery(const Inputs &inputs, Draft &draft, State &state) {`
- L639: `static Outcome outcome_for(const State &state) {`
- L653: `bool content_identity_valid(const ContentIdentity &identity) {`
- L661: `bool content_identity_equal(const ContentIdentity &a, const ContentIdentity &b) {`
- L666: `bool plan(const Inputs &inputs, Plan *out, char *err, size_t errlen) {`
- L715: `const char *outcome_name(Outcome outcome) {`

### `src/preflight.h` (298 lines)
Includes: `stddef.h`, `stdint.h`, `artifact.h`, `recognition.h`, `recipe.h`
- L15: `namespace preflight {`
- L27: `enum ContentIdentityKind : uint8_t {`
- L33: `enum VerificationOrigin : uint8_t {`
- L39: `enum Outcome : uint8_t {`
- L51: `enum DiagnosticCode : uint8_t {`
- L92: `enum CapabilityKind : uint8_t {`
- L100: `struct ContentIdentity {`
- L108: `struct ArtifactBindingDecision {`
- L118: `struct RecipeTrustDecision {`
- L129: `struct TargetAttribute {`
- L137: `struct MemoryRegion {`
- L146: `struct TargetDescriptor {`
- L165: `struct Capability {`
- L173: `struct CapabilitySet {`
- L178: `struct BackupEvidence {`
- L192: `struct RecoveryEvidence {`
- L208: `struct SourceBinding {`
- L214: `struct Inputs {`
- L229: `struct Diagnostic {`
- L237: `struct PlannedStep {`
- L255: `class Plan {`
- L270: `const Diagnostic *diagnostic(uint8_t index) const {`
- L287: `friend bool plan(const Inputs &, Plan *, char *, size_t);`
- L292: `bool plan(const Inputs &inputs, Plan *out, char *err, size_t errlen);`
- L294: `bool content_identity_valid(const ContentIdentity &identity);`
- L295: `bool content_identity_equal(const ContentIdentity &a, const ContentIdentity &b);`
- L296: `const char *outcome_name(Outcome outcome);`

### `src/recipe.cpp` (426 lines)
Includes: `recipe.h`, `stdio.h`, `string.h`
- L6: `namespace recipe {`
- L9: `static bool text_present(const char *text) {`
- L13: `static bool same_text(const char *a, const char *b) {`
- L17: `static void add_issue(ValidationReport &report, ValidationCode code, uint8_t index, const char *text) {`
- L25: `static bool count_valid(uint8_t count, uint8_t maximum, ValidationReport &report, const char *name) {`
- L33: `static bool is_modifying(OperationType type) {`
- L37: `static bool range_overflows(const AddressRange &range) {`
- L41: `static bool valid_format(artifact::Format format) {`
- L45: `static bool valid_structure(artifact::StructureStatus status) {`
- L49: `static bool valid_integrity(artifact::IntegrityStatus status) {`
- L53: `static bool valid_role(recognition::ArtifactRole role) {`
- L57: `static bool valid_evidence(recognition::EvidenceLevel level) {`
- L61: `static bool valid_recognition_status(recognition::Status status) {`
- L65: `static bool valid_family(recognition::Family family) {`
- L69: `static void validate_identity_and_provenance(const Definition &definition, ValidationReport &report) {`
- L91: `static void validate_artifacts(const Definition &definition, uint8_t count, ValidationReport &report) {`
- L150: `static void validate_hardware(const Definition &definition, uint8_t count, ValidationReport &report) {`
- L181: `static void validate_protected_regions(const Definition &definition, uint8_t count, ValidationReport &report) {`
- L325: `bool range_valid(const AddressRange &range) {`
- L330: `bool ranges_overlap(const AddressRange &a, const AddressRange &b) {`
- L337: `bool validate(const Definition &definition, ValidationReport *out, char *err, size_t errlen) {`
- L372: `bool validate_trust_claim(const TrustClaim &claim, ValidationReport *out, char *err, size_t errlen) {`
- L398: `const char *operation_name(OperationType type) {`
- L408: `const char *address_space_name(AddressSpace space) {`
- L418: `const char *trust_state_name(TrustState state) {`

### `src/recipe.h` (276 lines)
Includes: `stddef.h`, `stdint.h`, `artifact.h`, `recognition.h`
- L14: `namespace recipe {`
- L25: `enum ProvenanceKind : uint8_t {`
- L32: `enum TrustState : uint8_t {`
- L38: `enum TrustBasis : uint8_t {`
- L45: `enum AddressSpace : uint8_t {`
- L53: `enum HardwareMatch : uint8_t {`
- L59: `enum BackupPolicy : uint8_t {`
- L65: `enum RecoveryPolicy : uint8_t {`
- L71: `enum BackupScope : uint8_t {`
- L77: `enum OperationType : uint8_t {`
- L85: `enum VerificationMethod : uint8_t {`
- L93: `enum ValidationCode : uint8_t {`
- L114: `struct Provenance {`
- L123: `struct TrustClaim {`
- L133: `struct AddressRange {`
- L139: `struct ArtifactRequirement {`
- L157: `struct ComponentRequirement {`
- L173: `struct HardwareRequirement {`
- L183: `struct ProtectedRegion {`
- L188: `struct BackupRequirement {`
- L197: `struct RecoveryRequirement {`
- L204: `struct Operation {`
- L229: `struct Definition {`
- L252: `struct ValidationIssue {`
- L258: `struct ValidationReport {`
- L266: `bool validate(const Definition &definition, ValidationReport *out, char *err, size_t errlen);`
- L267: `bool validate_trust_claim(const TrustClaim &claim, ValidationReport *out, char *err, size_t errlen);`
- L269: `bool range_valid(const AddressRange &range);`
- L270: `bool ranges_overlap(const AddressRange &a, const AddressRange &b);`
- L272: `const char *operation_name(OperationType type);`

### `tests/backup_metadata_test.cpp` (152 lines)
Includes: `backup_metadata.h`, `stdio.h`, `string.h`, `string`, `vector`
- L13: `struct Existing {`
- L15: `static bool contains(void *context, const char *path) {`
- L22: `backup_metadata::NamingRequest request(const char *name, const char *version, bool timestamp = true) {`
- L32: `bool known_unknown_and_timestamp_names() {`
- L45: `bool sanitises_fat32_names_and_handles_identity_failure() {`
- L58: `bool unavailable_time_and_duplicates_use_sequences() {`
- L70: `bool rejects_unset_or_impossible_clock_values() {`
- L80: `bool metadata_is_truthful_and_preserves_technical_evidence() {`
- L119: `bool metadata_failure_does_not_misrepresent_binary_validity() {`
- L128: `bool legacy_backup_names_do_not_block_new_names() {`
- L136: `void run(const char *name, bool (*test)()) {`
- L142: `int main() {`

### `tests/backup_recovery_ui_test.cpp` (205 lines)
Includes: `backup_recovery_ui.h`, `stdio.h`, `string.h`, `initializer_list`, `string`, `inspector_fonts.h`, `ui_typography.h`
- L17: `bool progress_is_measured_and_truthful() {`
- L44: `bool progress_bounds_and_cancellation_availability() {`
- L57: `bool completion_requires_deliberate_acknowledgement() {`
- L75: `bool outcomes_remain_distinct() {`
- L91: `bool continuation_and_geometry_fit() {`
- L104: `bool all_fixed_presentations_fit_measured_regions() {`
- L148: `bool details_wrap_long_paths_and_unbroken_strings_losslessly() {`
- L171: `bool details_scrolling_and_back_boundaries() {`
- L187: `void run(const char *name, bool (*test)()) {`
- L194: `int main() {`

### `tests/fm1_ota_preflight_test.cpp` (733 lines)
Includes: `fm1_ota_preflight.h`, `official_legacy_ota_hardware.h`, `stdio.h`, `string.h`, `type_traits`, `utility`, `vector`, `fstream`, `initializer_list`
- L21: `template <typename T, typename = void> struct has_run : std::false_type {};`
- L22: `template <typename T> struct has_run<T, std::void_t<decltype(&T::run)>> : std::true_type {};`
- L23: `template <typename T, typename = void> struct has_install : std::false_type {};`
- L24: `template <typename T> struct has_install<T, std::void_t<decltype(&T::install)>> : std::true_type {};`
- L29: `struct Component {`
- L37: `void put16(std::vector<uint8_t> &bytes, size_t at, uint16_t value) {`
- L40: `void put32(std::vector<uint8_t> &bytes, size_t at, uint32_t value) {`
- L86: `struct MemoryStream : fw::Stream {`
- L88: `bool read_at(uint32_t offset, uint8_t *out, size_t length) override {`
- L101: `struct FileStream : fw::Stream {`
- L102: `bool open(const char *path) {`
- L110: `bool read_at(uint32_t offset, uint8_t *out, size_t length) override {`
- L135: `MemoryStream package_with_identity(const char *identity) {`
- L142: `bool prepare(MemoryStream &stream, fm1_ota_preflight::PackageReport *report) {`
- L147: `bool cancelled(void *context) {`
- L152: `struct StageTrace {`
- L156: `void record_stage(void *context, fm1_fwsc_package::Stage stage, uint32_t, uint32_t) {`
- L160: `bool valid_selection_and_preflight() {`
- L175: `bool prepared_package_retains_source_and_revision() {`
- L192: `bool community_selection_and_capability_handoff() {`
- L218: `bool verified_rescue_loader_selects_direct_application_mode() {`
- L258: `bool unavailable_metadata_and_stock_restore_are_specific() {`
- L280: `bool invalid_fwsc_rejected() {`
- L288: `bool unsupported_package_identity_rejected() {`
- L297: `bool type_101_is_preserved_optional_data() {`
- L307: `bool other_opaque_component_is_preserved() {`
- L317: `bool supported_identity_classes_and_unregistered_release() {`
- L339: `bool ambiguous_stock_identity_is_resolved_by_hash() {`
- L354: `bool corrected_community_identities_and_padding_bounds() {`
- L410: `bool reference_logical_mapping_and_bounds() {`

### `tests/preflight_test.cpp` (652 lines)
Includes: `preflight.h`, `stdio.h`, `string.h`, `type_traits`
- L22: `struct has_execute : std::false_type {};`
- L24: `struct has_execute<T, std::void_t<decltype(&T::execute)>> : std::true_type {};`
- L27: `struct has_install_allowed : std::false_type {};`
- L29: `struct has_install_allowed<T, std::void_t<decltype(&T::install_allowed)>> : std::true_type {};`
- L32: `struct has_mutable_steps : std::false_type {};`
- L34: `struct has_mutable_steps<T, std::void_t<decltype(&T::steps)>> : std::true_type {};`
- L43: `preflight::ContentIdentity identity(uint8_t seed) {`
- L51: `struct Fixture {`
- L297: `preflight::Inputs inputs() const {`
- L304: `bool run_plan(const Fixture &fixture, preflight::Plan *plan) {`
- L311: `bool has_diagnostic(const preflight::Plan &plan, preflight::DiagnosticCode code) {`
- L319: `bool valid_synthetic_planning() {`
- L332: `bool missing_artifact_binding() {`
- L342: `bool mismatched_artifact_binding() {`
- L351: `bool missing_recipe_trust_verification() {`
- L361: `bool claimed_only_recipe_trust() {`
- L372: `bool mismatched_recipe_revision() {`
- L381: `bool mismatched_recipe_content_identity() {`
- L390: `bool unknown_firmware_identity() {`
- L400: `bool ambiguous_recognition_result() {`
- L410: `bool corrupted_artifact() {`
- L421: `bool incompatible_hardware() {`
- L430: `bool missing_hardware_protection_map() {`
- L439: `bool destination_outside_flash() {`
- L448: `bool protected_region_overlap() {`
- L457: `bool overlapping_write_destinations() {`
- L486: `bool source_range_outside_component() {`
- L495: `bool source_destination_length_mismatch() {`
- L504: `bool missing_backend() {`
- L514: `bool missing_verified_backup() {`

### `tests/recipe_test.cpp` (387 lines)
Includes: `recipe.h`, `stdio.h`, `string.h`, `type_traits`
- L22: `struct has_executable : std::false_type {};`
- L24: `struct has_executable<T, std::void_t<decltype(&T::executable)>> : std::true_type {};`
- L27: `struct has_execute : std::false_type {};`
- L29: `struct has_execute<T, std::void_t<decltype(&T::execute)>> : std::true_type {};`
- L32: `struct has_install_allowed : std::false_type {};`
- L34: `struct has_install_allowed<T, std::void_t<decltype(&T::install_allowed)>> : std::true_type {};`
- L37: `struct has_bound_device : std::false_type {};`
- L39: `struct has_bound_device<T, std::void_t<decltype(&T::bound_device)>> : std::true_type {};`
- L47: `recipe::Definition make_valid_recipe(recognition::Family family = recognition::FAMILY_OTHER_DERIVATIVE) {`
- L138: `bool validate_ok(const recipe::Definition &definition, recipe::ValidationReport *report) {`
- L145: `bool validate_claim_ok(const recipe::TrustClaim &claim, recipe::ValidationReport *report) {`
- L152: `bool has_issue(const recipe::ValidationReport &report, recipe::ValidationCode code) {`
- L159: `bool valid_synthetic_recipe() {`
- L167: `bool unsupported_schema_version() {`
- L177: `bool missing_recipe_identity() {`
- L187: `bool missing_provenance() {`
- L196: `bool untrusted_recipe_representation() {`
- L213: `bool unknown_operation() {`
- L222: `bool invalid_operation_ordering() {`
- L237: `bool destination_overflow() {`
- L247: `bool protected_region_overlap() {`
- L256: `bool missing_artifact_requirements() {`
- L265: `bool ambiguous_hardware_constraints() {`
- L274: `bool capacity_limits() {`
- L283: `bool conflicting_requirements() {`
- L294: `bool firmware_family_neutrality() {`
- L304: `bool no_execution_authority() {`
- L314: `bool missing_backup_policy() {`
- L323: `bool missing_recovery_policy() {`
- L332: `bool missing_verification_stage() {`
