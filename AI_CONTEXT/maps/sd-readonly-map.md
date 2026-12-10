# Sd Readonly Map

Navigation index only; source files are authoritative.

### `src/firmware_catalog_owner.h` (33 lines)
Includes: `new`, `sd_readonly_core.h`
- L7: `namespace sdreadonly {`
- L15: `class FirmwareCatalogOwner {`

### `src/sd_firmware_browser_ui.cpp` (281 lines)
Includes: `sd_firmware_browser_ui.h`, `stdio.h`, `string.h`, `Arduino.h`, `inspector_fonts.h`, `ui.h`, `ui_presentation.h`, `ui_typography.h`
- L6: `namespace sd_firmware_browser_ui {`
- L10: `void normalize(State *state, uint16_t item_count, uint8_t visible_rows) {`
- L27: `State initial_state(uint16_t item_count, uint16_t selection, uint8_t visible_rows) {`
- L59: `bool selection_visible(const State &state, uint16_t item_count, uint8_t visible_rows) {`
- L64: `uint16_t item_count(const CatalogView &view) {`
- L73: `bool catalog_index(const CatalogView &view, uint16_t item_index, uint16_t *catalog_index_out) {`
- L86: `const sdreadonly::CatalogEntry *entry(const CatalogView &view, uint16_t item_index) {`
- L91: `State initial_state(const CatalogView &view, uint16_t selection, uint8_t visible_rows) {`
- L104: `bool selection_visible(const State &state, const CatalogView &view, uint8_t visible_rows) {`
- L108: `bool restore_path(State *state, const CatalogView &view, const char *path, uint8_t visible_rows) {`
- L128: `uint16_t maximum_detail_scroll(uint16_t line_count) {`
- L132: `DetailEffect detail_transition(DetailState *state, uint16_t line_count, contextual_ui::Input input) {`
- L149: `const char *file_type_hint(sdreadonly::ExtensionHint extension) {`
- L156: `const char *source_directory_name(uint8_t root_index) {`
- L161: `void format_file_size(uint32_t bytes, char *output, size_t output_size) {`
- L187: `namespace sd_firmware_browser_ui {`
- L222: `void show_file_details(const sdreadonly::CatalogEntry &selected, const char *title) {`

### `src/sd_firmware_browser_ui.h` (76 lines)
Includes: `stdint.h`, `contextual_ui.h`, `sd_readonly_core.h`
- L8: `namespace sd_firmware_browser_ui {`
- L18: `enum Effect : uint8_t {`
- L26: `struct State {`
- L31: `struct CatalogView {`
- L36: `enum DetailEffect : uint8_t {`
- L42: `struct DetailState {`
- L52: `uint16_t item_count(const CatalogView &view);`
- L53: `bool catalog_index(const CatalogView &view, uint16_t item_index, uint16_t *catalog_index);`
- L54: `const sdreadonly::CatalogEntry *entry(const CatalogView &view, uint16_t item_index);`
- L64: `DetailEffect detail_transition(DetailState *state, uint16_t line_count, contextual_ui::Input input);`
- L65: `uint16_t maximum_detail_scroll(uint16_t line_count);`
- L66: `const char *file_type_hint(sdreadonly::ExtensionHint extension);`
- L67: `const char *source_directory_name(uint8_t root_index);`
- L68: `void format_file_size(uint32_t bytes, char *output, size_t output_size);`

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

### `src/sd_readonly_core.h` (378 lines)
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
- L195: `struct CatalogOptions {`
- L207: `class FirmwareCatalog {`
- L209: `void clear() {`
- L223: `void scan(FileSystem &filesystem, const CatalogOptions &options = CatalogOptions{}) {`
- L242: `struct ScanContext {`
- L249: `static void increment(uint16_t &value) {`
- L253: `static bool ends_with_ci(const char *value, const char *suffix) {`
- L265: `static ExtensionHint extension_hint(const char *name) {`
- L272: `static const char *base_name(const char *name) {`
- L277: `static bool build_path(const char *root, const char *name, char *path, size_t path_capacity) {`

### `tests/sd_readonly_test.cpp` (402 lines)
Includes: `sd_readonly_core.h`, `firmware_catalog_owner.h`, `stdint.h`, `stdio.h`, `string.h`, `algorithm`, `string`, `type_traits`, `utility`, `vector`
- L16: `struct FakeFileRecord {`
- L25: `struct FakeFilesystem {`
- L26: `struct File {`
- L32: `bool seek(uint32_t offset) {`
- L37: `size_t read(uint8_t *buffer, size_t length) {`
- L45: `void close() {`
- L51: `struct ListedEntry {`
- L57: `struct Directory {`
- L68: `bool open_read(const char *path, File *out) {`
- L80: `sdreadonly::DirectoryStatus scan_directory(const char *path, sdreadonly::DirectoryVisitor visitor, void *context) {`
- L94: `using TestStream = sdreadonly::BasicSdFileStream<FakeFilesystem>;`
- L97: `struct has_write : std::false_type {};`
- L99: `struct has_write<T, std::void_t<decltype(&T::write)>> : std::true_type {};`
- L101: `struct has_append : std::false_type {};`
- L103: `struct has_append<T, std::void_t<decltype(&T::append)>> : std::true_type {};`
- L105: `struct has_truncate : std::false_type {};`
- L107: `struct has_truncate<T, std::void_t<decltype(&T::truncate)>> : std::true_type {};`
- L109: `struct has_erase : std::false_type {};`
- L111: `struct has_erase<T, std::void_t<decltype(&T::erase)>> : std::true_type {};`
- L137: `FakeFileRecord make_file(const char *path, std::vector<uint8_t> bytes) {`
- L145: `bool stream_open_close_and_bounds() {`
- L149: `TestStream stream(fs);`
- L174: `bool stream_failures_and_reopen() {`
- L183: `TestStream stream(fs);`
- L206: `struct CancelState {`
- L211: `bool cancel_on_poll(void *opaque) {`
- L217: `bool stream_cancellation() {`
- L220: `TestStream stream(fs);`
- L240: `FakeFilesystem::Directory root(const char *path, std::vector<FakeFilesystem::ListedEntry> entries) {`
- L244: `bool catalog_empty_missing_and_filters() {`
