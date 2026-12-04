# Sd Readonly Map

Navigation index only; source files are authoritative.

### `src/sd_firmware_browser_ui.cpp` (88 lines)
Includes: `sd_firmware_browser_ui.h`
- L3: `namespace sd_firmware_browser_ui {`
- L7: `void normalize(State *state, uint16_t item_count) {`
- L23: `State initial_state(uint16_t item_count, uint16_t selection) {`
- L55: `bool selection_visible(const State &state, uint16_t item_count) {`
- L60: `uint16_t maximum_detail_scroll(uint16_t line_count) {`
- L64: `DetailEffect detail_transition(DetailState *state, uint16_t line_count, contextual_ui::Input input) {`
- L81: `const char *file_type_hint(sdreadonly::ExtensionHint extension) {`

### `src/sd_firmware_browser_ui.h` (49 lines)
Includes: `stdint.h`, `contextual_ui.h`, `sd_readonly_core.h`
- L8: `namespace sd_firmware_browser_ui {`
- L18: `enum Effect : uint8_t {`
- L26: `struct State {`
- L31: `enum DetailEffect : uint8_t {`
- L37: `struct DetailState {`
- L44: `bool selection_visible(const State &state, uint16_t item_count);`
- L45: `DetailEffect detail_transition(DetailState *state, uint16_t line_count, contextual_ui::Input input);`
- L46: `uint16_t maximum_detail_scroll(uint16_t line_count);`
- L47: `const char *file_type_hint(sdreadonly::ExtensionHint extension);`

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

### `src/sd_readonly_core.h` (366 lines)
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
- L159: `enum class DirectoryStatus : uint8_t {`
- L165: `struct DirectoryEntry {`
- L172: `using DirectoryVisitor = bool (*)(void *context, const DirectoryEntry &entry);`
- L174: `struct CatalogEntry {`
- L182: `struct CatalogReport {`
- L196: `struct CatalogOptions {`
- L201: `class FirmwareCatalog {`
- L203: `void clear() {`
- L217: `void scan(FileSystem &filesystem, const CatalogOptions &options = CatalogOptions{}) {`
- L236: `struct ScanContext {`
- L243: `static void increment(uint16_t &value) {`
- L247: `static bool ends_with_ci(const char *value, const char *suffix) {`
- L259: `static ExtensionHint extension_hint(const char *name) {`
- L266: `static const char *base_name(const char *name) {`
- L271: `static bool build_path(const char *root, const char *name, char *path, size_t path_capacity) {`

### `tests/sd_readonly_test.cpp` (346 lines)
Includes: `sd_readonly_core.h`, `stdint.h`, `stdio.h`, `string.h`, `algorithm`, `string`, `type_traits`, `utility`, `vector`
- L15: `struct FakeFileRecord {`
- L24: `struct FakeFilesystem {`
- L25: `struct File {`
- L31: `bool seek(uint32_t offset) {`
- L36: `size_t read(uint8_t *buffer, size_t length) {`
- L44: `void close() {`
- L50: `struct ListedEntry {`
- L56: `struct Directory {`
- L67: `bool open_read(const char *path, File *out) {`
- L79: `sdreadonly::DirectoryStatus scan_directory(const char *path, sdreadonly::DirectoryVisitor visitor, void *context) {`
- L93: `using TestStream = sdreadonly::BasicSdFileStream<FakeFilesystem>;`
- L96: `struct has_write : std::false_type {};`
- L98: `struct has_write<T, std::void_t<decltype(&T::write)>> : std::true_type {};`
- L100: `struct has_append : std::false_type {};`
- L102: `struct has_append<T, std::void_t<decltype(&T::append)>> : std::true_type {};`
- L104: `struct has_truncate : std::false_type {};`
- L106: `struct has_truncate<T, std::void_t<decltype(&T::truncate)>> : std::true_type {};`
- L108: `struct has_erase : std::false_type {};`
- L110: `struct has_erase<T, std::void_t<decltype(&T::erase)>> : std::true_type {};`
- L130: `FakeFileRecord make_file(const char *path, std::vector<uint8_t> bytes) {`
- L138: `bool stream_open_close_and_bounds() {`
- L142: `TestStream stream(fs);`
- L167: `bool stream_failures_and_reopen() {`
- L176: `TestStream stream(fs);`
- L199: `struct CancelState {`
- L204: `bool cancel_on_poll(void *opaque) {`
- L210: `bool stream_cancellation() {`
- L213: `TestStream stream(fs);`
- L233: `FakeFilesystem::Directory root(const char *path, std::vector<FakeFilesystem::ListedEntry> entries) {`
- L237: `bool catalog_empty_missing_and_filters() {`
