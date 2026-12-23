# Sd Readonly Map

Navigation index only; source files are authoritative.

### `src/catalogue_wait_ui.h` (56 lines)
Includes: `Arduino.h`, `hub_ui.h`, `inspector_fonts.h`, `ui.h`, `ui_presentation.h`
- L12: `namespace catalogue_wait_ui {`
- L13: `struct Screen {`
- L33: `void service() {`
- L43: `static void service_callback(void *context) {`
- L48: `static void draw_bar(uint8_t phase) {`

### `src/firmware_catalog_owner.h` (33 lines)
Includes: `new`, `sd_readonly_core.h`
- L7: `namespace sdreadonly {`
- L15: `class FirmwareCatalogOwner {`

### `src/hub_catalog.cpp` (551 lines)
Includes: `hub_catalog.h`, `ctype.h`, `stdio.h`, `string.h`, `limits`
- L9: `namespace hub_catalog {`
- L12: `void set_error(char *error, size_t size, const char *message) {`
- L16: `const char *trim(const char *line) {`
- L21: `bool line_key(const char *line, const char *key, const char **value) {`
- L34: `enum StringResult : uint8_t { STRING_MISSING, STRING_NULL, STRING_OK, STRING_TOO_LONG, STRING_BAD };`
- L86: `enum NumberResult : uint8_t { NUMBER_MISSING, NUMBER_NULL, NUMBER_OK, NUMBER_BAD };`
- L88: `NumberResult json_u32(const char *line, const char *key, uint32_t *output) {`
- L105: `int braces_delta(const char *line) {`
- L125: `bool array_item(const char *line, char *output, size_t capacity) {`
- L134: `bool leap(int year) {`
- L138: `bool valid_date(int year, int month, int day) {`
- L145: `uint32_t days_from_1970(int year, int month, int day) {`
- L155: `bool parse_asset_id(const char *value, uint64_t *asset_id) {`
- L168: `bool parse_added_date(const char *value, uint16_t *days) {`
- L179: `bool parse_published_time(const char *value, uint32_t *utc_seconds) {`
- L192: `bool canonical_release(const char *repo, const char *tag, const char *release) {`
- L228: `bool valid_sha256(const char *value) {`
- L235: `size_t stored_string_bytes(const ParsedEntry &entry) {`
- L244: `bool assign_string_offsets(ParsedEntry *entry, uint16_t base_offset, uint16_t *end_offset) {`
- L274: `uint32_t hub3_records_end(const Hub3Header &header) {`
- L278: `bool valid_hub2_header(const Hub2Header &header, uint32_t file_size) {`
- L284: `bool valid_hub3_header(const Hub3Header &header, uint32_t file_size) {`
- L293: `bool valid_hub3_record(const HubRecord &record, uint32_t strings_size) {`
- L317: `void Parser::reset() {`
- L332: `void Parser::begin_entry() {`
- L347: `bool Parser::finish_entry(ParsedEntry *entry, char *error, size_t error_size) {`
- L543: `bool Parser::finish(char *error, size_t error_size) const {`

### `src/hub_catalog.h` (146 lines)
Includes: `stddef.h`, `stdint.h`
- L6: `namespace hub_catalog {`
- L17: `enum ChipCompat : uint8_t { CHIP_OLD = 0, CHIP_NEW = 1, CHIP_ANY = 2 };`
- L19: `struct __attribute__((packed)) HubEntry {`
- L32: `enum MetadataFlag : uint16_t {`
- L46: `struct __attribute__((packed)) HubMetadata {`
- L59: `struct __attribute__((packed)) HubRecord {`
- L64: `struct __attribute__((packed)) Hub2Header {`
- L69: `struct __attribute__((packed)) Hub3Header {`
- L82: `struct ParsedEntry {`
- L92: `enum ConsumeResult : uint8_t {`
- L99: `class Parser {`
- L101: `void reset();`
- L104: `bool finish(char *error, size_t error_size) const;`
- L107: `enum ArrayField : uint8_t { ARRAY_NONE = 0, ARRAY_KIND, ARRAY_DEVICES };`
- L122: `void begin_entry();`
- L123: `bool finish_entry(ParsedEntry *entry, char *error, size_t error_size);`
- L126: `bool parse_asset_id(const char *value, uint64_t *asset_id);`
- L127: `bool parse_added_date(const char *value, uint16_t *days);`
- L128: `bool parse_published_time(const char *value, uint32_t *utc_seconds);`
- L129: `bool canonical_release(const char *repo, const char *tag, const char *release);`
- L132: `bool valid_sha256(const char *value);`
- L133: `size_t stored_string_bytes(const ParsedEntry &entry);`
- L136: `bool valid_hub2_header(const Hub2Header &header, uint32_t file_size);`
- L137: `bool valid_hub3_header(const Hub3Header &header, uint32_t file_size);`
- L138: `bool valid_hub3_record(const HubRecord &record, uint32_t strings_size);`
- L139: `uint32_t hub3_records_end(const Hub3Header &header);`

### `src/hub_catalog_update.h` (96 lines)
Includes: `stdint.h`, `stddef.h`, `stdio.h`, `time.h`, `limits`, `system_time.h`, `hub_local_time.h`
- L12: `namespace hub_catalog_update {`
- L16: `enum Status : uint8_t { READY, CLOCK_REQUIRED, WAIT, CLOCK_BEHIND, STORAGE_ERROR };`
- L17: `struct Decision {`
- L25: `inline Decision evaluate(bool readable, uint64_t last_attempt, time_t now) {`
- L40: `Decision inspect(Store &store, time_t now) {`
- L49: `Decision reserve(Store &store, time_t now) {`
- L58: `inline bool format_next_attempt(uint64_t epoch, const char *zone, char *output, size_t size) {`
- L65: `struct tm local = {};`
- L83: `inline void format_wait(uint32_t seconds, char *output, size_t size) {`

### `src/sd_catalog_page.h` (97 lines)
Includes: `sd_readonly_core.h`
- L5: `namespace sdreadonly {`
- L9: `class CatalogPage {`
- L33: `bool move(FirmwareCatalog &catalog, CatalogOptions options, Scan scan, bool previous) {`
- L52: `bool refresh(FirmwareCatalog &catalog, CatalogOptions options, Scan scan) {`
- L63: `enum Direction { FIRST, AFTER, BEFORE, ANCHOR };`
- L65: `static void copy_path(char (&destination)[MAX_CATALOG_PATH], const char *source) {`

### `src/sd_category_hints.h` (96 lines)
Includes: `string.h`, `strings.h`, `firmware_category_ui.h`, `hub_catalog.h`, `hub_security.h`, `sd_readonly_core.h`
- L11: `namespace firmware_category_ui {`
- L16: `class SdHints {`
- L20: `void prepare(const sdreadonly::FirmwareCatalog &catalog, uint32_t generation) {`
- L32: `void observe(const hub_catalog::HubEntry &entry) {`
- L52: `void finish(bool success) {`
- L83: `struct Row {`

### `src/sd_firmware_browser_ui.cpp` (384 lines)
Includes: `sd_firmware_browser_ui.h`, `firmware_category_ui.h`, `sd_session_index.h`, `stdio.h`, `string.h`, `Arduino.h`, `inspector_fonts.h`, `firmware_delete.h`, `sdcard.h`, `ui.h`
- L8: `namespace sd_firmware_browser_ui {`
- L12: `void normalize(State *state, uint16_t item_count, uint8_t visible_rows) {`
- L29: `State initial_state(uint16_t item_count, uint16_t selection, uint8_t visible_rows) {`
- L61: `bool selection_visible(const State &state, uint16_t item_count, uint8_t visible_rows) {`
- L66: `uint16_t item_count(const CatalogView &view) {`
- L75: `bool catalog_index(const CatalogView &view, uint16_t item_index, uint16_t *catalog_index_out) {`
- L88: `const sdreadonly::CatalogEntry *entry(const CatalogView &view, uint16_t item_index) {`
- L93: `void format_position(const CatalogView &view, const State &state, char *output, size_t size) {`
- L107: `State initial_state(const CatalogView &view, uint16_t selection, uint8_t visible_rows) {`
- L131: `bool selection_visible(const State &state, const CatalogView &view, uint8_t visible_rows) {`
- L135: `bool restore_path(State *state, const CatalogView &view, const char *path, uint8_t visible_rows) {`
- L157: `OptionAction option_action(uint8_t index, bool has_selected) {`
- L165: `const char *option_label(OptionAction action, bool starred, bool favourites_only) {`
- L174: `bool is_favourite(const CatalogView &view, const sdreadonly::CatalogEntry &entry) {`
- L181: `ui_present::ListIcon row_icon(const CatalogView &view, const sdreadonly::CatalogEntry &entry) {`
- L190: `uint16_t maximum_detail_scroll(uint16_t line_count) {`
- L213: `const char *file_type_hint(sdreadonly::ExtensionHint extension) {`
- L220: `const char *source_directory_name(uint8_t root_index) {`
- L225: `void format_file_size(uint32_t bytes, char *output, size_t output_size) {`
- L253: `namespace sd_firmware_browser_ui {`
- L255: `OptionAction show_options(bool has_selected, bool starred, bool favourites_only) {`
- L317: `bool show_file_details(const sdreadonly::CatalogEntry &selected, const char *title, bool allow_delete) {`

### `src/sd_firmware_browser_ui.h` (104 lines)
Includes: `stdint.h`, `contextual_ui.h`, `sd_readonly_core.h`, `sd_catalog_page.h`, `firmware_favourites.h`, `ui_presentation.h`
- L11: `namespace sdreadonly { class SessionIndex; }`
- L13: `namespace sd_firmware_browser_ui {`
- L23: `enum Effect : uint8_t {`
- L33: `struct State {`
- L38: `struct CatalogView {`
- L48: `enum OptionAction : uint8_t {`
- L52: `uint8_t option_count(bool has_selected);`
- L53: `OptionAction option_action(uint8_t index, bool has_selected);`
- L54: `const char *option_label(OptionAction action, bool starred, bool favourites_only);`
- L55: `bool is_favourite(const CatalogView &view, const sdreadonly::CatalogEntry &entry);`
- L56: `ui_present::ListIcon row_icon(const CatalogView &view, const sdreadonly::CatalogEntry &entry);`
- L58: `enum DetailEffect : uint8_t {`
- L65: `struct DetailState {`
- L75: `uint16_t item_count(const CatalogView &view);`
- L76: `bool catalog_index(const CatalogView &view, uint16_t item_index, uint16_t *catalog_index);`
- L77: `const sdreadonly::CatalogEntry *entry(const CatalogView &view, uint16_t item_index);`
- L78: `void format_position(const CatalogView &view, const State &state, char *output, size_t size);`
- L90: `uint16_t maximum_detail_scroll(uint16_t line_count);`
- L91: `const char *file_type_hint(sdreadonly::ExtensionHint extension);`
- L92: `const char *source_directory_name(uint8_t root_index);`
- L93: `void format_file_size(uint32_t bytes, char *output, size_t output_size);`
- L96: `OptionAction show_options(bool has_selected, bool starred, bool favourites_only);`

### `src/sd_readonly.cpp` (126 lines)
Includes: `sd_readonly.h`, `stdio.h`
- L5: `namespace sdreadonly {`
- L7: `bool ArduinoReadOnlyFilesystem::open_read(const char *path, File *out) {`
- L18: `ArduinoReadOnlyFilesystem &read_only_filesystem() {`
- L23: `DirectoryStatus ArduinoReadOnlyFilesystem::scan_directory(const char *path, DirectoryVisitor visitor, void *context) {`
- L47: `void scan_firmware_catalog(FirmwareCatalog *catalog, const CatalogOptions &options) {`
- L54: `bool probe_stream_size(void *context, uint32_t *size) {`
- L58: `inspection::ErrorCategory probe_stream_error(void *context) {`
- L68: `void close_stream(void *context) {`
- L72: `void publish_open_failure(StreamStatus status, inspection::Result *result) {`

### `src/sd_readonly.h` (51 lines)
Includes: `SD.h`, `inspection_service.h`, `sd_readonly_core.h`
- L9: `namespace sdreadonly {`
- L11: `class ArduinoReadOnlyFile {`
- L17: `void close() {`
- L27: `class ArduinoReadOnlyFilesystem {`
- L29: `using File = ArduinoReadOnlyFile;`
- L31: `bool open_read(const char *path, File *out);`
- L32: `DirectoryStatus scan_directory(const char *path, DirectoryVisitor visitor, void *context);`
- L35: `ArduinoReadOnlyFilesystem &read_only_filesystem();`
- L37: `class SdFileStream final : public BasicSdFileStream<ArduinoReadOnlyFilesystem> {`
- L43: `void scan_firmware_catalog(FirmwareCatalog *catalog, const CatalogOptions &options = CatalogOptions{});`

### `src/sd_readonly_core.h` (403 lines)
Includes: `ctype.h`, `stddef.h`, `stdint.h`, `string.h`, `fw_file.h`
- L13: `namespace sdreadonly {`
- L15: `using CancelCallback = bool (*)(void *context);`
- L17: `enum class StreamStatus : uint8_t {`
- L33: `class BasicSdFileStream : public fw::Stream {`
- L35: `using File = typename FileSystem::File;`
- L45: `bool open(const char *path) {`
- L64: `void close() {`
- L73: `bool current_size(uint32_t *out) {`
- L85: `void set_cancel_callback(CancelCallback callback, void *context = nullptr) {`
- L90: `void clear_cancel_callback() {`
- L95: `bool read_at(uint32_t offset, uint8_t *buffer, size_t length) override {`
- L117: `bool fail(StreamStatus status) {`
- L122: `void reset(StreamStatus status) {`
- L144: `enum ExtensionHint : uint8_t {`
- L151: `using FilterMask = uint8_t;`
- L158: `enum class DirectoryStatus : uint8_t {`
- L164: `struct DirectoryEntry {`
- L171: `using DirectoryVisitor = bool (*)(void *context, const DirectoryEntry &entry);`
- L173: `struct CatalogEntry {`
- L181: `struct CatalogReport {`
- L197: `struct CatalogOptions {`
- L217: `class FirmwareCatalog {`
- L219: `void clear() {`
- L233: `void scan(FileSystem &filesystem, const CatalogOptions &options = CatalogOptions{}) {`
- L252: `struct ScanContext {`
- L259: `static void increment(uint16_t &value) {`
- L263: `static bool ends_with_ci(const char *value, const char *suffix) {`
- L275: `static ExtensionHint extension_hint(const char *name) {`
- L282: `static const char *base_name(const char *name) {`
- L287: `static bool build_path(const char *root, const char *name, char *path, size_t path_capacity) {`

### `src/sd_session_index.h` (214 lines)
Includes: `strings.h`, `sd_readonly_core.h`, `ui_presentation.h`, `Arduino.h`, `memory`, `new`
- L14: `namespace sdreadonly {`
- L20: `class SessionIndex {`
- L27: `void invalidate() {`
- L37: `bool capture(FirmwareCatalog &catalog, CatalogOptions options, Scan scan) {`
- L50: `void load_page(FirmwareCatalog &catalog, CatalogOptions options, bool favourites_only = false) {`
- L58: `DirectoryStatus scan_directory(const char *root, DirectoryVisitor visitor, void *context) const {`
- L73: `CatalogEntry entry(uint16_t i) const {`
- L87: `uint16_t find(const CatalogEntry &entry) const {`
- L110: `bool favourite(uint16_t i) const {`
- L113: `void set_favourite(uint16_t i, bool value) {`
- L119: `bool may_match_size(uint32_t size) const {`
- L127: `void observe_category(const char *name, uint32_t size, ui_present::ListIcon icon) {`
- L137: `void clear_categories() {`
- L141: `ui_present::ListIcon category(uint16_t i) const {`
- L153: `struct Record {`
- L160: `struct Capture {`
- L165: `static bool collect(void *opaque, const CatalogEntry &candidate) {`
- L170: `static const char *base_name(const char *path) {`
- L176: `void add(const CatalogEntry &entry) {`
- L203: `inline std::unique_ptr<SessionIndex> make_session_index() {`
- L208: `std::unique_ptr<SessionIndex> index(new (std::nothrow) SessionIndex);`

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
