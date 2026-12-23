# Host Tests Map

Navigation index only; source files are authoritative.

### `tests/advanced_ui_test.cpp` (401 lines)
Includes: `advanced_ui.h`, `development_build.h`, `contextual_ui.h`, `help_ui.h`, `home_ui.h`, `inspector_fonts.h`, `ui_keys.h`, `ui_typography.h`, `stdio.h`, `string.h`
- L29: `struct has_execute : std::false_type {};`
- L31: `struct has_execute<T, std::void_t<decltype(&T::execute)>> : std::true_type {};`
- L36: `bool entries_and_order() {`
- L58: `bool initial_selection_and_bounds() {`
- L74: `bool navigation_and_scrolling() {`
- L102: `bool input_mapping_and_left_right_noop() {`
- L122: `bool selection_and_action_mapping() {`
- L152: `bool retained_shortcuts() {`
- L153: `struct Shortcut { int key; uint8_t action; };`
- L175: `bool help_and_inspector_shortcut_change() {`
- L189: `bool help_topics() {`
- L253: `bool help_close_and_state_restoration() {`
- L266: `bool exit_and_no_accidental_dispatch() {`
- L284: `bool measured_text_fit() {`
- L306: `bool credits_and_licence_documents() {`
- L364: `bool home_help_regression() {`
- L373: `void run_test(const char *name, bool (*test)()) {`
- L385: `int main() {`

### `tests/artifact_test.cpp` (385 lines)
Includes: `artifact.h`, `stdint.h`, `stdio.h`, `string.h`, `limits`, `string`, `vector`
- L13: `struct MemoryStream : fw::Stream {`
- L18: `bool read_at(uint32_t offset, uint8_t *buf, size_t len) override {`
- L25: `struct TestComponent {`
- L43: `void put16(std::vector<uint8_t> &b, size_t at, uint16_t value) {`
- L48: `void put32(std::vector<uint8_t> &b, size_t at, uint32_t value) {`
- L102: `std::vector<uint8_t> flash_data() {`
- L108: `bool inspect_ok(MemoryStream &stream, artifact::Report *report) {`
- L115: `void mutate_logical_header(std::vector<uint8_t> &physical, void (*change)(std::vector<uint8_t> &)) {`
- L134: `bool valid_single_component_fwsc() {`
- L154: `bool valid_multipart_fwsc() {`
- L169: `bool unknown_valid_fwsc() {`
- L180: `bool corrupted_fwsc() {`
- L185: `MemoryStream stream(std::move(bytes));`
- L196: `bool truncated_fwsc() {`
- L199: `MemoryStream stream(std::move(bytes));`
- L208: `bool incorrect_declared_size() {`
- L211: `MemoryStream stream(std::move(bytes));`
- L220: `bool invalid_component_range() {`
- L240: `MemoryStream stream(std::move(bytes));`
- L249: `bool raw_full_image() {`
- L260: `bool smaller_raw_binary() {`
- L269: `bool unknown_binary_content() {`
- L278: `bool subrange_reads() {`
- L281: `MemoryStream stream(std::move(bytes));`
- L291: `bool out_of_bounds_reads() {`
- L303: `bool integer_overflow_boundaries() {`
- L314: `bool nesting_limit() {`
- L317: `MemoryStream stream(std::move(nested));`
- L329: `bool component_and_node_limits() {`
- L332: `MemoryStream bad_stream(std::move(too_many));`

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

### `tests/battery_policy_test.cpp` (77 lines)
Includes: `battery_policy.h`, `stdio.h`
- L12: `bool thresholds_are_inclusive_and_configurable() {`
- L23: `bool invalid_readings_remain_unknown() {`
- L36: `bool low_battery_requires_acknowledgement() {`
- L44: `bool installation_eligibility_blocks_only_critical_readings() {`
- L53: `bool charging_status_is_preserved_only_when_known() {`
- L61: `void run(const char *name, bool (*test)()) {`
- L68: `int main() {`

### `tests/battery_ui_test.cpp` (92 lines)
Includes: `battery_policy.h`, `battery_ui.h`, `stdio.h`, `string.h`
- L14: `bool colour_threshold_boundaries() {`
- L28: `bool fill_is_proportional_and_low_charge_visible() {`
- L37: `bool unknown_is_explicit_and_never_zero() {`
- L49: `bool charging_marker_stays_inside_header_and_gauge() {`
- L64: `bool visual_redesign_does_not_change_safety_policy() {`
- L76: `void run(const char *name, bool (*test)()) {`
- L83: `int main() {`

### `tests/connected_device_ui_test.cpp` (453 lines)
Includes: `connected_device_ui.h`, `inspector_fonts.h`, `installation_log_viewer.h`, `ui_keys.h`, `ui_typography.h`, `stdio.h`, `string.h`, `type_traits`
- L26: `struct has_execute : std::false_type {};`
- L28: `struct has_execute<T, std::void_t<decltype(&T::execute)>> : std::true_type {};`
- L35: `bool entries_and_safety_classification() {`
- L53: `bool navigation_scrolling_and_bounds() {`
- L78: `bool contextual_actions_and_operation_mapping() {`
- L96: `bool details_exit_and_active_operation_boundary() {`
- L112: `bool invalid_selection_fails_closed() {`
- L130: `bool destructive_confirmation_requires_release_and_second_press() {`
- L150: `bool blocked_and_cancelled_confirmation_never_dispatches() {`
- L170: `bool typography_and_help_are_bounded() {`
- L214: `bool measured_body_wrapping_preserves_long_values() {`
- L260: `bool viewport_boundaries_and_destructive_access_gate() {`
- L300: `bool selected_entry_marquee_is_bounded() {`
- L309: `bool information_details_are_stable_across_repeated_entry() {`
- L344: `bool backup_details_replace_help_and_remain_stable() {`
- L396: `bool detail_snapshots_fail_closed_on_truncation_or_mismatch() {`
- L418: `void run(const char *name, bool (*test)()) {`
- L430: `int main() {`

### `tests/connected_session_test.cpp` (147 lines)
Includes: `connected_session.h`, `initializer_list`, `stdio.h`
- L19: `bool key_and_midi_share_lifecycle() {`
- L39: `bool cancellation_and_failure_require_cleanup() {`
- L57: `bool unidentified_rejected_and_unsupported_restricted() {`
- L81: `bool restart_disconnect_and_normal_exit_are_terminal() {`
- L97: `bool cleanup_prevents_stale_state_between_connections() {`
- L125: `void run(const char *name, bool (*test)()) {`
- L137: `int main() {`

### `tests/development_build_test.cpp` (37 lines)
Includes: `development_build.h`, `ctype.h`, `stdio.h`, `string.h`
- L9: `bool identifier_has_task_revision_format() {`
- L24: `int main() {`

### `tests/device_safety_test.cpp` (100 lines)
Includes: `engine_identity.h`, `writer.h`, `stdio.h`, `string.h`
- L22: `bool fm1_variants_are_authorized() {`
- L33: `bool smk37_is_detected_but_never_authorized() {`
- L46: `bool unknown_identity_is_never_authorized() {`
- L59: `bool fm1_application_write_preserves_boot_and_top() {`
- L70: `bool shared_protected_interval_remains_enforced() {`
- L80: `void run(const char *name, bool (*test)()) {`
- L92: `int main() {`

### `tests/diagnostic_log_test.cpp` (203 lines)
Includes: `diagnostic_log.h`, `stdio.h`, `string`, `utility`
- L13: `struct Node {`
- L20: `struct Storage {`
- L21: `struct File {`
- L27: `size_t write(const uint8_t *bytes, size_t length) {`
- L34: `void close() {`
- L45: `Node *get(const char *path) {`
- L51: `File open_append(const char *path) {`
- L62: `bool exists(const char *path) {`
- L66: `bool remove_file(const char *path) {`
- L74: `bool rename_file(const char *from, const char *to) {`
- L92: `bool append_line(Storage &storage) {`
- L96: `bool boundary_and_repeated_rotation() {`
- L118: `bool failure_does_not_expand_active_log() {`
- L138: `bool reopen_failure_preserves_archive() {`
- L151: `bool oversized_legacy_log_retained_once() {`
- L165: `bool rejects_directories_and_short_writes() {`
- L187: `int main() {`

### `tests/firmware_dispatch_test.cpp` (55 lines)
Includes: `firmware_dispatch.h`, `stdio.h`
- L13: `bool fwsc_uses_generic_ota() {`
- L21: `bool bin_preserves_raw_flash_path() {`
- L29: `bool unsupported_paths_fail_closed() {`
- L37: `void run(const char *name, bool (*test)()) {`
- L49: `int main() {`

### `tests/firmware_identity_test.cpp` (166 lines)
Includes: `firmware_identity.h`, `uboot_host.h`, `stdio.h`, `string.h`
- L37: `bool exact_verified_and_generic_learned_identities() {`
- L53: `bool identity_only_unknown_and_ambiguity_are_safe() {`
- L74: `bool build_hash_disambiguates_reused_identity() {`
- L88: `bool rescue_and_failed_query_fallbacks() {`
- L101: `bool incoming_package_identity_is_not_installed_identity() {`
- L109: `bool learned_record_requires_observed_installed_identity() {`
- L120: `bool session_evidence_retains_identity_without_capability_and_clears_stale_state() {`
- L149: `void run(const char *name, bool (*test)()) {`
- L155: `int main() {`

### `tests/fm1_installation_evidence_test.cpp` (166 lines)
Includes: `fm1_installation_evidence.h`, `stdio.h`, `string.h`, `type_traits`
- L22: `struct has_execute : std::false_type {};`
- L24: `struct has_execute<T, std::void_t<decltype(&T::execute)>> : std::true_type {};`
- L27: `struct has_install : std::false_type {};`
- L29: `struct has_install<T, std::void_t<decltype(&T::install)>> : std::true_type {};`
- L32: `struct has_write : std::false_type {};`
- L34: `struct has_write<T, std::void_t<decltype(&T::write)>> : std::true_type {};`
- L46: `bool is_unready(const Assessment &assessment) {`
- L51: `bool registered_profiles_remain_unready() {`
- L66: `bool unknown_profile_fails_closed() {`
- L80: `bool descriptive_evidence_is_not_authority() {`
- L101: `bool installation_critical_gaps_block() {`
- L119: `bool repeated_queries_are_deterministic() {`
- L131: `bool status_text_is_bounded_and_explicit() {`
- L145: `void run(const char *name, bool (*test)()) {`
- L157: `int main() {`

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

### `tests/fm1pkg_test.cpp` (1464 lines)
Includes: `fm1pkg.h`, `fm1pkg_import.h`, `stdio.h`, `string.h`, `string`, `vector`, `filesystem`, `limits`
- L25: `struct TestComponent {`
- L33: `void put16(std::vector<uint8_t> &data, size_t at, uint16_t value) {`
- L38: `void put32(std::vector<uint8_t> &data, size_t at, uint32_t value) {`
- L80: `struct Fixture {`
- L99: `fm1pkg::MemoryStream stream(fwsc);`
- L120: `class TrackingStream : public fw::Stream {`
- L126: `bool read_at(uint32_t offset, uint8_t *buf, size_t length) override {`
- L143: `class ShortByteWriter : public fm1pkg::ByteWriter {`
- L145: `bool write(const uint8_t *, size_t length) override {`
- L156: `class FailingPackageWriter : public fm1pkg::ByteWriter {`
- L160: `bool write(const uint8_t *data, size_t length) override {`
- L175: `fm1pkg::PackagingProfile fixture_registry_profile(Fixture &fixture);`
- L177: `bool build_fixture(Fixture &fixture, std::vector<uint8_t> *encoded, fm1pkg::Package *package = nullptr) {`
- L178: `fm1pkg::MemoryStream stream(fixture.fwsc);`
- L192: `bool sha256_known_vector() {`
- L199: `bool portable_streaming_range_extraction() {`
- L201: `TrackingStream source(fixture.fwsc);`
- L212: `fm1pkg::VectorByteWriter writer(&output);`
- L233: `bool portable_streaming_zero_length_range() {`
- L235: `fm1pkg::MemoryStream source(fixture.fwsc);`
- L241: `fm1pkg::VectorByteWriter writer(&output);`
- L255: `bool portable_streaming_range_validation() {`
- L257: `fm1pkg::MemoryStream source(fixture.fwsc);`
- L286: `bool portable_streaming_short_read_failure() {`
- L288: `TrackingStream source(fixture.fwsc);`
- L307: `bool portable_streaming_short_write_failure() {`
- L309: `fm1pkg::MemoryStream source(fixture.fwsc);`
- L327: `bool portable_streaming_is_deterministic() {`
- L329: `fm1pkg::MemoryStream source(fixture.fwsc);`
- L352: `bool exact_package_recognition() {`

### `tests/fm1pkg_writer_source_test.cpp` (211 lines)
Includes: `fm1pkg_writer_source.h`, `stdio.h`, `string.h`, `type_traits`
- L22: `struct has_apply : std::false_type {};`
- L24: `struct has_apply<T, std::void_t<decltype(&T::apply)>> : std::true_type {};`
- L27: `struct has_install_authority : std::false_type {};`
- L29: `struct has_install_authority<T, std::void_t<decltype(&T::installation_authority)>> : std::true_type {};`
- L36: `class FileStream : public fw::Stream {`
- L42: `bool open(const char *path) {`
- L52: `bool read_at(uint32_t offset, uint8_t *buffer, size_t length) override {`
- L62: `struct RecognisedFixture {`
- L67: `bool open() {`
- L82: `bool maps_application_sectors() {`
- L113: `bool rejects_non_exact_and_unknown_profiles() {`
- L135: `bool rejects_malformed_recognition_metadata() {`
- L148: `bool rejects_invalid_bounds_and_unsupported_operations() {`
- L171: `bool rejects_out_of_range_sector_reads() {`
- L191: `void run(const char *name, bool (*test)()) {`
- L203: `int main() {`

### `tests/fw_file_test.cpp` (535 lines)
Includes: `fw_file.h`, `stdint.h`, `stdio.h`, `string.h`, `string`, `vector`, `limits`
- L13: `struct MemoryStream : fw::Stream {`
- L18: `bool read_at(uint32_t offset, uint8_t *buf, size_t len) override {`
- L25: `struct RevisionStream : MemoryStream {`
- L31: `struct TestComponent {`
- L49: `void put16(std::vector<uint8_t> &b, size_t at, uint16_t value) {`
- L54: `void put32(std::vector<uint8_t> &b, size_t at, uint32_t value) {`
- L108: `std::vector<uint8_t> flash_data() {`
- L114: `std::vector<uint8_t> deweave(const std::vector<uint8_t> &physical) {`
- L121: `void reweave(const std::vector<uint8_t> &logical, std::vector<uint8_t> *physical) {`
- L126: `void repair_table_and_header(std::vector<uint8_t> *logical, uint16_t count) {`
- L161: `void set_uninterpreted_header_byte(std::vector<uint8_t> *physical, size_t offset, uint8_t value) {`
- L172: `bool has_observation(const fw::PackageContents &contents, fw::StructuralObservationCode code) {`
- L189: `bool components_equal(const fw::ComponentInfo &left, const fw::ComponentInfo &right) {`
- L202: `bool contents_equal(const fw::PackageContents &left, const fw::PackageContents &right) {`
- L219: `bool inspect_ok(MemoryStream &stream, fw::PackageContents *contents) {`
- L226: `bool valid_single_component() {`
- L244: `bool valid_multipart_package() {`
- L257: `bool unknown_component() {`
- L270: `bool unknown_component_types_101_and_102() {`
- L281: `bool truncated_header() {`
- L289: `bool truncated_component_data() {`
- L292: `MemoryStream stream(std::move(bytes));`
- L299: `bool invalid_offset() {`
- L301: `MemoryStream stream(std::move(bytes));`
- L327: `bool malformed_count_overflow() {`
- L329: `MemoryStream stream(std::move(bytes));`
- L349: `bool invalid_declared_size() {`
- L351: `MemoryStream stream(std::move(bytes));`
- L371: `bool component_crc_mismatch() {`
- L374: `MemoryStream stream(std::move(bytes));`

### `tests/help_ui_test.cpp` (215 lines)
Includes: `help_ui.h`, `home_ui.h`, `inspector_fonts.h`, `ui_keys.h`, `ui_typography.h`, `stdio.h`, `string.h`, `type_traits`
- L26: `struct has_callback : std::false_type {};`
- L28: `struct has_callback<T, std::void_t<decltype(&T::callback)>> : std::true_type {};`
- L31: `struct has_execute : std::false_type {};`
- L33: `struct has_execute<T, std::void_t<decltype(&T::execute)>> : std::true_type {};`
- L41: `bool topics_are_correct_and_bounded() {`
- L61: `bool home_i_opens_without_dispatch() {`
- L71: `bool close_inputs() {`
- L81: `bool direct_and_fn_scrolling() {`
- L98: `bool scroll_bounds_and_indicators() {`
- L114: `bool measured_word_wrapping() {`
- L127: `bool long_text_is_bounded() {`
- L144: `bool repeated_open_close_preserves_home() {`
- L157: `bool help_isolates_home_actions() {`
- L169: `bool help_mapping_is_context_local() {`
- L177: `bool topics_fit() {`
- L189: `void run_test(const char *name, bool (*test)()) {`
- L201: `int main() {`

### `tests/home_ui_test.cpp` (380 lines)
Includes: `contextual_ui.h`, `battery_ui.h`, `branding_ui.h`, `firmware_source_ui.h`, `firmware_delete.h`, `home_ui.h`, `inspector_fonts.h`, `sd_firmware_browser_ui.h`, `ui_keys.h`, `ui_presentation.h`
- L24: `bool visual_constants_fit_screen() {`
- L51: `bool action_labels_fit_without_shrinking() {`
- L75: `bool branded_header_geometry_and_title_fit() {`
- L102: `bool centralized_key_mapping() {`
- L118: `bool home_navigation_and_actions() {`
- L141: `bool firmware_source_navigation_and_dispatch() {`
- L159: `bool sd_browser_scrolls_and_dispatches() {`
- L186: `bool medium_typography_and_wrapping() {`
- L219: `bool file_details_navigation_is_read_only() {`
- L243: `bool firmware_delete_confirmation_and_scope() {`
- L278: `bool firmware_delete_selected_version_only() {`
- L279: `struct Storage {`
- L288: `bool matches(const char *path, uint32_t size) {`
- L293: `bool remove(const char *path) {`
- L322: `bool sd_favourite_options() {`
- L345: `bool navigation_never_dispatches() {`
- L357: `void run_test(const char *name, bool (*test)()) {`
- L364: `int main() {`

### `tests/hub_catalog_test.cpp` (1346 lines)
Includes: `sd_category_hints.h`, `hub_catalog.h`, `hub_availability.h`, `hub_browse_index.h`, `hub_sort.h`, `hub_cache_promotion.h`, `hub_cache_session.h`, `hub_cache_validation.h`, `stdio.h`, `string.h`
- L28: `struct ParseStats {`
- L35: `void append_bytes(std::vector<uint8_t> *output, const void *data, size_t length) {`
- L40: `void append_string(std::vector<uint8_t> *output, const char *value) {`
- L55: `bool valid_hub3_image(const std::vector<uint8_t> &image) {`
- L116: `struct PromotionFile {`
- L122: `struct PromotionFilesystem {`
- L127: `bool valid_hub3(const char *path) {`
- L131: `bool valid(const char *path) {`
- L137: `bool rename(const char *from, const char *to) {`
- L184: `bool fixed_layout_and_memory_bounds() {`
- L199: `bool checked_asset_and_date_parsing() {`
- L219: `bool actual_structure_ignores_nested_duplicates() {`
- L253: `bool filters_non_fm1_and_rejects_incomplete_updates() {`
- L322: `bool filters_external_packages_without_relaxing_package_bounds() {`
- L375: `bool cache_headers_offsets_and_legacy_layout() {`
- L420: `bool complete_december_catalogue_structure() {`
- L421: `struct ExternalFixtureEntry {`
- L579: `bool complete_hub3_creation_offsets_and_validation() {`
- L580: `struct BufferedPositionModel {`
- L603: `std::vector<uint8_t> browse_index(records.size());`
- L604: `struct ImageFile {`
- L608: `bool seek(uint32_t position) {`
- L613: `size_t read(uint8_t *out, size_t count) {`
- L703: `bool safe_hub3_promotion_and_rollback() {`
- L735: `bool validated_cache_session_reuse_and_invalidation() {`
- L736: `struct SessionInfo {`
- L767: `bool buffered_string_pool_validation() {`
- L768: `struct BufferFile {`
- L775: `bool seek(uint32_t offset) {`
- L781: `size_t read(uint8_t *output, size_t length) {`

### `tests/hub_catalog_update_test.cpp` (214 lines)
Includes: `hub_catalog_update.h`, `inspector_fonts.h`, `ui_typography.h`, `initializer_list`, `stdio.h`, `string.h`
- L15: `struct PersistentStore {`
- L21: `bool write(uint64_t value) {`
- L29: `bool first_attempt_and_rolling_boundary() {`
- L48: `bool reboot_and_failed_attempt() {`
- L64: `bool rejects_invalid_time_and_storage() {`
- L87: `bool wait_wording_and_geometry() {`
- L127: `bool local_time_and_daylight_saving() {`
- L172: `bool bounded_geo_response_and_refresh_policy() {`
- L199: `void run(const char *name, bool (*test)()) {`
- L205: `int main() {`

### `tests/hub_release_test.cpp` (81 lines)
Includes: `hub_release.h`, `stdio.h`, `string.h`, `string`
- L8: `struct Input {`
- L12: `static int read(void *context) {`
- L37: `bool urls() {`
- L48: `bool candidate_selection() {`
- L62: `bool malformed() {`
- L78: `int main() {`

### `tests/hub_security_test.cpp` (152 lines)
Includes: `hub_security.h`, `stdio.h`, `string.h`
- L11: `bool accepts_only_authenticated_hub_urls() {`
- L19: `bool constructs_only_safe_package_urls() {`
- L29: `bool restricts_redirects_to_https_hub() {`
- L44: `bool constructs_and_restricts_github_asset_requests() {`
- L61: `bool permits_only_bounded_github_redirects() {`
- L78: `bool selects_cache_before_network_and_classifies_statuses() {`
- L96: `bool accepts_only_safe_fwsc_basenames() {`
- L107: `bool classifies_tls_failures_without_overclaiming() {`
- L117: `bool retries_only_pretransfer_transport_failures_once() {`
- L134: `void run(const char *name, bool (*test)()) {`
- L140: `int main() {`

### `tests/hub_ui_test.cpp` (897 lines)
Includes: `firmware_category_ui.h`, `advanced_ui.h`, `help_ui.h`, `home_ui.h`, `hub_ui.h`, `inspector_fonts.h`, `modes.h`, `search_ui.h`, `ui_keys.h`, `ui_presentation.h`
- L34: `struct has_execute : std::false_type {};`
- L36: `struct has_execute<T, std::void_t<decltype(&T::execute)>> : std::true_type {};`
- L48: `bool category_order_and_labels() {`
- L74: `bool completed_download_navigation() {`
- L90: `bool restart_destination_is_one_explicit_mode() {`
- L101: `bool timeout_retry_boot_request_is_one_shot() {`
- L129: `bool context_local_key_mapping() {`
- L166: `bool options_geometry_labels_and_filter_wording() {`
- L205: `bool sort_menu_labels_and_navigation() {`
- L233: `bool options_navigation_and_action_dispatch() {`
- L282: `struct Shortcut {`
- L308: `bool options_return_preserves_category_selection() {`
- L319: `bool firmware_list_navigation_and_preservation() {`
- L345: `bool metadata_and_file_sizes() {`
- L369: `bool local_sd_row_label() {`
- L380: `bool transfer_progress_calculation_and_geometry() {`
- L415: `bool local_loading_feedback() {`
- L438: `bool transfer_stage_transitions_and_wording() {`
- L489: `bool transfer_cancellation_and_failure_presentation() {`
- L514: `bool transfer_error_messages_fit() {`
- L566: `bool measured_description_wrapping() {`
- L580: `bool long_description_has_no_ui_line_cap() {`
- L598: `bool help_topics_and_action_isolation() {`
- L616: `bool catalogue_attribution_and_creator_details() {`
- L652: `bool shared_help_regressions() {`
- L672: `bool hub_favourite_options() {`
- L696: `bool contextual_actions_fit() {`
- L721: `bool numeric_search_input_is_not_a_soft_key() {`
- L737: `bool search_lifetime_editing_and_indication() {`
- L758: `bool browser_titles_and_counter_geometry() {`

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

### `tests/installation_log_test.cpp` (294 lines)
Includes: `installation_log.h`, `stdio.h`, `string.h`
- L13: `struct MemoryStorage : installation_log::Storage {`
- L20: `bool create(const char *path, const char *text) override {`
- L27: `bool append(const char *, const char *text) override {`
- L37: `installation_log::Metadata metadata() {`
- L48: `bool human_readable_format_and_elapsed_time() {`
- L70: `bool filenames_and_identifiers_are_unique_and_strict() {`
- L86: `bool retention_keeps_only_newest_bounded_identifiers() {`
- L101: `bool operation_events_keep_order_and_complete_diagnostics() {`
- L134: `bool bounded_queue_reports_overflow_without_reordering_retained_events() {`
- L154: `bool representative_installation_batches_drain_without_event_loss() {`
- L236: `bool missing_metadata_is_explicit_and_not_invented() {`
- L251: `bool storage_failures_are_nonfatal_and_bounded() {`
- L273: `void run(const char *name, bool (*test)()) {`
- L280: `int main() {`

### `tests/installation_log_viewer_test.cpp` (105 lines)
Includes: `installation_log_viewer.h`, `stdio.h`, `string.h`, `inspector_fonts.h`
- L15: `bool selection_and_visibility() {`
- L30: `bool horizontal_scrolling_state() {`
- L43: `bool measured_wrapping_and_long_strings() {`
- L66: `bool wrapped_navigation_and_position_preservation() {`
- L91: `void run(const char *name, bool (*test)()) {`
- L98: `int main() {`

### `tests/installation_ui_test.cpp` (447 lines)
Includes: `installation_ui.h`, `stdio.h`, `string.h`, `initializer_list`, `help_ui.h`, `battery_ui.h`, `inspector_fonts.h`
- L16: `bool preparation_failure_copy_and_details_fit() {`
- L43: `bool connection_timeout_explains_saved_file_and_retry() {`
- L85: `bool confirmation_actions_and_transition_guard() {`
- L104: `bool jamesos_to_shrub_warning_is_exact_and_advisory() {`
- L130: `bool unrelated_firmware_combinations_have_no_warning() {`
- L141: `bool measured_and_indeterminate_progress_mapping() {`
- L162: `bool installation_copy_fits_display() {`
- L184: `bool inactivity_is_detected_without_progress_callbacks() {`
- L208: `bool writing_timer_and_scanner_are_serviced_periodically() {`
- L242: `bool measured_progress_resumes_and_stage_transitions_win() {`
- L283: `bool result_distinctions_are_evidence_based() {`
- L341: `bool completion_headlines_rotate_and_wrap() {`
- L359: `bool completion_name_fallback_and_geometry_fit() {`
- L397: `bool geometry_typography_and_wrapping_fit() {`
- L423: `void run(const char *name, bool (*test)()) {`
- L430: `int main() {`

### `tests/official_legacy_ota_hardware_enabled_test.cpp` (43 lines)
Includes: `stdio.h`, `official_legacy_ota_hardware.h`
- L11: `namespace official_legacy_ota_hardware {`
- L26: `int main() {`

### `tests/official_legacy_ota_test.cpp` (1125 lines)
Includes: `official_legacy_ota.h`, `official_legacy_ota_hardware.h`, `official_legacy_ota_transport.h`, `stdio.h`, `string.h`, `utility`, `vector`
- L11: `namespace ota = official_legacy_ota;`
- L12: `namespace transport = official_legacy_ota_transport;`
- L18: `struct MemoryStream : fw::Stream {`
- L23: `bool read_at(uint32_t offset, uint8_t *out, size_t length) override {`
- L30: `struct Component { const char *name; uint16_t type; std::vector<uint8_t> data; };`
- L32: `void put32(std::vector<uint8_t> &b, size_t at, uint32_t v) {`
- L35: `std::vector<uint8_t> bytes(size_t n, uint8_t seed) {`
- L70: `std::vector<uint8_t> fixture_loader(const char *identity) {`
- L78: `struct Fixture {`
- L98: `std::vector<uint8_t> frame(uint8_t cmd, const std::vector<uint8_t> &payload = {}) {`
- L104: `std::vector<uint8_t> request(uint8_t seq, uint32_t address, uint32_t n) {`
- L107: `std::vector<uint8_t> capability(const ota::SessionConfig &c, bool good = true) {`
- L114: `const char *capability_name(ota::CapabilityObservation observation) {`
- L154: `bool framing_vectors_and_maximum_response() {`
- L181: `bool midi_discovery_and_reenumeration_generation() {`
- L209: `bool fragmented_multiple_and_unrelated_midi() {`
- L233: `bool mode_selection_branches() {`
- L289: `bool rescue_loader_starts_application_without_package_loader_stage() {`
- L313: `bool migration_restrictions() {`
- L324: `bool tagged_complete_sequence_and_opaque_read() {`
- L343: `bool community_completion_wrong_loader_and_source_failures() {`
- L361: `bool community_activation_wait_follows_kick_and_bounds_first_request() {`
- L386: `bool invalid_requests_reconnect_timeout_and_final_build() {`
- L406: `bool final_identity_readiness_window_is_extended_only_after_application_reconnect() {`
- L502: `bool explicit_authorization_refusal_and_transfer_idle_boundary() {`
- L533: `bool active_transfer_disconnects_resume_by_validated_identity() {`
- L575: `bool active_transfer_reconnect_is_bounded_and_fails_closed() {`
- L601: `class FakeLink : public transport::Link {`
- L608: `transport::IoResult write(const uint8_t *, size_t length, uint32_t, size_t *moved) override {`
- L612: `transport::IoResult read(uint8_t *, size_t, uint32_t timeout, size_t *received) override {`

### `tests/ota_capability_test.cpp` (200 lines)
Includes: `ota_capability.h`, `stdio.h`, `string.h`, `vector`
- L21: `std::vector<uint8_t> pack7(const std::vector<uint8_t> &raw) {`
- L39: `std::vector<uint8_t> frame_for(uint8_t command, std::vector<uint8_t> payload) {`
- L48: `std::vector<uint8_t> frame_for(std::vector<uint8_t> payload) {`
- L76: `bool valid_response() {`
- L91: `bool incorrect_length() {`
- L101: `bool invalid_framing_and_checksum() {`
- L112: `bool unsupported_values() {`
- L122: `bool malformed_fields() {`
- L134: `bool exact_refusal_is_distinct_from_malformed() {`
- L145: `bool bootloader_info_is_strictly_parsed() {`
- L178: `void run(const char *name, bool (*test)()) {`
- L190: `int main() {`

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

### `tests/recognition_test.cpp` (377 lines)
Includes: `recognition.h`, `stdio.h`, `string.h`, `type_traits`
- L22: `struct has_install_allowed : std::false_type {};`
- L24: `struct has_install_allowed<T, std::void_t<decltype(&T::install_allowed)>> : std::true_type {};`
- L27: `struct has_install_eligible : std::false_type {};`
- L29: `struct has_install_eligible<T, std::void_t<decltype(&T::install_eligible)>> : std::true_type {};`
- L32: `struct has_flash_destination : std::false_type {};`
- L34: `struct has_flash_destination<T, std::void_t<decltype(&T::flash_destination)>> : std::true_type {};`
- L88: `bool add_ok(recognition::Registry &registry, const recognition::Rule &rule) {`
- L103: `bool has_warning(const recognition::Report &report, recognition::WarningCode code) {`
- L110: `bool has_conflict(const recognition::Report &report, recognition::ConflictKind kind) {`
- L117: `bool valid_fwsc_no_known_family() {`
- L130: `bool unknown_fwsc_identity() {`
- L140: `bool weak_filename_hint_only() {`
- L159: `bool strong_structure_without_family() {`
- L172: `bool recognised_family_verified_markers() {`
- L195: `bool ambiguous_family_markers() {`
- L209: `bool conflicting_version_claims() {`
- L222: `bool malformed_artifact() {`
- L232: `bool crc_corrupted_artifact() {`
- L242: `bool raw_one_mib_image() {`
- L256: `bool smaller_raw_binary() {`
- L268: `bool ota_component_role_ambiguity() {`
- L282: `bool registry_capacity_limits() {`
- L303: `bool evidence_capacity_limits() {`
- L330: `bool no_installation_authority() {`
- L347: `void run(const char *name, bool (*test)()) {`
- L359: `int main() {`

### `tests/rescue_ui_test.cpp` (123 lines)
Includes: `contextual_ui.h`, `help_ui.h`, `inspector_fonts.h`, `rescue_ui.h`, `ui_typography.h`, `stdio.h`, `string.h`
- L23: `bool soft_keys_only_dispatch_available_actions() {`
- L37: `bool legacy_confirmation_keys_are_preserved() {`
- L46: `bool action_labels_fit() {`
- L60: `bool rescue_body_geometry_preserves_safety_text() {`
- L104: `void run_test(const char *name, bool (*test)()) {`
- L116: `int main() {`

### `tests/sd_readonly_test.cpp` (990 lines)
Includes: `firmware_category_ui.h`, `favourite_digest_cache.h`, `sd_readonly_core.h`, `sd_firmware_browser_ui.h`, `sd_session_index.h`, `firmware_catalog_owner.h`, `stdint.h`, `stdio.h`, `string.h`, `algorithm`
- L20: `struct FakeFileRecord {`
- L29: `struct FakeFilesystem {`
- L30: `struct File {`
- L36: `bool seek(uint32_t offset) {`
- L41: `size_t read(uint8_t *buffer, size_t length) {`
- L49: `void close() {`
- L55: `struct ListedEntry {`
- L61: `struct Directory {`
- L73: `bool open_read(const char *path, File *out) {`
- L85: `sdreadonly::DirectoryStatus scan_directory(const char *path, sdreadonly::DirectoryVisitor visitor, void *context) {`
- L100: `using TestStream = sdreadonly::BasicSdFileStream<FakeFilesystem>;`
- L103: `struct has_write : std::false_type {};`
- L105: `struct has_write<T, std::void_t<decltype(&T::write)>> : std::true_type {};`
- L107: `struct has_append : std::false_type {};`
- L109: `struct has_append<T, std::void_t<decltype(&T::append)>> : std::true_type {};`
- L111: `struct has_truncate : std::false_type {};`
- L113: `struct has_truncate<T, std::void_t<decltype(&T::truncate)>> : std::true_type {};`
- L115: `struct has_erase : std::false_type {};`
- L117: `struct has_erase<T, std::void_t<decltype(&T::erase)>> : std::true_type {};`
- L143: `FakeFileRecord make_file(const char *path, std::vector<uint8_t> bytes) {`
- L151: `bool stream_open_close_and_bounds() {`
- L155: `TestStream stream(fs);`
- L180: `bool stream_failures_and_reopen() {`
- L189: `TestStream stream(fs);`
- L212: `struct CancelState {`
- L217: `bool cancel_on_poll(void *opaque) {`
- L223: `bool stream_cancellation() {`
- L226: `TestStream stream(fs);`
- L246: `FakeFilesystem::Directory root(const char *path, std::vector<FakeFilesystem::ListedEntry> entries) {`
- L250: `bool catalog_empty_missing_and_filters() {`

### `tests/system_time_test.cpp` (54 lines)
Includes: `system_time.h`, `stdio.h`
- L10: `bool validates_and_formats_utc_time() {`
- L18: `bool rejects_unavailable_or_invalid_time() {`
- L27: `bool reuses_valid_time_and_requires_invalid_time_sync() {`
- L34: `bool sync_timeout_is_bounded() {`
- L41: `void run(const char *name, bool (*test)()) {`
- L47: `int main() {`

### `tests/ui_key_repeat_test.cpp` (109 lines)
Includes: `ui_key_repeat.h`, `contextual_ui.h`, `hub_ui.h`, `wifi_ui.h`, `stdio.h`, `initializer_list`
- L12: `bool tap_and_hold() {`
- L29: `bool reset_and_change_direction() {`
- L44: `bool single_press_actions() {`
- L56: `bool slow_frames_and_rollover() {`
- L70: `bool navigation_only_mapping() {`
- L93: `int main() {`
- L94: `struct Test { const char *name; bool (*run)(); };`
