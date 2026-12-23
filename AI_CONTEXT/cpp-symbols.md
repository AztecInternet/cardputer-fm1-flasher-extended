# C/C++ Symbol Index

Approximate regex index; declarations may be missed or misclassified.

### `src/advanced.cpp` (1102 lines)
Includes: `advanced.h`, `advanced_ui.h`, `backup_recovery_ui.h`, `battery_monitor.h`, `battery_protection.h`, `connected_device_ui.h`, `connected_session.h`, `engine.h`, `usbkey_diagnostic.h`, `development_build.h`
- L30: `namespace advanced {`
- L37: `static void draw_adv_menu(const advanced_ui::State &state) {`
- L68: `static bool key_poll(const usbkey::KeyStats *) {`
- L82: `static bool enter_download_mode() {`
- L110: `static void run_handoff() {`
- L120: `static void backup_progress(engine::BackupStage stage, uint32_t done, uint32_t total) {`
- L128: `static void compare_progress(uint32_t done, uint32_t total) {`
- L132: `static void write_progress(uint32_t done, uint32_t total) {`
- L149: `static bool service_connected_keepalive(uint32_t *last_ping) {`
- L156: `static int connected_label_width(uint8_t item, bool fm1_allowed) {`
- L378: `static bool show_operation_help(connected_device_ui::Operation operation) {`
- L385: `static bool show_detail_snapshot(const connected_device_ui::DetailSnapshot &snapshot) {`
- L463: `static bool acknowledge_rescue_backup(const char *path) {`
- L470: `enum RescueResult : uint8_t {`
- L480: `static RescueResult rescue(const jl::Info &info, char bak[backup_metadata::PATH_SIZE]) {`
- L801: `static bool prepare_midi_connection() {`
- L816: `static void run_connected_session(connected_session::Method method) {`
- L872: `static void run_midi_identity() {`
- L936: `static void run_pin_test() {`
- L948: `static bool save_pulse_diagnostic(bool measured, uint32_t edges, double period) {`
- L972: `static void run_pulse_test() {`
- L995: `static void run_console_logs() {`
- L1027: `static void end_session() {`
- L1035: `void run() {`

### `src/advanced.h` (7 lines)
- L4: `namespace advanced {`
- L6: `void run();`

### `src/advanced_ui.cpp` (310 lines)
Includes: `advanced_ui.h`, `ui_keys.h`, `development_build.h`
- L6: `namespace advanced_ui {`
- L91: `static Action action_for(Menu menu, uint8_t item) {`
- L98: `static void normalize(State *state) {`
- L110: `static Action shortcut_action(Input input) {`
- L124: `const help_ui::HelpTopic &document_topic(Action action) {`
- L211: `State initial_state(int selection) {`
- L218: `Input map_key(int key) {`
- L238: `Effect transition(State *state, Input input, uint8_t *action) {`
- L282: `bool selection_visible(const State &state) {`
- L290: `uint8_t item_count(Menu menu) {`
- L296: `const char *label(Menu menu, uint8_t item) {`
- L303: `const help_ui::HelpTopic &help_topic(Menu menu, uint8_t item) {`

### `src/advanced_ui.h` (82 lines)
Includes: `stdint.h`, `help_ui.h`
- L7: `namespace advanced_ui {`
- L17: `enum Menu : uint8_t {`
- L22: `enum Action : uint8_t {`
- L38: `enum Input : uint8_t {`
- L55: `enum Effect : uint8_t {`
- L63: `struct State {`
- L69: `const help_ui::HelpTopic &document_topic(Action action);`
- L72: `Input map_key(int key);`
- L73: `Effect transition(State *state, Input input, uint8_t *action = nullptr);`
- L74: `bool selection_visible(const State &state);`
- L75: `bool has_above(const State &state);`
- L76: `bool has_below(const State &state);`
- L77: `uint8_t item_count(Menu menu);`
- L78: `const char *title(Menu menu);`
- L79: `const char *label(Menu menu, uint8_t item);`
- L80: `const help_ui::HelpTopic &help_topic(Menu menu, uint8_t item);`

### `src/artifact.cpp` (213 lines)
Includes: `artifact.h`, `stdio.h`, `string.h`
- L6: `namespace artifact {`
- L13: `bool SubrangeSource::read_at(uint32_t offset, uint8_t *buf, size_t len) {`
- L20: `class UfwSource : public fw::Stream {`
- L27: `bool read_at(uint32_t offset, uint8_t *buf, size_t len) override {`
- L36: `static void set_text(char *dst, size_t dst_len, const char *src) {`
- L40: `static uint16_t add_node(Report &report, uint16_t parent, uint8_t depth) {`
- L61: `static void add_warning(Report &report, uint16_t node, WarningCode code, const char *text) {`
- L77: `static void classify_raw(fw::Stream &source, Report &report, uint16_t node_index) {`
- L95: `static void inspect_node(fw::Stream &source, Report &report, uint16_t node_index) {`
- L129: `UfwSource logical(source, contents.ufw_woven_blocks, contents.logical_size);`
- L148: `SubrangeSource component_source(logical, component.logical_offset, component.size);`
- L164: `bool inspect(fw::Stream &source, Report *out, char *err, size_t errlen) {`
- L181: `Format classify_unstructured_size(uint32_t size) {`
- L187: `const char *format_name(Format format) {`
- L197: `const char *structure_name(StructureStatus status) {`
- L205: `const char *integrity_name(IntegrityStatus status) {`

### `src/artifact.h` (113 lines)
Includes: `stddef.h`, `stdint.h`, `fw_file.h`
- L12: `namespace artifact {`
- L19: `enum Format : uint8_t {`
- L27: `enum StructureStatus : uint8_t {`
- L33: `enum IntegrityStatus : uint8_t {`
- L39: `enum WarningCode : uint8_t {`
- L49: `class SubrangeSource : public fw::Stream {`
- L53: `bool read_at(uint32_t offset, uint8_t *buf, size_t len) override;`
- L61: `struct Node {`
- L86: `struct Warning {`
- L92: `struct Report {`
- L102: `bool inspect(fw::Stream &source, Report *out, char *err, size_t errlen);`
- L107: `Format classify_unstructured_size(uint32_t size);`
- L109: `const char *format_name(Format format);`
- L110: `const char *structure_name(StructureStatus status);`
- L111: `const char *integrity_name(IntegrityStatus status);`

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

### `src/battery_monitor.cpp` (49 lines)
Includes: `battery_monitor.h`, `M5Cardputer.h`
- L7: `namespace battery_monitor {`
- L14: `bool same_reading(const battery_policy::Reading &a, const battery_policy::Reading &b) {`
- L22: `bool refresh(uint32_t now_ms, bool force) {`
- L43: `bool active_write_warning(uint32_t now_ms) {`

### `src/battery_monitor.h` (17 lines)
Includes: `stdint.h`, `battery_policy.h`
- L7: `namespace battery_monitor {`
- L13: `bool refresh(uint32_t now_ms, bool force = false);`
- L14: `const battery_policy::Reading &current();`
- L15: `bool active_write_warning(uint32_t now_ms);`

### `src/battery_policy.cpp` (40 lines)
Includes: `battery_policy.h`
- L3: `namespace battery_policy {`
- L5: `Reading from_percentage(int percent, bool charging_known, bool charging) {`
- L15: `Level level(const Reading &reading, const Thresholds &thresholds) {`
- L36: `bool installation_eligible(const Reading &reading, const Thresholds &thresholds) {`

### `src/battery_policy.h` (41 lines)
Includes: `stdint.h`
- L5: `namespace battery_policy {`
- L7: `struct Reading {`
- L14: `struct Thresholds {`
- L21: `enum Level : uint8_t {`
- L28: `enum StartDecision : uint8_t {`
- L34: `Reading from_percentage(int percent, bool charging_known = false, bool charging = false);`
- L35: `Level level(const Reading &reading, const Thresholds &thresholds = DEFAULT_THRESHOLDS);`

### `src/battery_protection.cpp` (70 lines)
Includes: `battery_protection.h`, `stdio.h`, `battery_monitor.h`, `battery_policy.h`, `ui.h`
- L9: `namespace battery_protection {`
- L12: `const char *operation_name(Operation operation) {`
- L16: `void wait_for_back() {`
- L24: `bool allow_start(Operation operation) {`

### `src/battery_protection.h` (15 lines)
- L3: `namespace battery_protection {`
- L5: `enum Operation {`
- L13: `bool allow_start(Operation operation);`

### `src/battery_ui.cpp` (40 lines)
Includes: `battery_ui.h`, `stdio.h`
- L5: `namespace battery_ui {`
- L7: `uint16_t fill_color(uint8_t percent) {`
- L13: `uint8_t proportional_fill_width(uint8_t percent) {`
- L19: `Visual visual(const battery_policy::Reading &reading) {`

### `src/battery_ui.h` (50 lines)
Includes: `stddef.h`, `stdint.h`, `battery_policy.h`
- L8: `namespace battery_ui {`
- L10: `constexpr uint16_t rgb565(uint8_t red, uint8_t green, uint8_t blue) {`
- L22: `struct Box {`
- L36: `struct Visual {`
- L44: `uint16_t fill_color(uint8_t percent);`
- L45: `uint8_t proportional_fill_width(uint8_t percent);`
- L46: `Visual visual(const battery_policy::Reading &reading);`

### `src/branding_ui.h` (23 lines)
Includes: `stdint.h`
- L5: `namespace branding_ui {`

### `src/catalogue_wait_ui.h` (56 lines)
Includes: `Arduino.h`, `hub_ui.h`, `inspector_fonts.h`, `ui.h`, `ui_presentation.h`
- L12: `namespace catalogue_wait_ui {`
- L13: `struct Screen {`
- L33: `void service() {`
- L43: `static void service_callback(void *context) {`
- L48: `static void draw_bar(uint8_t phase) {`

### `src/connected_device_ui.cpp` (249 lines)
Includes: `connected_device_ui.h`, `string.h`
- L5: `namespace connected_device_ui {`
- L40: `void normalize(State *state) {`
- L52: `State initial_state(int selection) {`
- L85: `bool selection_visible(const State &state) {`
- L92: `bool has_below(const State &state) {`
- L98: `const char *classification(uint8_t item) {`
- L104: `bool available(Operation operation, bool fm1_allowed) {`
- L110: `const help_ui::HelpTopic &help_topic(uint8_t item) {`
- L151: `uint16_t maximum_scroll(uint16_t line_count, uint8_t visible_lines) {`
- L205: `TextBody detail_body(const DetailSnapshot &snapshot) {`
- L245: `void confirmation_released(ConfirmationState *state) {`

### `src/connected_device_ui.h` (125 lines)
Includes: `stdint.h`, `contextual_ui.h`, `help_ui.h`, `ui_typography.h`
- L9: `namespace connected_device_ui {`
- L35: `enum Operation : uint8_t {`
- L43: `enum Effect : uint8_t {`
- L51: `struct State {`
- L56: `enum ConfirmationEffect : uint8_t {`
- L64: `struct ConfirmationState {`
- L69: `struct TextBody {`
- L74: `struct TextViewport {`
- L78: `struct DetailSnapshot {`
- L90: `bool selection_visible(const State &state);`
- L91: `bool has_above(const State &state);`
- L92: `bool has_below(const State &state);`
- L93: `const char *label(uint8_t item);`
- L94: `const char *classification(uint8_t item);`
- L95: `bool destructive(Operation operation);`
- L96: `bool available(Operation operation, bool fm1_allowed);`
- L97: `const help_ui::HelpTopic &help_topic(uint8_t item);`
- L116: `TextBody detail_body(const DetailSnapshot &snapshot);`
- L123: `void confirmation_released(ConfirmationState *state);`

### `src/connected_session.cpp` (51 lines)
Includes: `connected_session.h`
- L3: `namespace connected_session {`
- L5: `void begin(State *state, Method method) {`
- L14: `bool preparation_finished(State *state, bool ready) {`
- L24: `bool connection_finished(State *state, engine::Model model) {`
- L35: `void finish(State *state, EndReason reason) {`
- L41: `void cleanup(State *state) {`
- L47: `bool fm1_operations_allowed(const State &state) {`

### `src/connected_session.h` (52 lines)
Includes: `stdint.h`, `connected_device_ui.h`, `engine_identity.h`
- L8: `namespace connected_session {`
- L10: `enum Method : uint8_t {`
- L16: `enum Phase : uint8_t {`
- L24: `enum EndReason : uint8_t {`
- L34: `struct State {`
- L44: `void begin(State *state, Method method);`
- L45: `bool preparation_finished(State *state, bool ready);`
- L46: `bool connection_finished(State *state, engine::Model model);`
- L47: `void finish(State *state, EndReason reason);`
- L48: `void cleanup(State *state);`
- L49: `bool connected(const State &state);`
- L50: `bool fm1_operations_allowed(const State &state);`

### `src/contextual_ui.cpp` (35 lines)
Includes: `contextual_ui.h`, `ui_keys.h`
- L5: `namespace contextual_ui {`
- L7: `Input map_key(int key) {`
- L21: `bool action_available(const Actions &actions, Input input) {`
- L28: `const char *action_label(const Actions &actions, uint8_t index) {`

### `src/contextual_ui.h` (43 lines)
Includes: `stdint.h`
- L5: `namespace contextual_ui {`
- L19: `enum Input : uint8_t {`
- L33: `struct Actions {`
- L39: `Input map_key(int key);`
- L40: `bool action_available(const Actions &actions, Input input);`
- L41: `const char *action_label(const Actions &actions, uint8_t index);`

### `src/development_build.h` (11 lines)
- L7: `namespace development_build {`

### `src/diagnostic_log.cpp` (40 lines)
Includes: `diagnostic_log.h`, `development_build.h`, `sdcard.h`
- L10: `namespace diagnostic_log {`
- L13: `struct SdStorage {`
- L16: `bool remove_file(const char *path) {`
- L34: `bool append_record(const char *text, size_t length) {`

### `src/diagnostic_log.h` (59 lines)
Includes: `stddef.h`, `stdint.h`
- L6: `namespace diagnostic_log {`
- L57: `bool append_record(const char *text, size_t length);`

### `src/engine.cpp` (494 lines)
Includes: `engine.h`, `usbkey_diagnostic.h`, `development_build.h`, `firmware_identity_store.h`, `system_time.h`, `M5Cardputer.h`, `Arduino.h`, `mbedtls/sha256.h`, `string.h`, `sdcard.h`
- L16: `namespace engine {`
- L24: `struct UsbKeyDiagnostic {`
- L39: `void usbkey_diagnostic_begin() {`
- L45: `static const char *key_result_name(usbkey::KeyResult r) {`
- L60: `bool usbkey_diagnostic_save(const char *outcome) {`
- L109: `EnterResult enter_download_mode(const EnterHooks &h, uint32_t timeout_ms, usbkey::KeyStats *ks) {`
- L162: `static Unit identify_unit(const jl::Info &info) {`
- L175: `const char *flash_chip_name(uint32_t flash_id) {`
- L188: `static ConnectResult finish_connect(jl::Info *info, char *err, size_t errlen) {`
- L202: `static ConnectResult connect_common(bool midi, jl::Info *info, char *err, size_t errlen) {`
- L261: `ConnectResult connect(jl::Info *info, char *err, size_t errlen) {`
- L265: `ConnectResult connect_midi(jl::Info *info, char *err, size_t errlen) {`
- L269: `void reset_session() {`
- L275: `firmware_identity::Observation installed_firmware_observation() {`
- L284: `static const char *model_hint(uint32_t jedec, bool trimdat, bool trimcopy) {`
- L351: `static backup_metadata::DateTime backup_date_time() {`
- L357: `static bool write_metadata(const char *path, const backup_metadata::Record &record) {`

### `src/engine.h` (78 lines)
Includes: `stddef.h`, `stdint.h`, `backup_metadata.h`, `firmware_identity.h`, `jl.h`, `engine_identity.h`, `usbkey.h`
- L14: `namespace engine {`
- L19: `enum BackupStage : uint8_t {`
- L25: `struct BackupRequest {`
- L33: `struct BackupResult {`
- L41: `enum EnterResult { ENTER_OK, ENTER_ALREADY_ON, ENTER_TIMEOUT, ENTER_CANCELLED, ENTER_FAILED };`
- L42: `struct EnterHooks {`
- L47: `EnterResult enter_download_mode(const EnterHooks &h, uint32_t timeout_ms, usbkey::KeyStats *ks);`
- L50: `enum ConnectResult { CONN_OK, CONN_HOST_ERROR, CONN_NO_DEVICE, CONN_NOT_ROM, CONN_LOADER_FAILED };`
- L51: `ConnectResult connect(jl::Info *info, char *err, size_t errlen);`
- L53: `ConnectResult connect_midi(jl::Info *info, char *err, size_t errlen);`
- L56: `void reset_session();`
- L57: `firmware_identity::Observation installed_firmware_observation();`
- L59: `const char *flash_chip_name(uint32_t flash_id);`
- L68: `bool backup(const jl::Info &info, char *path, size_t pathlen, bool *smk37_marks, Progress progress);`
- L69: `bool backup(const jl::Info &info, char *path, size_t pathlen, bool *smk37_marks, BackupProgress progress);`
- L76: `bool keepalive();`

### `src/engine_identity.cpp` (16 lines)
Includes: `engine_identity.h`
- L3: `namespace engine {`

### `src/engine_identity.h` (28 lines)
Includes: `stdint.h`
- L5: `namespace engine {`
- L7: `enum Model { MODEL_UNKNOWN, MODEL_FM1, MODEL_SMK37 };`
- L9: `struct Unit {`
- L24: `inline bool backup_identity_safe(Model model, bool smk37_marks) {`

### `src/favourite_digest_cache.h` (67 lines)
Includes: `stdint.h`, `string.h`, `sd_readonly_core.h`
- L8: `namespace firmware_favourites {`
- L13: `class DigestCache {`
- L17: `void clear(uint32_t generation) {`
- L22: `bool get(uint32_t generation, const sdreadonly::CatalogEntry &entry, uint8_t *digest) const {`
- L33: `void forget(const sdreadonly::CatalogEntry &entry) {`
- L42: `void put(uint32_t generation, const sdreadonly::CatalogEntry &entry, const uint8_t *digest) {`
- L56: `struct Entry {`

### `src/firmware_catalog_owner.h` (33 lines)
Includes: `new`, `sd_readonly_core.h`
- L7: `namespace sdreadonly {`
- L15: `class FirmwareCatalogOwner {`

### `src/firmware_category_masks.h` (146 lines)
Includes: `stdint.h`
- L8: `namespace firmware_category_masks {`

### `src/firmware_category_ui.h` (61 lines)
Includes: `stdint.h`, `strings.h`, `ui_presentation.h`, `firmware_category_masks.h`
- L9: `namespace firmware_category_ui {`
- L13: `inline ui_present::ListIcon kind_icon(const char *kind) {`
- L25: `inline ui_present::ListIcon row_icon(ui_present::ListIcon category, bool favourite) {`
- L30: `inline ui_present::ListIcon tile_icon(uint8_t category) {`
- L39: `inline const uint8_t *icon_mask(ui_present::ListIcon icon) {`
- L55: `inline uint8_t icon_coverage(const uint8_t *mask, uint8_t row, uint8_t col) {`

### `src/firmware_delete.cpp` (108 lines)
Includes: `firmware_delete.h`, `Arduino.h`, `inspector_fonts.h`, `sdcard.h`, `ui.h`, `ui_presentation.h`, `ui_typography.h`
- L11: `namespace firmware_delete {`
- L13: `struct Storage {`
- L15: `bool matches(const char *path, uint32_t size) const {`
- L26: `void show_failure() {`
- L48: `bool available(const char *path, uint32_t size) {`
- L52: `Result confirm(const char *path, uint32_t size, uint32_t generation) {`

### `src/firmware_delete.h` (59 lines)
Includes: `ctype.h`, `stdint.h`, `string.h`, `contextual_ui.h`, `sd_readonly_core.h`
- L10: `namespace firmware_delete {`
- L14: `inline const char *filename(const char *path) {`
- L33: `inline contextual_ui::Actions confirmation_actions(bool name_visible) {`
- L37: `enum Decision : uint8_t { WAIT, CANCEL, REMOVE };`
- L38: `inline Decision decision(contextual_ui::Input input, bool name_visible) {`
- L43: `enum Result : uint8_t { CANCELLED, DELETED, FAILED };`
- L48: `bool remove_selected(Storage &storage, const char *path, uint32_t size, uint32_t generation) {`
- L55: `bool available(const char *path, uint32_t size);`
- L56: `Result confirm(const char *path, uint32_t size, uint32_t generation);`

### `src/firmware_dispatch.h` (34 lines)
Includes: `ctype.h`, `stddef.h`, `string.h`
- L7: `namespace firmware_dispatch {`
- L9: `enum PathKind : unsigned char {`
- L15: `inline bool ends_with_ci(const char *path, const char *extension) {`
- L28: `inline PathKind classify_path(const char *path) {`

### `src/firmware_favourites.h` (136 lines)
Includes: `stdint.h`, `string.h`, `sd_readonly_core.h`
- L8: `namespace firmware_favourites {`
- L13: `struct Record {`
- L20: `enum ReadResult : uint8_t { MISSING, PRESENT, READ_ERROR };`
- L21: `enum Result : uint8_t { SAVED, REMOVED, FULL, FAILED };`
- L23: `inline int hex_digit(char c) {`
- L42: `inline uint8_t candidate_bucket(const char *hex) {`
- L48: `class Store {`
- L51: `bool load(Backend &backend) {`
- L68: `bool may_match_size(uint32_t size) const {`
- L74: `bool has(uint32_t size, const uint8_t *digest) const {`
- L81: `bool has_hex(uint32_t size, const char *hex) const {`
- L87: `Result add(Backend &backend, uint32_t size, const uint8_t *digest, const char *path = nullptr) {`
- L110: `Result remove(Backend &backend, uint32_t size, const uint8_t *digest) {`
- L123: `struct Key { uint32_t size = 0; uint8_t digest[32] = {}; };`
- L124: `static bool valid(const Record &record) {`

### `src/firmware_favourites_nvs.h` (44 lines)
Includes: `Preferences.h`, `stdio.h`, `firmware_favourites.h`
- L8: `namespace firmware_favourites {`
- L11: `class NvsBackend {`
- L15: `ReadResult read(uint8_t slot, Record *record) {`
- L24: `bool write(uint8_t slot, const Record &record) {`
- L30: `bool erase(uint8_t slot) {`

### `src/firmware_identity.cpp` (127 lines)
Includes: `firmware_identity.h`, `stdio.h`, `string.h`
- L6: `namespace firmware_identity {`
- L9: `void copy_text(char *out, size_t capacity, const char *text) {`
- L13: `bool valid_identity(const char *value) {`
- L20: `bool usable_record(const LearnedRecord &record) {`
- L27: `bool matches_build(const Observation &observation, const LearnedRecord &record) {`
- L33: `bool matches_identity(const Observation &observation, const LearnedRecord &record) {`
- L71: `bool same_description(const LearnedRecord &a, const LearnedRecord &b) {`

### `src/firmware_identity.h` (61 lines)
Includes: `stddef.h`, `stdint.h`, `backup_metadata.h`, `ota_capability.h`
- L9: `namespace firmware_identity {`
- L16: `struct Observation {`
- L24: `class SessionEvidence {`
- L34: `struct Description {`
- L40: `struct LearnedRecord {`
- L49: `enum Status : uint8_t {`
- L59: `bool same_description(const LearnedRecord &a, const LearnedRecord &b);`

### `src/firmware_identity_store.cpp` (96 lines)
Includes: `firmware_identity_store.h`, `Arduino.h`, `SD.h`, `string.h`, `sdcard.h`
- L9: `namespace firmware_identity_store {`
- L17: `struct Header {`
- L23: `bool read_all(firmware_identity::LearnedRecord *records, size_t capacity, size_t *count) {`
- L51: `size_t load(firmware_identity::LearnedRecord *records, size_t capacity) {`
- L57: `bool remember(const firmware_identity::LearnedRecord &record) {`

### `src/firmware_identity_store.h` (11 lines)
Includes: `firmware_identity.h`
- L5: `namespace firmware_identity_store {`
- L7: `size_t load(firmware_identity::LearnedRecord *records, size_t capacity);`
- L8: `bool remember(const firmware_identity::LearnedRecord &record);`
- L9: `firmware_identity::LearnedRecord *workspace();`

### `src/firmware_source_ui.cpp` (37 lines)
Includes: `firmware_source_ui.h`
- L3: `namespace firmware_source_ui {`
- L11: `State initial_state(int selection) {`
- L17: `Effect transition(State *state, contextual_ui::Input input, uint8_t *action) {`

### `src/firmware_source_ui.h` (26 lines)
Includes: `stdint.h`, `contextual_ui.h`
- L7: `namespace firmware_source_ui {`
- L11: `enum Effect : uint8_t {`
- L18: `struct State {`
- L23: `Effect transition(State *state, contextual_ui::Input input, uint8_t *action = nullptr);`
- L24: `const char *label(uint8_t item);`

### `src/flasher.cpp` (619 lines)
Includes: `flasher.h`, `M5Cardputer.h`, `memory`, `new`, `stdio.h`, `string.h`, `backup_recovery_ui.h`, `battery_monitor.h`, `battery_protection.h`, `engine.h`
- L27: `namespace flasher {`
- L34: `struct SdStream : fw::Stream {`
- L36: `bool open(const char *path) {`
- L42: `void close() {`
- L45: `bool read_at(uint32_t offset, uint8_t *buf, size_t len) override {`
- L59: `static bool key_poll(const usbkey::KeyStats *) {`
- L71: `static void backup_progress(engine::BackupStage stage, uint32_t done, uint32_t total) {`
- L79: `static void compare_progress(uint32_t done, uint32_t total) {`
- L83: `static void write_progress(uint32_t done, uint32_t total) {`
- L89: `static int wait_choice(const char *keys) {`
- L152: `struct FlashSourceCtx {`
- L157: `static bool flash_read_sector(void *ctx_ptr, uint32_t addr, uint8_t out[writer::SECTOR], char *err, size_t errlen) {`
- L166: `static void flash_selected(const sdreadonly::CatalogEntry &entry) {`
- L476: `void flash_path(const char *path) {`
- L480: `void flash_path(const char *path, FirmwareSource source) {`
- L510: `void run() {`

### `src/flasher.h` (20 lines)
- L9: `namespace flasher {`
- L11: `enum FirmwareSource {`
- L16: `void run();`
- L17: `void flash_path(const char *path);`
- L18: `void flash_path(const char *path, FirmwareSource source);`

### `src/fm1_fwsc_package.cpp` (356 lines)
Includes: `fm1_fwsc_package.h`, `stdio.h`, `string.h`
- L6: `namespace fm1_fwsc_package {`
- L24: `uint16_t little16(const uint8_t *bytes) {`
- L28: `uint32_t little32(const uint8_t *bytes) {`
- L33: `void set_error(char *error, size_t error_length, const char *text) {`
- L37: `void checkpoint(const Options &options, Stage stage, uint32_t processed, uint32_t total) {`
- L41: `bool cooperate(const Options &options, char *error, size_t error_length) {`
- L50: `bool decimal_suffix(const char *text) {`
- L58: `bool open_identity(const char *identity) {`
- L114: `PackageClass classify_identity(const char *identity) {`
- L124: `bool Package::read(uint32_t offset, uint8_t *out, size_t length) const {`
- L335: `const char *package_class_name(PackageClass package_class) {`
- L344: `const char *stage_name(Stage stage) {`

### `src/fm1_fwsc_package.h` (98 lines)
Includes: `stddef.h`, `stdint.h`, `fm1pkg_io.h`, `fw_file.h`
- L12: `namespace fm1_fwsc_package {`
- L19: `enum PackageClass : uint8_t {`
- L26: `enum Stage : uint8_t {`
- L35: `using CancelCallback = bool (*)(void *context);`
- L36: `using YieldCallback = void (*)(void *context);`
- L37: `using CheckpointCallback = void (*)(void *context, Stage stage, uint32_t processed,`
- L40: `struct Options {`
- L49: `struct Component {`
- L64: `struct Workspace {`
- L70: `struct Package {`
- L88: `bool read(uint32_t offset, uint8_t *out, size_t length) const;`
- L94: `PackageClass classify_identity(const char *identity);`
- L95: `const char *package_class_name(PackageClass package_class);`
- L96: `const char *stage_name(Stage stage);`

### `src/fm1_installation_evidence.cpp` (65 lines)
Includes: `fm1_installation_evidence.h`, `fm1pkg_profile_registry.h`
- L5: `namespace fm1_installation_evidence {`
- L7: `Assessment assess(const char *profile_id, const Observations &observations) {`
- L36: `const char *readiness_name(Readiness readiness) {`
- L40: `const char *category_name(Category category) {`
- L56: `const char *status_name(Status status) {`

### `src/fm1_installation_evidence.h` (59 lines)
Includes: `stdint.h`, `inspection_service.h`
- L11: `namespace fm1_installation_evidence {`
- L13: `enum Readiness : uint8_t {`
- L17: `enum Category : uint8_t {`
- L31: `enum Status : uint8_t {`
- L40: `struct Observations {`
- L45: `struct Assessment {`
- L54: `Assessment assess(const char *profile_id, const Observations &observations = Observations{});`
- L55: `const char *readiness_name(Readiness readiness);`
- L56: `const char *category_name(Category category);`
- L57: `const char *status_name(Status status);`

### `src/fm1_installation_ui.cpp` (1411 lines)
Includes: `fm1_installation_ui.h`, `Arduino.h`, `mbedtls/sha256.h`, `catalogue_wait_ui.h`, `favourite_digest_cache.h`, `sd_category_hints.h`, `sd_session_index.h`, `memory`, `new`, `esp_attr.h`
- L47: `namespace fm1_installation_ui {`
- L59: `bool compiled_package_identity(const char *sha256, backup_metadata::Identity *identity) {`
- L93: `uint8_t claim_completion_headline() {`
- L133: `struct PreparationDiagnostics {`
- L139: `const char *preparation_stage_name(fm1_fwsc_package::Stage stage) {`
- L150: `void draw_preparation(fm1_fwsc_package::Stage stage) {`
- L166: `const char *reset_reason_name(esp_reset_reason_t reason) {`
- L178: `bool preparation_cancel(void *) {`
- L183: `void preparation_yield(void *) {`
- L208: `void wait_back() {`
- L213: `void favourite_error(const char *message) {`
- L252: `struct FavouriteScan {`
- L258: `bool matches(const sdreadonly::CatalogEntry &entry) {`
- L270: `static bool include(void *context, const sdreadonly::CatalogEntry &entry) {`
- L286: `void observe_index_category(void *opaque, const hub_catalog::HubEntry &entry) {`
- L319: `bool select_fwsc(sdreadonly::CatalogEntry *selected, const char *preferred_path = nullptr) {`
- L352: `std::unique_ptr<firmware_favourites::Store> favourites(new (std::nothrow) firmware_favourites::Store);`
- L627: `struct DetailLines {`
- L632: `void add_detail(DetailLines *details, const char *format, ...) {`
- L641: `void show_details(const char *title, const DetailLines &details) {`
- L682: `DetailLines package_details(const fm1_ota_preflight::PackageReport &package) {`
- L712: `fm1_ota_preflight::CapabilityStatus capability_status(host::MidiCapabilityStatus status) {`
- L724: `fm1_ota_preflight::TargetReport identify_target() {`
- L847: `void draw_warning_text(const char *text, int y, uint16_t color) {`
- L860: `void draw_compatibility_warning(const installation_ui::FirmwareWarning &warning) {`
- L870: `struct ProgressUi {`
- L879: `void draw_progress_bar(const installation_ui::ProgressPresentation &view, uint8_t phase) {`
- L902: `void draw_elapsed(const ProgressUi *state, uint32_t now_ms) {`
- L913: `void draw_progress_screen(ProgressUi *state) {`
- L946: `void installation_progress(void *context, official_legacy_ota::Stage stage, uint8_t percent) {`

### `src/fm1_installation_ui.h` (19 lines)
- L3: `namespace fm1_installation_ui {`
- L5: `enum Source {`
- L11: `void run();`
- L12: `void run_from_home(const char *preferred_path = nullptr);`
- L16: `void run_path(const char *path);`
- L17: `void run_path(const char *path, Source source);`

### `src/fm1_loader_classifier.h` (147 lines)
Includes: `fm1_fwsc_package.h`, `string.h`
- L8: `namespace fm1_loader_classifier {`
- L10: `enum Kind : uint8_t {`
- L19: `struct Evidence {`
- L31: `inline const char *kind_name(Kind kind) {`
- L42: `namespace detail {`
- L43: `inline uint16_t le16(const uint8_t *p) {`
- L46: `inline uint32_t le32(const uint8_t *p) {`
- L50: `inline bool known_official(const fm1pkg::Digest &hash) {`
- L58: `inline bool current(const fm1_fwsc_package::Package &p) {`
- L62: `inline bool range(const fm1_fwsc_package::Package &p, uint32_t at, uint32_t n) {`
- L70: `inline Evidence classify(const fm1_fwsc_package::Package &p) {`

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

### `src/fm1pkg_io.cpp` (231 lines)
Includes: `fm1pkg_io.h`, `stdio.h`, `string.h`
- L6: `namespace fm1pkg {`
- L9: `uint32_t rotr(uint32_t value, unsigned bits) {`
- L62: `void update_context(Sha256Context &state, const uint8_t *data, size_t length) {`
- L78: `Digest finish_context(Sha256Context state) {`
- L99: `void set_error(char *error, size_t error_length, const char *text) {`
- L113: `Digest sha256(const uint8_t *data, size_t length) {`
- L120: `void sha256_init(Sha256Context *context) {`
- L132: `bool sha256_update(Sha256Context *context, const uint8_t *data, size_t length) {`
- L138: `bool sha256_finish(Sha256Context *context, Digest *out) {`

### `src/fm1pkg_io.h` (64 lines)
Includes: `stddef.h`, `stdint.h`, `fw_file.h`
- L8: `namespace fm1pkg {`
- L12: `struct Digest {`
- L16: `struct Sha256Context {`
- L26: `class ByteWriter {`
- L29: `virtual bool write(const uint8_t *data, size_t length) = 0;`
- L30: `virtual uint64_t position() const = 0;`
- L35: `struct StreamWorkspace {`
- L39: `Digest sha256(const uint8_t *data, size_t length);`
- L40: `void sha256_init(Sha256Context *context);`
- L41: `bool sha256_update(Sha256Context *context, const uint8_t *data, size_t length);`
- L42: `bool sha256_finish(Sha256Context *context, Digest *out);`

### `src/fm1pkg_profile_recognition.cpp` (236 lines)
Includes: `fm1pkg_profile_recognition.h`, `stdio.h`, `string.h`
- L6: `namespace fm1pkg {`
- L7: `namespace portable {`
- L10: `void set_error(char *error, size_t error_length, const char *text) {`
- L14: `void add_code(CodeList *list, ReportCode code) {`
- L23: `bool same_family(const Profile *left, const Profile &right) {`
- L28: `bool same_text(const char *left, const char *right) {`
- L32: `bool components_match(const SourceProfile &profile, const fw::PackageContents &contents) {`
- L46: `void add_structure_evidence(RecognitionReport *report) {`
- L61: `bool structure_matches(const SourceProfile &profile, const fw::PackageContents &contents) {`
- L70: `bool architecture_matches(const SourceProfile &profile, const fw::PackageContents &contents) {`
- L190: `const char *report_code_text(ReportCode code) {`
- L218: `const char *recognition_level_name(RecognitionLevel level) {`
- L227: `const char *inspection_status_name(InspectionStatus status) {`

### `src/fm1pkg_profile_recognition.h` (87 lines)
Includes: `stddef.h`, `stdint.h`, `fm1pkg_profile_registry.h`
- L8: `namespace fm1pkg {`
- L9: `namespace portable {`
- L11: `enum RecognitionLevel {`
- L18: `enum InspectionStatus {`
- L24: `enum ReportCode : uint8_t {`
- L53: `struct CodeList {`
- L59: `struct RecognitionReport {`
- L80: `bool structure_matches(const SourceProfile &profile, const fw::PackageContents &contents);`
- L81: `bool architecture_matches(const SourceProfile &profile, const fw::PackageContents &contents);`
- L82: `const char *report_code_text(ReportCode code);`
- L83: `const char *recognition_level_name(RecognitionLevel level);`
- L84: `const char *inspection_status_name(InspectionStatus status);`

### `src/fm1pkg_profile_registry.cpp` (273 lines)
Includes: `fm1pkg_profile_registry.h`, `string.h`
- L5: `namespace fm1pkg {`
- L6: `namespace portable {`
- L10: `constexpr ArrayView<T> view(const T (&items)[N]) {`
- L256: `RegistryView profile_registry() {`
- L260: `const Profile *find_profile(const char *profile_id) {`

### `src/fm1pkg_profile_registry.h` (121 lines)
Includes: `stddef.h`, `stdint.h`, `fm1pkg_io.h`
- L8: `namespace fm1pkg {`
- L9: `namespace portable {`
- L12: `struct ArrayView {`
- L23: `struct ComponentExpectation {`
- L33: `struct PayloadRule {`
- L42: `struct Operation {`
- L54: `struct Region {`
- L61: `struct Requirement {`
- L66: `struct Field {`
- L71: `struct SourceProfile {`
- L83: `struct Profile {`
- L112: `struct RegistryView {`
- L117: `RegistryView profile_registry();`
- L118: `const Profile *find_profile(const char *profile_id);`

### `src/fm1pkg_stream_builder.cpp` (700 lines)
Includes: `fm1pkg_stream_builder.h`, `stdarg.h`, `stdio.h`, `string.h`
- L7: `namespace fm1pkg {`
- L8: `namespace portable {`
- L16: `void set_error(char *error, size_t error_length, const char *format, ...) {`
- L24: `bool same_digest(const Digest &left, const Digest &right) {`
- L28: `bool digest_from_hex(const char *text, Digest *out) {`
- L47: `const PayloadRule *find_payload_rule(const Profile &profile, const char *payload_id) {`
- L55: `bool valid_atom(const char *text, bool key) {`
- L67: `bool align16(uint64_t value, uint64_t *out) {`
- L73: `bool add_u64(uint64_t left, uint64_t right, uint64_t *out) {`
- L115: `void put16(uint8_t *out, size_t at, uint16_t value) {`
- L120: `void put32(uint8_t *out, size_t at, uint32_t value) {`
- L124: `void put64(uint8_t *out, size_t at, uint64_t value) {`
- L128: `const char *arena_text(const PackageBuilderWorkspace &workspace, uint16_t offset) {`
- L216: `int compare_fields(const PackageBuilderWorkspace &workspace, uint16_t left, uint16_t right) {`
- L266: `bool validate_profile(const Profile &profile, char *error, size_t error_length) {`

### `src/fm1pkg_stream_builder.h` (67 lines)
Includes: `fm1pkg_profile_recognition.h`
- L5: `namespace fm1pkg {`
- L6: `namespace portable {`
- L15: `struct PackagePayloadMetadata {`
- L21: `struct PackageManifestField {`
- L28: `struct PackageBuildPlan {`
- L42: `struct PackageBuilderWorkspace {`

### `src/fm1pkg_writer_source.cpp` (301 lines)
Includes: `fm1pkg_writer_source.h`, `stdio.h`, `string.h`
- L6: `namespace fm1pkg {`
- L7: `namespace portable {`
- L10: `void set_error(char *error, size_t error_length, const char *text) {`
- L14: `bool same_digest(const Digest &left, const Digest &right) {`
- L18: `bool same_text(const char *left, const char *right) {`
- L22: `bool range_valid(uint32_t start, uint32_t length, uint32_t limit) {`
- L32: `const PayloadRule *find_payload(const Profile &profile, const char *payload_id) {`

### `src/fm1pkg_writer_source.h` (67 lines)
Includes: `fm1pkg_profile_recognition.h`, `writer.h`
- L6: `namespace fm1pkg {`
- L7: `namespace portable {`
- L12: `struct ApplicationWriterMapping {`
- L31: `class WriterSourceAdapter {`

### `src/fw_file.cpp` (680 lines)
Includes: `fw_file.h`, `ctype.h`, `stdio.h`, `string.h`
- L7: `namespace fw {`
- L15: `uint16_t crc16_update(uint16_t crc, const uint8_t *d, size_t n) {`
- L23: `void enc(uint8_t *d, size_t n, uint16_t key) {`
- L31: `static inline uint16_t u16le(const uint8_t *b, size_t at) {`
- L35: `static inline uint32_t u32le(const uint8_t *b, size_t at) {`
- L39: `static void copy_cstr(char *dst, size_t dst_len, const uint8_t *src, size_t src_len) {`
- L90: `static void observe_unreferenced_ranges(PackageContents *out, uint32_t metadata_end) {`
- L119: `static bool has_ext_ci(const char *name, const char *ext) {`
- L130: `static bool read_ufw(Stream &stream, uint32_t woven_blocks, uint32_t ufw_off, uint8_t *buf, size_t len) {`
- L157: `bool looks_like_fwsc(Stream &stream) {`
- L231: `static uint32_t physical_offset(uint32_t woven_blocks, uint32_t logical_offset, bool *contiguous, uint32_t len) {`
- L246: `static void extract_model(const char *identity, char *model, size_t model_len) {`
- L254: `static bool inspect_fwsc(Stream &stream, PackageInfo *out, char *err, size_t errlen) {`
- L542: `const char *parser_issue_name(ParserIssueCode code) {`
- L561: `const char *structural_observation_name(StructuralObservationCode code) {`
- L574: `bool inspect(Stream &stream, const char *filename, PackageInfo *out, char *err, size_t errlen) {`
- L599: `bool read_flash_bytes(Stream &stream, const PackageInfo &pkg, uint32_t flash_addr, uint8_t *buf, size_t len) {`
- L637: `bool verify_app_area(Stream &stream, const PackageInfo &pkg, uint16_t chip_key, char *err, size_t errlen) {`

### `src/fw_file.h` (173 lines)
Includes: `stddef.h`, `stdint.h`
- L7: `namespace fw {`
- L15: `struct Stream {`
- L17: `virtual bool read_at(uint32_t offset, uint8_t *buf, size_t len) = 0;`
- L24: `enum FileKind {`
- L31: `struct PackageInfo {`
- L45: `struct ComponentInfo {`
- L61: `enum ParserIssueClass : uint8_t {`
- L68: `enum ParserIssueCode : uint8_t {`
- L85: `struct ParserIssue {`
- L92: `enum StructuralObservationCode : uint8_t {`
- L103: `enum StructuralObservationSeverity : uint8_t {`
- L107: `struct StructuralObservation {`
- L118: `struct PackageContents {`
- L131: `uint16_t crc16_update(uint16_t crc, const uint8_t *d, size_t n);`
- L132: `void enc(uint8_t *d, size_t n, uint16_t key);`
- L136: `bool inspect(Stream &stream, const char *filename, PackageInfo *out, char *err, size_t errlen);`
- L145: `const char *parser_issue_name(ParserIssueCode code);`
- L146: `const char *structural_observation_name(StructuralObservationCode code);`
- L151: `bool looks_like_fwsc(Stream &stream);`
- L167: `bool read_flash_bytes(Stream &stream, const PackageInfo &pkg, uint32_t flash_addr, uint8_t *buf, size_t len);`
- L171: `bool verify_app_area(Stream &stream, const PackageInfo &pkg, uint16_t chip_key, char *err, size_t errlen);`

### `src/guided.cpp` (515 lines)
Includes: `guided.h`, `advanced.h`, `backup_recovery_ui.h`, `battery_monitor.h`, `battery_protection.h`, `engine.h`, `flasher.h`, `fm1_installation_ui.h`, `hub.h`, `inspector_fonts.h`
- L38: `namespace guided {`
- L45: `struct Page {`
- L52: `static const char *primary_label(const Page &p, const char *keys) {`
- L177: `static void sd_tick() {`
- L189: `static bool key_poll(const usbkey::KeyStats *) {`
- L208: `static void backup_progress(engine::BackupStage stage, uint32_t done, uint32_t total) {`
- L216: `static void plan_progress(uint32_t done, uint32_t total) {`
- L220: `static void write_bar(uint32_t done, uint32_t total) {`
- L230: `static bool connect(jl::Info *info) {`
- L280: `static bool backup_or_not(const jl::Info &info, char *backup_path, size_t path_length) {`
- L344: `void run(bool switch_on) {`

### `src/guided.h` (7 lines)
- L4: `namespace guided {`
- L6: `void run(bool switch_on);`

### `src/help_ui.cpp` (273 lines)
Includes: `help_ui.h`, `string.h`, `ui_keys.h`, `memory`, `new`, `inspector_fonts.h`, `ui.h`, `ui_presentation.h`
- L7: `namespace help_ui {`
- L35: `static bool append_line(Text *output, const char *text, size_t length) {`
- L90: `Input map_key(int key) {`
- L98: `Effect transition(State *state, Input input, uint8_t line_count) {`
- L115: `static bool wrap_impl(const ui_type::Font &font, const char *text, int maximum_width, Text *output) {`
- L152: `bool wrap_text(const ui_type::Font &font, const char *text, int maximum_width, WrappedText *output) {`
- L156: `bool wrap_document(const ui_type::Font &font, const char *text, int maximum_width, WrappedDocument *output) {`
- L162: `bool has_below(const State &state, uint8_t line_count) {`
- L176: `namespace help_ui {`
- L185: `static void draw_horizontal_navigation_triangles(int y) {`
- L190: `static void draw_vertical_navigation_triangles(int y) {`
- L196: `static void draw(const HelpTopic &topic, const Text &wrapped, const State &state, const char *status) {`
- L232: `static void show(const HelpTopic &topic, const Text &wrapped, const char *status) {`
- L253: `void run(const HelpTopic &topic) {`
- L259: `void run_document(const HelpTopic &topic) {`
- L260: `std::unique_ptr<WrappedDocument> wrapped(new (std::nothrow) WrappedDocument);`

### `src/help_ui.h` (71 lines)
Includes: `stddef.h`, `stdint.h`, `ui_typography.h`
- L8: `namespace help_ui {`
- L17: `struct HelpTopic {`
- L23: `struct WrappedText {`
- L29: `struct WrappedDocument {`
- L34: `enum Input : uint8_t {`
- L41: `enum Effect : uint8_t {`
- L47: `struct State {`
- L51: `const HelpTopic &topic_for_home(uint8_t home_item);`
- L52: `Input map_key(int key);`
- L53: `Effect transition(State *state, Input input, uint8_t line_count);`
- L54: `bool wrap_text(const ui_type::Font &font, const char *text, int maximum_width, WrappedText *output);`
- L55: `bool wrap_document(const ui_type::Font &font, const char *text, int maximum_width, WrappedDocument *output);`
- L56: `constexpr int topic_body_width(const HelpTopic &topic) {`
- L59: `bool has_above(const State &state);`
- L60: `bool has_below(const State &state, uint8_t line_count);`
- L66: `void run(const HelpTopic &topic);`
- L67: `void run_document(const HelpTopic &topic);`
- L68: `void run(uint8_t home_item);`

### `src/home_ui.cpp` (48 lines)
Includes: `home_ui.h`, `ui_keys.h`
- L5: `namespace home_ui {`
- L13: `State initial_state(int selection) {`
- L19: `Input map_key(int key) {`
- L23: `Input map_context_input(contextual_ui::Input input) {`
- L31: `Effect transition(State *state, Input input, uint8_t *action) {`

### `src/home_ui.h` (43 lines)
Includes: `stdint.h`, `contextual_ui.h`
- L7: `namespace home_ui {`
- L18: `enum Input : uint8_t {`
- L26: `enum Effect : uint8_t {`
- L33: `struct State {`
- L38: `Input map_key(int key);`
- L39: `Input map_context_input(contextual_ui::Input input);`
- L40: `Effect transition(State *state, Input input, uint8_t *action = nullptr);`
- L41: `const char *label(uint8_t item);`

### `src/hub.cpp` (3263 lines)
Includes: `hub.h`, `HTTPClient.h`, `M5Cardputer.h`, `Preferences.h`, `memory`, `new`, `firmware_favourites_nvs.h`, `firmware_category_ui.h`, `sd_category_hints.h`, `catalogue_wait_ui.h`
- L46: `namespace hub {`
- L65: `enum CatId : uint8_t {`
- L89: `struct DownloadSelection {`
- L96: `struct HubTransferUi {`
- L126: `static bool entry_favourite(const HubEntry &entry) {`
- L131: `static void invalidate_browse_index() {`
- L140: `static void release_ram_storage() {`
- L153: `static void free_ram_buf() {`
- L174: `using HubLoadingUi = catalogue_wait_ui::Screen;`
- L176: `static void draw_transfer_dynamic(const HubTransferUi &state) {`
- L197: `static void draw_transfer_screen(HubTransferUi *state) {`
- L225: `static void draw_transfer_footer(const HubTransferUi &state) {`
- L264: `static void show_transfer_failure(HubTransferUi *state, const char *message) {`
- L298: `static void acknowledge_transfer_failure(HubTransferUi *state, const char *message) {`
- L305: `static const char *https_failure_message(int http_code, WiFiClientSecure &client) {`
- L315: `static bool ensure_ram_buf() {`
- L329: `static void wifi_off() {`
- L334: `static void log_https_memory(const char *stage) {`
- L373: `static bool ensure_network_time() {`
- L403: `static void configure_secure_http(HTTPClient &http) {`
- L531: `static bool load_wifi_creds(char *ssid, size_t slen, char *pass, size_t plen) {`
- L557: `static void save_wifi_creds(const char *ssid, const char *pass) {`
- L573: `static bool connect_wifi_with(const char *ssid, const char *pass, bool *want_scan = nullptr) {`
- L639: `static bool wifi_setup_ui() {`
- L778: `static bool ensure_wifi() {`
- L790: `static void load_local_timezone() {`
- L802: `static bool fetch_local_timezone(char *zone, size_t capacity) {`
- L854: `static void refresh_local_timezone() {`
- L896: `static bool ensure_secure_network() {`
- L902: `static CatId kind_to_cat(const char *kind) {`

### `src/hub.h` (29 lines)
Includes: `backup_metadata.h`
- L10: `namespace firmware_category_ui { class SdHints; }`
- L11: `namespace hub_catalog { struct HubEntry; }`
- L13: `namespace hub {`
- L16: `void run(bool resume_after_install = false);`
- L19: `bool lookup_package_identity(const char *sha256, backup_metadata::Identity *identity);`

### `src/hub_availability.h` (145 lines)
Includes: `stddef.h`, `stdint.h`, `stdio.h`, `string.h`, `hub_catalog.h`, `hub_security.h`, `hub_release.h`, `hub_origin.h`
- L13: `namespace hub_availability {`
- L17: `inline bool local_path(const hub_catalog::HubEntry &entry, char *path, size_t capacity) {`
- L25: `inline bool has_asset_metadata(const hub_catalog::HubMetadata &metadata) {`
- L32: `inline bool has_release_tag(const hub_catalog::HubMetadata &metadata) {`
- L40: `inline bool has_tag_metadata(const hub_catalog::HubMetadata &metadata) {`
- L80: `class LocalSizeFilter {`
- L82: `void add(uint64_t size) {`
- L87: `bool may_contain(uint32_t size) const {`
- L93: `static uint16_t bucket(uint32_t size) {`
- L108: `class RepositoryWindow {`

### `src/hub_browse_index.h` (55 lines)
Includes: `stdint.h`
- L5: `namespace hub_browse_index {`
- L13: `inline void set_favourite(uint8_t *flags, bool value) {`
- L19: `inline uint8_t base_flags(uint8_t category, bool direct, bool local = false) {`
- L25: `inline void set_search_match(uint8_t *flags, bool matches) {`
- L31: `inline void set_available(uint8_t *flags, bool available) {`
- L37: `inline void set_acquisition(uint8_t *flags, bool direct, bool local) {`

### `src/hub_cache_promotion.h` (36 lines)
- L3: `namespace hub_cache_promotion {`

### `src/hub_cache_session.h` (38 lines)
Includes: `stdint.h`
- L5: `namespace hub_cache_session {`
- L8: `class Session {`
- L10: `void establish(const char *path, const Info &info, uint32_t storage_generation) {`
- L16: `void invalidate() {`
- L22: `bool get(uint32_t storage_generation, const char **path, Info *info) {`

### `src/hub_cache_validation.h` (48 lines)
Includes: `stddef.h`, `stdint.h`
- L6: `namespace hub_cache_validation {`
- L10: `struct StringPoolSummary {`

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

### `src/hub_local_time.cpp` (132 lines)
Includes: `hub_local_time.h`, `string.h`, `limits`, `system_time.h`, `hub_timezone_data.inc`
- L8: `namespace hub_local_time {`
- L10: `struct Transition { uint32_t minute; int16_t offset_minutes; };`
- L11: `struct Series { uint16_t first, count; };`
- L12: `struct Zone { uint16_t name_offset, series; };`
- L15: `const Zone *find_zone(const char *name) {`
- L30: `class FlatJson {`
- L36: `bool string(const char *&start, size_t &length, bool &escaped) {`
- L59: `bool skip_value() {`
- L77: `bool to_local(const char *name, time_t utc, struct tm *local) {`
- L100: `bool parse_response(const char *json, size_t length, char *zone, size_t capacity) {`
- L104: `FlatJson reader(json, length);`
- L126: `bool refresh_due(uint64_t last_attempt, time_t now) {`

### `src/hub_local_time.h` (19 lines)
Includes: `stddef.h`, `stdint.h`, `time.h`
- L7: `namespace hub_local_time {`
- L13: `bool known_zone(const char *name);`
- L14: `bool to_local(const char *name, time_t utc, struct tm *local);`
- L16: `bool parse_response(const char *json, size_t length, char *zone, size_t capacity);`
- L17: `bool refresh_due(uint64_t last_attempt, time_t now);`

### `src/hub_origin.h` (279 lines)
Includes: `stdio.h`, `string.h`, `strings.h`, `hub_catalog.h`, `hub_security.h`, `hub_release.h`
- L10: `namespace hub_origin {`
- L17: `struct Route {`
- L24: `enum Pattern : uint8_t { FIXED, VERSION, VERSION_TWICE, RAINBOW, RELEASE_FILENAME } mode;`
- L27: `inline const Route *routes(size_t *count) {`
- L131: `inline bool safe_component(const char *value) {`
- L135: `inline bool safe_asset_filename(const char *filename) {`
- L204: `inline const Route *find(const hub_catalog::HubEntry &entry, const char *repository) {`
- L247: `enum Attempt : uint8_t { ATTEMPT_SUCCESS, ATTEMPT_NEXT, ATTEMPT_STOP };`

### `src/hub_release.cpp` (228 lines)
Includes: `hub_release.h`, `hub_security.h`, `stdio.h`, `string.h`, `strings.h`
- L8: `namespace hub_release {`
- L10: `bool valid_tag(const char *tag) {`
- L20: `bool api_url(const char *repository, const char *tag, char *url, size_t capacity) {`
- L38: `class Json {`
- L44: `bool literal(const char *s) {`
- L49: `bool string(char *out, size_t capacity) {`
- L91: `bool number(uint64_t *integer = nullptr) {`
- L139: `void advance() {`
- L152: `struct Matches {`
- L157: `bool asset(Json &j, uint32_t size, const char *sha, Matches &matches) {`
- L201: `Json j(read, context);`

### `src/hub_release.h` (20 lines)
Includes: `stddef.h`, `stdint.h`
- L6: `namespace hub_release {`
- L11: `using ReadByte = int (*)(void *context);`
- L13: `enum Result : uint8_t { FOUND, NO_MATCH, AMBIGUOUS, INVALID_RESPONSE };`
- L15: `bool valid_tag(const char *tag);`
- L16: `bool api_url(const char *repository, const char *tag, char *url, size_t capacity);`

### `src/hub_security.cpp` (203 lines)
Includes: `hub_security.h`, `ctype.h`, `stdio.h`, `string.h`, `strings.h`
- L8: `namespace hub_security {`
- L11: `bool contains_ignore_case(const char *text, const char *needle) {`
- L24: `bool safe_relative_path(const char *path) {`
- L33: `bool equals_ignore_case(const char *left, const char *right, size_t length) {`
- L43: `bool exact_https_host(const char *url, const char *host) {`
- L53: `const char *github_origin(const char *url) {`
- L61: `bool allowed_https_url(const char *url) {`
- L68: `bool package_url(const char *package_path, char *url, size_t url_size) {`
- L76: `bool redirect_url(const char *location, char *url, size_t url_size) {`
- L89: `bool redirect_status(int http_code) {`
- L94: `bool safe_firmware_filename(const char *package_path, char *filename, size_t filename_size) {`
- L110: `bool valid_github_repository(const char *repository) {`
- L132: `bool allowed_github_url(const char *url) {`
- L171: `GithubResponse github_response(int http_code, const char *rate_limit_remaining) {`
- L181: `bool certificate_error(int ssl_code, const char *ssl_message) {`
- L190: `bool memory_error(int http_code, const char *ssl_message) {`

### `src/hub_security.h` (53 lines)
Includes: `stddef.h`, `stdint.h`
- L6: `namespace hub_security {`
- L17: `enum AcquisitionDecision : uint8_t {`
- L23: `enum GithubResponse : uint8_t {`
- L31: `bool allowed_https_url(const char *url);`
- L32: `bool package_url(const char *package_path, char *url, size_t url_size);`
- L33: `bool redirect_url(const char *location, char *url, size_t url_size);`
- L34: `bool redirect_status(int http_code);`
- L35: `bool safe_firmware_filename(const char *package_path, char *filename, size_t filename_size);`
- L36: `bool valid_github_repository(const char *repository);`
- L39: `bool allowed_github_url(const char *url);`
- L45: `GithubResponse github_response(int http_code, const char *rate_limit_remaining);`
- L46: `bool certificate_error(int ssl_code, const char *ssl_message);`
- L47: `bool memory_error(int http_code, const char *ssl_message);`

### `src/hub_sort.h` (125 lines)
Includes: `algorithm`, `new`, `stdint.h`, `string.h`, `hub_catalog.h`
- L10: `namespace hub_sort {`
- L12: `enum Mode : uint8_t {`
- L21: `inline Mode preference(uint8_t value) {`
- L27: `inline uint64_t numeric_key(Mode mode, const hub_catalog::HubMetadata &metadata) {`
- L40: `struct NameKey {`
- L44: `inline void name_key(const hub_catalog::HubEntry &entry, NameKey *key) {`
- L58: `enum BuildResult : uint8_t { BUILT, NO_MEMORY, READ_FAILED };`
- L62: `class Order {`
- L65: `bool valid(Mode mode, uint16_t count) const {`
- L73: `BuildResult build(Mode mode, uint16_t count, Reader read) {`
- L96: `BuildResult build_keys(uint16_t count, Reader read, MakeKey make_key, Compare compare) {`

### `src/hub_ui.cpp` (646 lines)
Includes: `hub_ui.h`, `ctype.h`, `stdio.h`, `string.h`, `inspector_fonts.h`, `ui_keys.h`, `ui_presentation.h`
- L11: `namespace hub_ui {`
- L100: `static bool equals_ignore_case(const char *left, const char *right) {`
- L112: `static void normalize(ListState *state, int count, uint8_t visible_rows) {`
- L128: `static void normalize_options(OptionsState *state, uint8_t count) {`
- L142: `Input map_key(Context context, int key) {`
- L183: `contextual_ui::Actions download_complete_actions() {`
- L187: `Input download_complete_input(int key) {`
- L193: `bool move_list(ListState *state, int count, int delta, uint8_t visible_rows) {`
- L203: `bool selection_visible(const ListState &state, uint8_t visible_rows) {`
- L209: `bool has_below(const ListState &state, int count, uint8_t visible_rows) {`
- L213: `uint8_t options_item_count(bool search_active) {`
- L217: `OptionsState initial_options_state(bool search_active, int selection) {`
- L226: `OptionEffect options_transition(OptionsState *state, Input input, bool search_active, OptionAction *action) {`
- L262: `bool options_selection_visible(const OptionsState &state) {`
- L269: `bool options_has_below(const OptionsState &state, bool search_active) {`
- L273: `const char *option_label(uint8_t item, bool search_active) {`
- L278: `bool is_filter_option(uint8_t item, bool search_active) {`
- L282: `bool is_sort_option(uint8_t item, bool search_active) {`
- L286: `const char *sort_label(hub_sort::Mode mode) {`
- L296: `const char *sort_menu_label(uint8_t item) {`
- L302: `BrowserOption browser_option(uint8_t item, bool selected) {`
- L308: `const char *browser_option_label(BrowserOption option, bool starred, bool favourites_only) {`
- L315: `const contextual_ui::Actions &detail_actions(bool can_open, bool can_delete) {`
- L323: `void format_hub_title(const char *search, char *output, size_t output_size) {`
- L338: `bool commit_search(char *query, size_t query_size, const char *edited, bool accepted) {`
- L345: `bool clear_search(char *query, size_t query_size) {`
- L351: `SearchOutcome submit_search(char *query, size_t query_size, const char *edited, bool accepted) {`
- L357: `static bool contains_ignore_case(const char *haystack, const char *query) {`
- L369: `bool matches_search(const hub_catalog::HubEntry &entry, const char *query) {`
- L400: `BrowserHeaderLayout browser_header_layout(const char *title, uint16_t count) {`

### `src/hub_ui.h` (201 lines)
Includes: `stddef.h`, `stdint.h`, `contextual_ui.h`, `help_ui.h`, `hub_sort.h`, `ui_typography.h`
- L11: `namespace hub_ui {`
- L47: `enum Context : uint8_t {`
- L54: `enum Input : uint8_t {`
- L71: `enum OptionAction : uint8_t {`
- L83: `enum OptionEffect : uint8_t {`
- L90: `struct ListState {`
- L95: `struct OptionsState {`
- L100: `struct TextLine {`
- L106: `enum TransferKind : uint8_t {`
- L111: `enum TransferStage : uint8_t {`
- L121: `struct TransferPresentation {`
- L129: `Input map_key(Context context, int key);`
- L131: `contextual_ui::Actions download_complete_actions();`
- L132: `Input download_complete_input(int key);`
- L133: `bool move_list(ListState *state, int count, int delta, uint8_t visible_rows = BROWSER_VISIBLE_ROWS);`
- L134: `bool selection_visible(const ListState &state, uint8_t visible_rows = BROWSER_VISIBLE_ROWS);`
- L135: `bool has_above(const ListState &state);`
- L136: `bool has_below(const ListState &state, int count, uint8_t visible_rows = BROWSER_VISIBLE_ROWS);`
- L138: `uint8_t options_item_count(bool search_active);`
- L142: `bool options_selection_visible(const OptionsState &state);`
- L143: `bool options_has_above(const OptionsState &state);`
- L144: `bool options_has_below(const OptionsState &state, bool search_active);`
- L145: `const char *option_label(uint8_t item, bool search_active);`
- L146: `bool is_filter_option(uint8_t item, bool search_active);`
- L147: `bool is_sort_option(uint8_t item, bool search_active);`
- L148: `const char *sort_label(hub_sort::Mode mode);`
- L150: `const char *sort_menu_label(uint8_t item);`
- L151: `enum BrowserOption : uint8_t { BROWSER_CANCEL, BROWSER_SEARCH, BROWSER_FAVOURITE, BROWSER_FILTER };`
- L152: `uint8_t browser_option_count(bool selected);`
- L153: `BrowserOption browser_option(uint8_t item, bool selected);`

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

### `src/installation_log.cpp` (192 lines)
Includes: `installation_log.h`, `stdarg.h`, `stdio.h`, `string.h`
- L7: `namespace installation_log {`
- L14: `void append_text(char *out, size_t capacity, const char *format, ...) {`
- L26: `const char *source_name(Source source) {`
- L32: `void deactivate(Recorder *recorder) {`
- L36: `void capture(uint32_t now_ms, const char *text) {`
- L40: `bool format_filename(uint32_t identifier, char *out, size_t capacity) {`
- L47: `bool parse_filename(const char *name, uint32_t *identifier) {`
- L65: `uint32_t next_identifier(const uint32_t *identifiers, size_t count) {`
- L98: `bool Recorder::write(const char *text) {`
- L145: `void Recorder::formatted_line(uint32_t elapsed_ms, const char *label, const char *value) {`
- L153: `void Recorder::line(uint32_t now_ms, const char *label, const char *value) {`
- L157: `void Recorder::queue(uint32_t now_ms, const char *text) {`
- L169: `void Recorder::flush() {`
- L181: `void Recorder::finish(uint32_t now_ms, const char *outcome) {`

### `src/installation_log.h` (89 lines)
Includes: `stddef.h`, `stdint.h`
- L6: `namespace installation_log {`
- L14: `enum Source : uint8_t {`
- L19: `struct Battery {`
- L26: `struct Metadata {`
- L35: `class Storage {`
- L38: `virtual bool create(const char *path, const char *text) = 0;`
- L39: `virtual bool append(const char *path, const char *text) = 0;`
- L42: `class Recorder {`
- L46: `void line(uint32_t now_ms, const char *label, const char *value);`
- L47: `void queue(uint32_t now_ms, const char *text);`
- L48: `void flush();`
- L49: `void finish(uint32_t now_ms, const char *outcome);`
- L57: `struct PendingEvent {`
- L62: `bool write(const char *text);`
- L63: `void formatted_line(uint32_t elapsed_ms, const char *label, const char *value);`
- L77: `const char *source_name(Source source);`
- L78: `void activate(Recorder *recorder);`
- L79: `void deactivate(Recorder *recorder);`
- L80: `void capture(uint32_t now_ms, const char *text);`
- L81: `bool format_filename(uint32_t identifier, char *out, size_t capacity);`
- L82: `bool parse_filename(const char *name, uint32_t *identifier);`
- L83: `uint32_t next_identifier(const uint32_t *identifiers, size_t count);`

### `src/installation_log_sd.cpp` (137 lines)
Includes: `installation_log_sd.h`, `SD.h`, `stdio.h`, `string.h`, `sdcard.h`
- L9: `namespace installation_log_sd {`
- L12: `class SdStorage : public installation_log::Storage {`
- L14: `bool create(const char *path, const char *text) override {`
- L24: `bool append(const char *path, const char *text) override {`
- L37: `void insert_entry(Catalog *catalog, const Entry &entry) {`
- L49: `bool scan_directory(Catalog *catalog, uint32_t *maximum) {`
- L81: `void apply_retention() {`
- L115: `bool scan(Catalog *catalog) {`

### `src/installation_log_sd.h` (28 lines)
Includes: `stdint.h`, `installation_log.h`
- L7: `namespace installation_log_sd {`
- L12: `struct Entry {`
- L19: `struct Catalog {`
- L26: `bool scan(Catalog *catalog);`

### `src/installation_log_ui.cpp` (269 lines)
Includes: `installation_log_ui.h`, `M5Cardputer.h`, `SD.h`, `stdio.h`, `contextual_ui.h`, `installation_log.h`, `installation_log_sd.h`, `installation_log_viewer.h`, `inspector_fonts.h`, `ui.h`
- L15: `namespace installation_log_ui {`
- L29: `void draw_list(const installation_log_sd::Catalog &catalog, uint8_t selected, uint8_t first) {`
- L53: `uint32_t count_lines(File &file) {`
- L64: `bool read_line(File &file, uint32_t wanted, char out[VIEW_LINE_CHARS]) {`
- L83: `uint16_t segment_count(File &file, uint32_t line) {`
- L171: `void view(const installation_log_sd::Entry &entry) {`
- L229: `void run() {`

### `src/installation_log_ui.h` (7 lines)
- L3: `namespace installation_log_ui {`
- L5: `void run();`

### `src/installation_log_viewer.cpp` (111 lines)
Includes: `installation_log_viewer.h`
- L3: `namespace installation_log_viewer {`
- L5: `State initial_state(uint32_t now_ms) {`
- L11: `void reset_marquee(State *state, uint32_t now_ms) {`
- L15: `bool move_normal(State *state, int delta, uint32_t line_count, uint32_t now_ms) {`
- L57: `void toggle_mode(State *state, uint32_t line_count, uint32_t now_ms) {`
- L76: `int marquee_offset(const State &state, uint32_t now_ms, int text_width, int available_width) {`
- L92: `uint16_t wrapped_segment_count(const ui_type::Font &font, const char *text, int maximum_width) {`
- L107: `contextual_ui::Actions actions(Mode mode) {`

### `src/installation_log_viewer.h` (42 lines)
Includes: `stddef.h`, `stdint.h`, `contextual_ui.h`, `ui_typography.h`
- L9: `namespace installation_log_viewer {`
- L16: `enum Mode : uint8_t {`
- L21: `struct State {`
- L31: `bool move_normal(State *state, int delta, uint32_t line_count, uint32_t now_ms);`
- L34: `void toggle_mode(State *state, uint32_t line_count, uint32_t now_ms);`
- L35: `void reset_marquee(State *state, uint32_t now_ms);`
- L36: `int marquee_offset(const State &state, uint32_t now_ms, int text_width, int available_width);`
- L37: `uint16_t wrapped_segment_count(const ui_type::Font &font, const char *text, int maximum_width);`
- L40: `contextual_ui::Actions actions(Mode mode);`

### `src/installation_ui.cpp` (369 lines)
Includes: `installation_ui.h`, `stdio.h`, `string.h`, `strings.h`
- L7: `namespace installation_ui {`
- L9: `PreparationFailurePresentation preparation_failure(bool identity_valid, bool target_check_passed) {`
- L25: `void format_timeout_details(const char *firmware_name, char *out, size_t capacity) {`
- L35: `contextual_ui::Actions confirmation_actions(bool ready) {`
- L47: `ConfirmationEffect confirmation_effect(int key, bool ready, bool armed) {`
- L73: `WarningEffect warning_effect(int key) {`
- L95: `bool measured_stage(official_legacy_ota::Stage stage) {`
- L100: `bool interval_elapsed(uint32_t now_ms, uint32_t then_ms, uint32_t interval_ms) {`
- L106: `bool is_completion_result(const ResultPresentation &presentation) {`
- L111: `const char *completion_headline(uint8_t index) {`
- L115: `uint8_t next_completion_headline(uint8_t index) {`
- L119: `void filename_display_name(const char *filename, char *out, size_t capacity) {`
- L219: `ProgressRefresh service_progress(ProgressState *state, uint32_t now_ms) {`
- L335: `int measured_progress_width(uint8_t percent) {`
- L340: `int indeterminate_progress_x(uint8_t phase) {`
- L347: `int scanner_progress_x(uint8_t phase) {`
- L355: `uint32_t elapsed_installation_ms(const ProgressState &state, uint32_t now_ms) {`
- L359: `void format_elapsed(uint32_t elapsed_ms, char *out, size_t capacity) {`

### `src/installation_ui.h` (159 lines)
Includes: `stddef.h`, `stdint.h`, `contextual_ui.h`, `official_legacy_ota.h`, `official_legacy_ota_transport.h`
- L10: `namespace installation_ui {`
- L18: `struct PreparationFailurePresentation {`
- L23: `PreparationFailurePresentation preparation_failure(bool identity_valid, bool target_check_passed);`
- L35: `void format_timeout_details(const char *firmware_name, char *out, size_t capacity);`
- L55: `enum ProgressMode : uint8_t {`
- L61: `struct ProgressPresentation {`
- L70: `enum ProgressRefresh : uint8_t {`
- L78: `struct ProgressState {`
- L90: `enum ResultKind : uint8_t {`
- L96: `struct ResultPresentation {`
- L103: `struct FirmwareWarning {`
- L109: `enum WarningEffect : uint8_t {`
- L115: `enum ConfirmationEffect : uint8_t {`
- L123: `constexpr const char *confirmation_warning(bool armed) {`
- L127: `contextual_ui::Actions confirmation_actions(bool ready);`
- L128: `contextual_ui::Actions warning_actions();`
- L129: `contextual_ui::Actions critical_actions();`
- L130: `contextual_ui::Actions result_actions();`
- L131: `contextual_ui::Actions completion_actions();`
- L132: `ConfirmationEffect confirmation_effect(int key, bool ready, bool armed);`
- L135: `WarningEffect warning_effect(int key);`
- L143: `ProgressRefresh service_progress(ProgressState *state, uint32_t now_ms);`
- L147: `bool is_completion_result(const ResultPresentation &presentation);`
- L148: `const char *completion_headline(uint8_t index);`
- L149: `uint8_t next_completion_headline(uint8_t index);`
- L150: `void filename_display_name(const char *filename, char *out, size_t capacity);`
- L153: `int measured_progress_width(uint8_t percent);`
- L154: `int indeterminate_progress_x(uint8_t phase);`
- L155: `int scanner_progress_x(uint8_t phase);`
- L156: `uint32_t elapsed_installation_ms(const ProgressState &state, uint32_t now_ms);`

### `src/jl.cpp` (425 lines)
Includes: `jl.h`, `stdio.h`, `string.h`, `freertos/FreeRTOS.h`, `freertos/task.h`, `mflr_loader.h`, `uboot_host.h`
- L15: `namespace jl {`
- L48: `uint16_t crc16_update(uint16_t crc, const uint8_t *d, size_t n) {`
- L56: `uint32_t crc32_update(uint32_t crc, const uint8_t *d, size_t n) {`
- L70: `void crc_cipher(const uint8_t *in, uint8_t *out, size_t n, uint32_t key) {`
- L90: `static void be32(uint8_t *p, uint32_t v) {`
- L143: `static bool upload(uint32_t addr, const uint8_t *img, size_t n, char *err, size_t errlen) {`
- L165: `static bool jump_to_loader(uint32_t addr, char *err, size_t errlen) {`
- L186: `static bool start_own(bool running, uint32_t running_addr, Log log, char *err, size_t errlen) {`
- L204: `static bool loader_has_flash() {`
- L218: `static const char *bundled_version() {`
- L230: `bool start(Info *info, Log log, char *err, size_t errlen) {`
- L313: `bool read(uint32_t addr, uint8_t *buf, uint32_t n, char *err, size_t errlen) {`
- L344: `bool erase(uint32_t addr, uint32_t n, char *err, size_t errlen) {`
- L362: `bool program(uint32_t addr, const uint8_t *data, uint32_t n, char *err, size_t errlen) {`
- L390: `bool crc32(uint32_t addr, uint32_t n, uint32_t *crc, char *err, size_t errlen) {`
- L399: `bool ping() {`
- L406: `bool restart(char *err, size_t errlen) {`
- L420: `void reset_session() {`

### `src/jl.h` (47 lines)
Includes: `stddef.h`, `stdint.h`
- L7: `namespace jl {`
- L11: `void crc_cipher(const uint8_t *in, uint8_t *out, size_t n, uint32_t key);`
- L13: `struct Info {`
- L29: `bool start(Info *info, Log log, char *err, size_t errlen);`
- L31: `bool read(uint32_t addr, uint8_t *buf, uint32_t n, char *err, size_t errlen);`
- L33: `bool crc32(uint32_t addr, uint32_t n, uint32_t *crc, char *err, size_t errlen);`
- L35: `bool erase(uint32_t addr, uint32_t n, char *err, size_t errlen);`
- L38: `bool program(uint32_t addr, const uint8_t *data, uint32_t n, char *err, size_t errlen);`
- L40: `bool ping();`
- L42: `bool restart(char *err, size_t errlen);`
- L45: `void reset_session();`

### `src/main.cpp` (65 lines)
Includes: `M5Cardputer.h`, `nvs_flash.h`, `stdio.h`, `advanced.h`, `development_build.h`, `diagnostic_log.h`, `guided.h`, `fm1_installation_ui.h`, `hub.h`, `modes.h`
- L32: `void setup() {`
- L58: `void loop() {`

### `src/mflr_loader.h` (768 lines)
Includes: `stdint.h`
- No matching top-level declarations (inspect source if needed)

### `src/modes.cpp` (34 lines)
Includes: `modes.h`, `Arduino.h`, `esp_attr.h`, `esp_system.h`
- L7: `namespace modes {`
- L13: `void restart_into(Mode m, const char *retry_path) {`
- L26: `BootRequest at_boot() {`

### `src/modes.h` (55 lines)
Includes: `stdint.h`, `stddef.h`, `string.h`
- L9: `namespace modes {`
- L11: `enum Mode : uint32_t { GUIDED = 1, ADVANCED = 2, GUIDED_SWITCH_ON = 3, FIRMWARE_HUB = 4,`
- L15: `struct BootRequest {`
- L21: `constexpr Mode requested_mode(bool software_restart, bool valid_magic, uint32_t stored) {`
- L28: `constexpr Mode installation_return_mode(Mode original, bool connection_timeout) {`
- L33: `inline bool set_retry_path(BootRequest &request, const char *path) {`
- L53: `BootRequest at_boot();`

### `src/official_legacy_ota.cpp` (607 lines)
Includes: `official_legacy_ota.h`, `stdio.h`, `string.h`
- L6: `namespace official_legacy_ota {`
- L24: `void copy_text(char *out, size_t capacity, const char *text) {`
- L27: `bool printable(const char *s) {`
- L32: `bool digits(const char *s) {`
- L37: `bool open_identity(const char *s) {`
- L45: `bool community_identity(const char *s) {`
- L48: `bool loader_identity(const char *s) {`
- L52: `bool community_loader(const char *s) {`
- L56: `bool parse_identity(const Packet &packet, char out[IDENTITY_SIZE]) {`
- L64: `bool parse_capability(const Packet &packet, ota_capability::Capability *out) {`
- L85: `bool loader_matches(const Selection &selection, bool community, const char *identity) {`
- L90: `bool find_community_loader(const fm1_fwsc_package::Package &package, char out[IDENTITY_SIZE]) {`
- L157: `bool package_uses_official_loader(const fm1_fwsc_package::Package &package, bool *official) {`
- L164: `bool package_flash_head(const fm1_fwsc_package::Package &package, uint16_t *crc) {`
- L264: `bool parse_frame(const uint8_t *sysex, size_t length, Packet *out) {`
- L317: `bool Session::receive(const uint8_t *sysex, size_t length, uint32_t now_ms, Action *action) {`
- L352: `bool Session::tick(uint32_t now_ms, Action *action) {`
- L388: `bool Session::disconnected(uint32_t now_ms, Action *action) {`
- L413: `bool Session::reconnected(uint32_t now_ms, Action *action) {`
- L423: `bool Session::emit_query(uint8_t command, Action *action) {`
- L427: `bool Session::emit_arm(uint32_t now_ms, Action *action) {`
- L436: `bool Session::start_loader(uint32_t now_ms, Action *action) {`
- L441: `bool Session::start_application(uint32_t now_ms, Action *action) {`
- L446: `bool Session::resume_transfer(State state, uint32_t now_ms, Action *action) {`
- L454: `bool Session::emit_activation(uint32_t, Action *action) {`
- L477: `bool Session::handle_identity(const Packet &packet, uint32_t now_ms, Action *action) {`
- L529: `bool Session::handle_transfer(const Packet &packet, uint32_t now_ms, Action *action) {`
- L547: `bool Session::fail(Failure failure, Action *action) {`
- L561: `void Session::report(Stage stage, uint8_t percent) {`
- L565: `void Session::mark_progress(uint32_t address, uint32_t length) {`

### `src/official_legacy_ota.h` (194 lines)
Includes: `stddef.h`, `stdint.h`, `fm1_fwsc_package.h`, `ota_capability.h`
- L12: `namespace official_legacy_ota {`
- L23: `enum CapabilityObservation : uint8_t {`
- L29: `enum Mode : uint8_t {`
- L34: `enum UpdaterRestriction : uint8_t {`
- L39: `struct TargetObservation {`
- L50: `struct SessionConfig {`
- L62: `struct Selection {`
- L77: `bool package_uses_official_loader(const fm1_fwsc_package::Package &package, bool *official);`
- L78: `bool package_flash_head(const fm1_fwsc_package::Package &package, uint16_t *crc);`
- L80: `struct Packet {`
- L86: `bool parse_frame(const uint8_t *sysex, size_t length, Packet *out);`
- L90: `enum Stage : uint8_t {`
- L94: `using ProgressCallback = void (*)(void *context, Stage stage, uint8_t percent);`
- L96: `enum ActionType : uint8_t {`
- L100: `struct Action {`
- L110: `enum State : uint8_t {`
- L120: `enum Failure : uint8_t {`
- L130: `class Session {`
- L135: `bool receive(const uint8_t *sysex, size_t length, uint32_t now_ms, Action *action);`
- L136: `bool tick(uint32_t now_ms, Action *action);`
- L137: `bool disconnected(uint32_t now_ms, Action *action);`
- L138: `bool reconnected(uint32_t now_ms, Action *action);`
- L148: `const char *failure_text() const;`
- L151: `bool emit_query(uint8_t command, Action *action);`
- L152: `bool emit_activation(uint32_t now_ms, Action *action);`
- L153: `bool emit_arm(uint32_t now_ms, Action *action);`
- L156: `bool handle_identity(const Packet &packet, uint32_t now_ms, Action *action);`
- L157: `bool handle_transfer(const Packet &packet, uint32_t now_ms, Action *action);`
- L158: `bool start_loader(uint32_t now_ms, Action *action);`
- L159: `bool start_application(uint32_t now_ms, Action *action);`

### `src/official_legacy_ota_hardware.cpp` (62 lines)
Includes: `official_legacy_ota_hardware.h`
- L11: `namespace official_legacy_ota_hardware {`

### `src/official_legacy_ota_hardware.h` (35 lines)
Includes: `stddef.h`, `stdint.h`, `official_legacy_ota.h`, `official_legacy_ota_transport.h`
- L11: `namespace official_legacy_ota_hardware {`
- L13: `using Cancel = bool (*)(void *context);`
- L17: `bool enabled();`

### `src/official_legacy_ota_hardware_usb.cpp` (33 lines)
Includes: `official_legacy_ota_hardware.h`, `uboot_host.h`, `uboot_host_legacy_ota.h`
- L6: `namespace official_legacy_ota_hardware {`
- L23: `official_legacy_ota_transport::Adapter adapter(link);`

### `src/official_legacy_ota_transport.cpp` (432 lines)
Includes: `official_legacy_ota_transport.h`, `string.h`
- L5: `namespace official_legacy_ota_transport {`
- L13: `size_t event_count(uint8_t cin) {`
- L58: `uint32_t ConnectionGeneration::attached() {`
- L67: `void ConnectionGeneration::detached() {`
- L73: `void ConnectionGeneration::opened() {`
- L78: `void ConnectionGeneration::closed() {`
- L83: `bool ConnectionGeneration::current() const {`
- L113: `void Decoder::reset() {`
- L198: `void Adapter::close() {`
- L210: `void Adapter::notify(Event event) {`
- L214: `Result Adapter::send_frame(const uint8_t *sysex, size_t length) {`
- L251: `Result Adapter::process_action() {`
- L292: `Result Adapter::pump() {`
- L374: `Result Adapter::disconnected() {`
- L390: `Result Adapter::io_failure(IoResult result) {`
- L405: `const char *result_text(Result result) {`
- L420: `const char *event_text(Event event) {`

### `src/official_legacy_ota_transport.h` (159 lines)
Includes: `stddef.h`, `stdint.h`, `official_legacy_ota.h`
- L10: `namespace official_legacy_ota_transport {`
- L16: `struct MidiInterface {`
- L31: `class ConnectionGeneration {`
- L33: `uint32_t attached();`
- L34: `void detached();`
- L35: `void opened();`
- L36: `void closed();`
- L37: `bool current() const;`
- L47: `enum IoResult : uint8_t {`
- L55: `class Link {`
- L58: `virtual IoResult open(uint32_t timeout_ms) = 0;`
- L59: `virtual void close() = 0;`
- L60: `virtual bool connected() const = 0;`
- L65: `virtual uint32_t now_ms() const = 0;`
- L66: `virtual bool cancelled() const = 0;`
- L67: `virtual IoResult delay_ms(uint32_t duration_ms) = 0;`
- L75: `enum DecodeResult : uint8_t {`
- L82: `class Decoder {`
- L88: `void reset();`
- L96: `enum Result : uint8_t {`
- L109: `enum Event : uint8_t {`
- L117: `using EventCallback = void (*)(void *context, Event event, uint32_t now_ms);`
- L118: `using ServiceCallback = void (*)(void *context);`
- L120: `class Adapter {`
- L135: `void close();`
- L138: `Result pump();`
- L139: `Result process_action();`
- L140: `Result send_frame(const uint8_t *sysex, size_t length);`
- L141: `Result disconnected();`
- L142: `Result io_failure(IoResult result);`

### `src/operation_log_support.cpp` (68 lines)
Includes: `operation_log_support.h`, `Arduino.h`, `stdio.h`, `battery_monitor.h`, `installation_log_sd.h`
- L13: `namespace operation_log_support {`
- L16: `void identify(const jl::Info *info, char *out, size_t capacity) {`
- L57: `void device(installation_log::Recorder *recorder, const jl::Info &info) {`
- L64: `void finish(installation_log::Recorder *recorder, const char *outcome) {`

### `src/operation_log_support.h` (13 lines)
Includes: `engine.h`, `installation_log.h`
- L6: `namespace operation_log_support {`
- L10: `void device(installation_log::Recorder *recorder, const jl::Info &info);`
- L11: `void finish(installation_log::Recorder *recorder, const char *outcome);`

### `src/ota_capability.cpp` (113 lines)
Includes: `ota_capability.h`, `string.h`
- L5: `namespace ota_capability {`
- L42: `uint16_t little16(const uint8_t *bytes) {`
- L46: `uint32_t little32(const uint8_t *bytes) {`
- L53: `ParseResult parse_response(const uint8_t *sysex, size_t length, Capability *out) {`
- L83: `bool parse_bootloader_info(const uint8_t *sysex, size_t length, BootloaderInfo *out) {`

### `src/ota_capability.h` (55 lines)
Includes: `stddef.h`, `stdint.h`
- L11: `namespace ota_capability {`
- L15: `enum ParseResult : uint8_t {`
- L22: `struct Capability {`
- L35: `struct BootloaderInfo {`
- L48: `ParseResult parse_response(const uint8_t *sysex, size_t length, Capability *out);`
- L53: `bool parse_bootloader_info(const uint8_t *sysex, size_t length, BootloaderInfo *out);`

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

### `src/recognition.cpp` (528 lines)
Includes: `recognition.h`, `ctype.h`, `stdio.h`, `string.h`
- L7: `namespace recognition {`
- L10: `static void set_text(char *dst, size_t dst_len, const char *src) {`
- L14: `static bool same_text(const char *a, const char *b) {`
- L18: `static int lower_char(char c) {`
- L22: `static bool starts_with_ci(const char *text, const char *pattern) {`
- L32: `static bool contains_ci(const char *text, const char *pattern) {`
- L40: `static bool text_matches(const char *actual, const char *expected, TextMatch match, bool case_insensitive) {`
- L53: `static Confidence confidence_for(EvidenceLevel level) {`
- L64: `static void add_warning(Report &report, WarningCode code, uint16_t node, const char *text) {`
- L152: `static int find_candidate(const Report &report, const Rule &rule) {`
- L164: `static uint8_t add_candidate(Report &report, const Rule &rule) {`
- L216: `static void add_structural_claims(const artifact::Report &artifact_report, Report &report) {`
- L261: `static bool top_candidates_conflict(const Candidate &a, const Candidate &b, ConflictKind *kind) {`
- L281: `static const char *conflict_text(ConflictKind kind) {`
- L291: `static void resolve(Report &report) {`
- L334: `void clear_registry(Registry *registry) {`
- L338: `bool add_rule(Registry *registry, const Rule &rule, char *err, size_t errlen) {`
- L397: `const Registry &production_registry() {`
- L465: `const char *family_name(Family family) {`
- L479: `const char *role_name(ArtifactRole role) {`
- L493: `const char *evidence_level_name(EvidenceLevel level) {`
- L504: `const char *confidence_name(Confidence confidence) {`
- L515: `const char *status_name(Status status) {`

### `src/recognition.h` (238 lines)
Includes: `stddef.h`, `stdint.h`, `artifact.h`
- L12: `namespace recognition {`
- L23: `enum Family : uint8_t {`
- L35: `enum ArtifactRole : uint8_t {`
- L47: `enum EvidenceLevel : uint8_t {`
- L55: `enum Confidence : uint8_t {`
- L64: `enum Status : uint8_t {`
- L75: `enum EvidenceKind : uint8_t {`
- L88: `enum ConflictKind : uint8_t {`
- L95: `enum WarningCode : uint8_t {`
- L106: `enum TextMatch : uint8_t {`
- L113: `struct Hints {`
- L119: `struct ComponentPredicate {`
- L130: `struct Rule {`
- L151: `struct Registry {`
- L156: `struct Candidate {`
- L166: `struct Evidence {`
- L174: `struct Conflict {`
- L181: `struct Warning {`
- L187: `struct RoleClaim {`
- L195: `struct Identity {`
- L203: `struct Report {`
- L219: `void clear_registry(Registry *registry);`
- L220: `bool add_rule(Registry *registry, const Rule &rule, char *err, size_t errlen);`
- L225: `const Registry &production_registry();`
- L232: `const char *family_name(Family family);`
- L233: `const char *role_name(ArtifactRole role);`
- L234: `const char *evidence_level_name(EvidenceLevel level);`
- L235: `const char *confidence_name(Confidence confidence);`
- L236: `const char *status_name(Status status);`

### `src/rescue_info.h` (10 lines)
Includes: `stdint.h`
- No matching top-level declarations (inspect source if needed)

### `src/rescue_ui.cpp` (22 lines)
Includes: `rescue_ui.h`
- L3: `namespace rescue_ui {`
- L5: `int map_soft_key(int key, const Actions &actions) {`
- L12: `const char *label_for_key(int key) {`

### `src/rescue_ui.h` (20 lines)
- L3: `namespace rescue_ui {`
- L11: `struct Actions {`
- L17: `int map_soft_key(int key, const Actions &actions);`
- L18: `const char *label_for_key(int key);`

### `src/sd.cpp` (47 lines)
Includes: `sdcard.h`, `SPI.h`
- L8: `static bool mount_card() {`
- L20: `bool sd_mount() {`
- L30: `bool sd_mount_read_only() {`
- L34: `SdReadOnlyMountStatus sd_mount_read_only_status() {`
- L42: `bool sd_ready() {`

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

### `src/sdcard.h` (24 lines)
Includes: `SD.h`
- L7: `enum SdReadOnlyMountStatus : uint8_t {`
- L14: `bool sd_mount();`
- L18: `bool sd_mount_read_only();`
- L20: `SdReadOnlyMountStatus sd_mount_read_only_status();`
- L22: `bool sd_ready();`
- L24: `uint32_t sd_mount_generation();`

### `src/search_ui.cpp` (40 lines)
Includes: `search_ui.h`, `string.h`
- L5: `namespace search_ui {`
- L7: `State initial_state(char *text, size_t capacity) {`
- L17: `Effect apply_key(State *state, int key, bool enter, bool backspace, bool escape, bool clear) {`

### `src/search_ui.h` (25 lines)
Includes: `stddef.h`, `stdint.h`
- L6: `namespace search_ui {`
- L8: `enum Effect : uint8_t {`
- L15: `struct State {`
- L21: `State initial_state(char *text, size_t capacity);`

### `src/system_time.cpp` (37 lines)
Includes: `system_time.h`
- L3: `namespace system_time {`
- L9: `bool utc_date_time(time_t value, backup_metadata::DateTime *date_time) {`
- L13: `struct tm utc = {};`
- L28: `backup_metadata::DateTime current_utc() {`

### `src/system_time.h` (19 lines)
Includes: `stdint.h`, `time.h`, `backup_metadata.h`
- L8: `namespace system_time {`
- L13: `bool valid(time_t value);`
- L14: `bool synchronization_required(time_t value);`
- L15: `bool utc_date_time(time_t value, backup_metadata::DateTime *date_time);`
- L16: `backup_metadata::DateTime current_utc();`
- L17: `bool sync_timed_out(uint32_t elapsed_ms);`

### `src/uboot_host.cpp` (1217 lines)
Includes: `uboot_host.h`, `uboot_host_legacy_ota.h`, `atomic`, `initializer_list`, `string.h`, `stdio.h`, `freertos/FreeRTOS.h`, `freertos/semphr.h`, `freertos/task.h`, `usb/usb_host.h`
- L20: `namespace host {`
- L52: `static int idf_vprintf(const char *fmt, va_list ap) {`
- L66: `static void drain_idf_log(Log log) {`
- L81: `static void port_state(char *out, size_t n) {`
- L91: `static void channel_state(char *out, size_t n) {`
- L104: `static void log_phy(Log log) {`
- L110: `static void lib_task(void *) {`
- L117: `static uint32_t advance_enumeration_generation() {`
- L128: `static void client_cb(const usb_host_client_event_msg_t *m, void *) {`
- L142: `static void client_task(void *) {`
- L150: `static bool enum_filter(const usb_device_desc_t *, uint8_t *bConfigurationValue) {`
- L158: `bool start() {`
- L197: `void suspend() {`
- L210: `static bool find_bulk(const usb_config_desc_t *cd) {`
- L237: `struct MidiEndpoints {`
- L247: `static bool find_midi(const usb_config_desc_t *cd, MidiEndpoints *midi) {`
- L259: `bool wait_device(uint32_t timeout_ms, uint16_t *vid, uint16_t *pid, Log log, char *err, size_t errlen) {`
- L316: `static size_t read_only_query(uint8_t command, uint8_t *out, size_t capacity);`
- L327: `static usb_transfer_status_t run_for(usb_transfer_t *t, uint8_t ep, int n, uint32_t timeout_ms) {`
- L345: `static usb_transfer_status_t run(usb_transfer_t *t, uint8_t ep, int n) {`
- L349: `static bool control(uint8_t type, uint8_t req, uint16_t value, uint16_t index) {`
- L371: `static void reset_toggle(uint8_t ep) {`
- L382: `static void clear_halt(uint8_t ep) {`
- L392: `static void reset_recovery() {`
- L399: `static bool is_csw(const uint8_t *b, uint32_t *t) {`
- L627: `static size_t pack7(const uint8_t *bytes, size_t n, uint8_t *out, size_t capacity) {`
- L651: `static size_t read_only_query(uint8_t command, uint8_t *out, size_t capacity) {`
- L664: `static bool parse_identity_frame(const uint8_t *bytes, size_t n, char *identity, size_t identity_len) {`
- L1032: `class LegacyOtaMidiLink final : public official_legacy_ota_transport::Link {`
- L1034: `void configure(LegacyOtaCancel cancel, void *cancel_context, LegacyOtaLog log) {`

### `src/uboot_host.h` (76 lines)
Includes: `stddef.h`, `stdint.h`, `ota_capability.h`
- L10: `namespace host {`
- L12: `enum Result { OK = 0, REFUSED = 1, FAILED = 2 };`
- L15: `enum MidiCapabilityStatus : uint8_t {`
- L25: `struct MidiCapabilityDiagnostic {`
- L31: `struct MidiIdentityEvidence {`
- L38: `bool start();`
- L42: `void suspend();`
- L47: `bool wait_device(uint32_t timeout_ms, uint16_t *vid, uint16_t *pid, Log log, char *err, size_t errlen);`
- L56: `bool connected();`

### `src/uboot_host_legacy_ota.h` (17 lines)
Includes: `stdint.h`, `official_legacy_ota_transport.h`
- L9: `namespace host {`
- L11: `using LegacyOtaCancel = bool (*)(void *context);`
- L12: `using LegacyOtaLog = void (*)(const char *fmt, ...);`

### `src/ui.cpp` (482 lines)
Includes: `ui.h`, `installation_log.h`, `diagnostic_log.h`, `algorithm`, `memory`, `stdarg.h`, `utility/Adafruit_TCA8418/Adafruit_TCA8418.h`, `utility/Keyboard/KeyboardReader/KeyboardReader.h`, `help_ui.h`, `home_ui.h`
- L28: `class AdvPolledKeyboardReader : public KeyboardReader {`
- L30: `void begin() override {`
- L36: `void update() override {`
- L84: `void _try_init() {`
- L107: `static void draw_console() {`
- L130: `void ulog(const char *fmt, ...) {`
- L154: `namespace ui {`
- L156: `void console(const char *title, uint16_t color) {`
- L163: `void status(const char *fmt, ...) {`
- L175: `void show_console() {`
- L183: `bool copy_log_text(char *output, size_t output_size) {`
- L217: `void init_keyboard() {`
- L229: `static int poll_key(bool navigation) {`
- L264: `void wait_released() {`
- L277: `bool any_key_cancel() {`
- L338: `void note(uint16_t color, const char *text) {`
- L348: `void progress(uint32_t done, uint32_t total) {`
- L365: `void spinner() {`
- L380: `int home_menu(int initial_sel) {`
- L424: `int firmware_source_menu(int initial_sel) {`
- L463: `void settings_screen() {`

### `src/ui.h` (65 lines)
Includes: `HWCDC.h`, `M5Cardputer.h`, `ui_keys.h`, `contextual_ui.h`
- L18: `void ulog(const char *fmt, ...);`
- L20: `namespace ui {`
- L26: `void init_keyboard();`
- L27: `bool g0_pressed();`
- L31: `int read_key();`
- L33: `int read_navigation_key();`
- L34: `void wait_released();`
- L35: `bool any_key_cancel();`
- L42: `void settings_screen();`
- L45: `void console(const char *title, uint16_t color);`
- L46: `void status(const char *fmt, ...);`
- L47: `void clear_log();`
- L50: `bool copy_log_text(char *output, size_t output_size);`
- L59: `void note(uint16_t color, const char *text);`
- L61: `void progress(uint32_t done, uint32_t total);`
- L63: `void spinner();`

### `src/ui_key_repeat.h` (45 lines)
Includes: `stdint.h`, `ui_keys.h`
- L6: `namespace ui_key {`
- L10: `constexpr bool repeatable(int key) {`
- L14: `class Repeat {`
- L24: `int poll(int held, bool edge, uint32_t now) {`

### `src/ui_keys.h` (23 lines)
- L3: `namespace ui_key {`
- L14: `constexpr int normalize_cardputer_arrow(bool fn, char character) {`

### `src/ui_presentation.cpp` (331 lines)
Includes: `ui_presentation.h`, `stdio.h`, `battery_monitor.h`, `battery_policy.h`, `battery_ui.h`, `branding_ui.h`, `inspector_fonts.h`, `firmware_category_ui.h`, `ui.h`
- L15: `namespace ui_present {`
- L35: `static void draw_icon(ListIcon icon, int x, int y, uint16_t color, uint16_t background) {`
- L106: `static void draw_battery(uint16_t background) {`
- L137: `static void draw_brand_emblem(uint16_t foreground, uint16_t background) {`
- L192: `void header(const char *title, const char *status, uint16_t status_color) {`
- L196: `void instrument_header(const char *title, const char *status, uint16_t status_color) {`
- L200: `void instrument_browser_header(const char *title, const char *status, bool compact) {`
- L204: `void branded_instrument_header() {`
- L222: `void service_header_battery(uint32_t now_ms) {`
- L229: `void footer(const char *hint) {`
- L234: `void card(int x, int y, int width, int height, bool selected) {`
- L275: `void instrument_body_line(int y, const char *value, uint16_t color) {`
- L280: `void action_bar(const contextual_ui::Actions &actions) {`
- L297: `void instrument_action_bar(const contextual_ui::Actions &actions) {`
- L315: `void instrument_input_bar(const char *left, const char *right) {`

### `src/ui_presentation.h` (90 lines)
Includes: `stdint.h`, `battery_ui.h`, `contextual_ui.h`, `ui_typography.h`
- L9: `namespace ui_present {`
- L11: `constexpr uint16_t rgb565(uint8_t red, uint8_t green, uint8_t blue) {`
- L37: `enum ListIcon : uint8_t {`
- L59: `constexpr int browser_title_width(int status_width) {`
- L72: `void header(const char *title, const char *status, uint16_t status_color);`
- L75: `void instrument_browser_header(const char *title, const char *status, bool compact);`
- L76: `void branded_instrument_header();`
- L77: `void service_header_battery(uint32_t now_ms);`
- L78: `void footer(const char *hint);`
- L79: `void card(int x, int y, int width, int height, bool selected);`
- L84: `void action_bar(const contextual_ui::Actions &actions);`
- L85: `void instrument_action_bar(const contextual_ui::Actions &actions);`
- L86: `void instrument_input_bar(const char *left, const char *right);`
- L87: `void instrument_body_line(int y, const char *value, uint16_t color = COLOR_PALE_ORANGE);`

### `src/ui_typography.cpp` (193 lines)
Includes: `ui_typography.h`, `string.h`
- L5: `namespace ui_type {`
- L7: `const Glyph *glyph(const Font &font, char character) {`
- L13: `int kerning(const Font &font, char left, char right) {`
- L31: `int text_width(const Font &font, const char *text, int letter_spacing) {`
- L47: `uint16_t blend_rgb565(uint16_t foreground, uint16_t background, uint8_t coverage) {`
- L63: `static bool contains(const Rect &rect, int16_t x, int16_t y) {`
- L163: `uint16_t wrapped_line_count(const Font &font, const char *text, int maximum_width, int letter_spacing) {`

### `src/ui_typography.h` (72 lines)
Includes: `stddef.h`, `stdint.h`
- L6: `namespace ui_type {`
- L8: `struct Glyph {`
- L17: `struct KernPair {`
- L23: `struct Font {`
- L34: `struct Rect {`
- L41: `using PixelWriter = void (*)(void *context, int16_t x, int16_t y, uint16_t color);`
- L43: `struct Surface {`
- L50: `const Glyph *glyph(const Font &font, char character);`
- L51: `int kerning(const Font &font, char left, char right);`
- L53: `uint16_t blend_rgb565(uint16_t foreground, uint16_t background, uint8_t coverage);`

### `src/usbkey.cpp` (420 lines)
Includes: `usbkey.h`, `Arduino.h`, `driver/gpio.h`, `driver/rmt_tx.h`, `esp_cpu.h`, `esp_rom_sys.h`, `esp_timer.h`, `hal/usb_serial_jtag_ll.h`, `soc/gpio_reg.h`, `soc/gpio_sig_map.h`
- L30: `namespace usbkey {`
- L56: `static inline void wait_until(uint32_t deadline) {`
- L67: `static BusSnapshot bus_snapshot() {`
- L81: `static void select_serial_phy() {`
- L90: `static void usb_phy_detach() {`
- L97: `void bus_init() {`
- L121: `void bus_float() {`
- L128: `static void bus_release() {`
- L133: `void restore_usb_serial() {`
- L140: `void init() {`
- L150: `static void key_packet() {`
- L177: `static bool probe_dm_high() {`
- L190: `static int gap_sense(bool *alive) {`
- L209: `static bool wait_dp_high(uint32_t timeout_ms) {`
- L220: `KeyResult send_key(KeyStats *s, uint32_t timeout_ms, bool (*poll)(const KeyStats *)) {`
- L278: `static bool pulses_start(bool pullup) {`
- L308: `static void pulses_stop() {`
- L321: `PulseResult calibrate(bool (*cancel)()) {`
- L355: `void pin_check(int *hi, int *lo) {`
- L371: `static void IRAM_ATTR on_falling_edge(void *) {`
- L378: `bool pulse_test(uint32_t *edges, double *period_us) {`

### `src/usbkey.h` (60 lines)
Includes: `stdint.h`
- L6: `namespace usbkey {`
- L9: `struct BusSnapshot {`
- L12: `struct BusAcquisition {`
- L16: `BusAcquisition last_bus_acquisition();`
- L17: `BusAcquisition last_pulse_test_acquisition();`
- L18: `int32_t last_pulse_test_error();`
- L20: `struct KeyStats {`
- L31: `enum KeyResult { ANSWER_ACK, ANSWER_DP, DP_HIGH_AT_START, TIMEOUT, CANCELLED };`
- L33: `struct PulseResult {`
- L39: `void init();`
- L41: `void bus_init();`
- L43: `void restore_usb_serial();`
- L45: `void bus_float();`
- L46: `bool dp();`
- L50: `KeyResult send_key(KeyStats *s, uint32_t timeout_ms, bool (*poll)(const KeyStats *));`
- L53: `PulseResult calibrate(bool (*cancel)());`
- L56: `void pin_check(int *hi, int *lo);`
- L58: `bool pulse_test(uint32_t *edges, double *period_us);`

### `src/usbkey_diagnostic.h` (7 lines)
- L3: `namespace engine {`
- L5: `void usbkey_diagnostic_begin();`
- L6: `bool usbkey_diagnostic_save(const char *outcome);`

### `src/wifi_ui.cpp` (72 lines)
Includes: `wifi_ui.h`, `stdio.h`, `string.h`, `ui_keys.h`
- L8: `namespace wifi_ui {`
- L12: `void normalize(ListState *state, int count) {`
- L29: `Input map_key(int key) {`
- L39: `bool move(ListState *state, int count, int delta) {`
- L49: `bool selection_visible(const ListState &state) {`
- L56: `bool has_below(const ListState &state, int count) {`
- L60: `void format_network_meta(int32_t rssi, bool open, char *output, size_t output_size) {`
- L65: `void mask_password(size_t length, char *output, size_t output_size) {`

### `src/wifi_ui.h` (36 lines)
Includes: `stddef.h`, `stdint.h`
- L6: `namespace wifi_ui {`
- L13: `enum Input : uint8_t {`
- L23: `struct ListState {`
- L28: `Input map_key(int key);`
- L29: `bool move(ListState *state, int count, int delta);`
- L30: `bool selection_visible(const ListState &state);`
- L31: `bool has_above(const ListState &state);`
- L32: `bool has_below(const ListState &state, int count);`
- L33: `void format_network_meta(int32_t rssi, bool open, char *output, size_t output_size);`
- L34: `void mask_password(size_t length, char *output, size_t output_size);`

### `src/writer.cpp` (201 lines)
Includes: `writer.h`, `stdio.h`, `string.h`, `jl.h`, `rescue_info.h`
- L11: `namespace writer {`
- L17: `const Image &image() {`
- L24: `static bool is_blank(const uint8_t *d) {`
- L30: `static bool source_crc(const Source &src, uint32_t lo, uint32_t hi, uint32_t *crc, char *err, size_t errlen) {`
- L40: `bool image_ok(const Image &img, char *err, size_t errlen) {`
- L52: `bool plan_source(const Source &src, Plan *p, Progress progress, char *err, size_t errlen) {`
- L77: `static bool do_run(const Source &src, uint32_t first, uint32_t count, char *err, size_t errlen) {`
- L96: `static bool check_written(const Source &src, uint32_t lo, uint32_t hi, char *err, size_t errlen) {`
- L109: `bool apply_source(const Source &src, const Plan &p, Log log, Progress progress, char *err, size_t errlen) {`
- L179: `static bool rescue_read_sector(void *ctx, uint32_t addr, uint8_t out[SECTOR], char *, size_t) {`
- L189: `static Source rescue_source(const Image &img) {`
- L193: `bool plan(const Image &img, Plan *p, Progress progress, char *err, size_t errlen) {`
- L197: `bool apply(const Image &img, const Plan &p, Log log, Progress progress, char *err, size_t errlen) {`

### `src/writer.h` (58 lines)
Includes: `stddef.h`, `stdint.h`
- L10: `namespace writer {`
- L20: `struct Image {`
- L28: `const Image &image();`
- L31: `bool image_ok(const Image &img, char *err, size_t errlen);`
- L33: `struct Source {`
- L42: `bool sector_is_writable(const Source &src, uint32_t address);`
- L43: `bool preserves_bootloader(const Source &src);`
- L45: `struct Plan {`
- L52: `bool plan_source(const Source &src, Plan *p, Progress progress, char *err, size_t errlen);`
- L53: `bool apply_source(const Source &src, const Plan &p, Log log, Progress progress, char *err, size_t errlen);`
- L55: `bool plan(const Image &img, Plan *p, Progress progress, char *err, size_t errlen);`
- L56: `bool apply(const Image &img, const Plan &p, Log log, Progress progress, char *err, size_t errlen);`

### `src/writer_policy.cpp` (13 lines)
Includes: `writer.h`
- L3: `namespace writer {`
- L5: `bool sector_is_writable(const Source &src, uint32_t address) {`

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
