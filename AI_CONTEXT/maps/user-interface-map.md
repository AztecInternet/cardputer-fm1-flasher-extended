# User Interface Map

Navigation index only; source files are authoritative.

### `src/advanced.cpp` (1041 lines)
Includes: `advanced.h`, `advanced_ui.h`, `backup_recovery_ui.h`, `battery_monitor.h`, `battery_protection.h`, `connected_device_ui.h`, `connected_session.h`, `engine.h`, `usbkey_diagnostic.h`, `development_build.h`
- L29: `namespace advanced {`
- L35: `static void draw_adv_menu(const advanced_ui::State &state) {`
- L66: `static bool key_poll(const usbkey::KeyStats *) {`
- L80: `static bool enter_download_mode() {`
- L108: `static void run_handoff() {`
- L118: `static void backup_progress(engine::BackupStage stage, uint32_t done, uint32_t total) {`
- L126: `static void compare_progress(uint32_t done, uint32_t total) {`
- L130: `static void write_progress(uint32_t done, uint32_t total) {`
- L144: `static bool service_connected_keepalive(uint32_t *last_ping) {`
- L151: `static int connected_label_width(uint8_t item, bool fm1_allowed) {`
- L373: `static bool show_operation_help(connected_device_ui::Operation operation) {`
- L380: `static bool show_detail_snapshot(const connected_device_ui::DetailSnapshot &snapshot) {`
- L458: `static bool acknowledge_rescue_backup(const char *path) {`
- L465: `enum RescueResult : uint8_t {`
- L750: `static bool prepare_midi_connection() {`
- L765: `static void run_connected_session(connected_session::Method method) {`
- L821: `static void run_midi_identity() {`
- L879: `static void run_pin_test() {`
- L891: `static bool save_pulse_diagnostic(bool measured, uint32_t edges, double period) {`
- L915: `static void run_pulse_test() {`
- L938: `static void run_console_logs() {`
- L969: `static void end_session() {`
- L977: `void run() {`

### `src/advanced.h` (7 lines)
- L4: `namespace advanced {`
- L6: `void run();`

### `src/advanced_ui.cpp` (214 lines)
Includes: `advanced_ui.h`, `ui_keys.h`
- L5: `namespace advanced_ui {`
- L83: `static Action action_for(Menu menu, uint8_t item) {`
- L90: `static void normalize(State *state) {`
- L102: `static Action shortcut_action(Input input) {`
- L116: `State initial_state(int selection) {`
- L123: `Input map_key(int key) {`
- L143: `Effect transition(State *state, Input input, uint8_t *action) {`
- L186: `bool selection_visible(const State &state) {`
- L194: `uint8_t item_count(Menu menu) {`
- L200: `const char *label(Menu menu, uint8_t item) {`
- L207: `const help_ui::HelpTopic &help_topic(Menu menu, uint8_t item) {`

### `src/advanced_ui.h` (78 lines)
Includes: `stdint.h`, `help_ui.h`
- L7: `namespace advanced_ui {`
- L17: `enum Menu : uint8_t {`
- L22: `enum Action : uint8_t {`
- L36: `enum Input : uint8_t {`
- L53: `enum Effect : uint8_t {`
- L61: `struct State {`
- L68: `Input map_key(int key);`
- L69: `Effect transition(State *state, Input input, uint8_t *action = nullptr);`
- L70: `bool selection_visible(const State &state);`
- L71: `bool has_above(const State &state);`
- L72: `bool has_below(const State &state);`
- L73: `uint8_t item_count(Menu menu);`
- L74: `const char *title(Menu menu);`
- L75: `const char *label(Menu menu, uint8_t item);`
- L76: `const help_ui::HelpTopic &help_topic(Menu menu, uint8_t item);`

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

### `src/branding_ui.h` (21 lines)
Includes: `stdint.h`
- L5: `namespace branding_ui {`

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

### `src/fm1_installation_ui.cpp` (863 lines)
Includes: `fm1_installation_ui.h`, `Arduino.h`, `esp_system.h`, `freertos/FreeRTOS.h`, `freertos/task.h`, `stdarg.h`, `stdio.h`, `string.h`, `battery_monitor.h`, `battery_protection.h`
- L31: `namespace fm1_installation_ui {`
- L41: `struct PreparationDiagnostics {`
- L47: `const char *preparation_stage_name(fm1_fwsc_package::Stage stage) {`
- L58: `void draw_preparation(fm1_fwsc_package::Stage stage) {`
- L74: `const char *reset_reason_name(esp_reset_reason_t reason) {`
- L86: `bool preparation_cancel(void *) {`
- L91: `void preparation_yield(void *) {`
- L116: `void wait_back() {`
- L121: `bool select_fwsc(sdreadonly::CatalogEntry *selected) {`
- L246: `struct DetailLines {`
- L251: `void add_detail(DetailLines *details, const char *format, ...) {`
- L260: `void show_details(const char *title, const DetailLines &details) {`
- L301: `DetailLines package_details(const fm1_ota_preflight::PackageReport &package) {`
- L331: `fm1_ota_preflight::CapabilityStatus capability_status(host::MidiCapabilityStatus status) {`
- L342: `fm1_ota_preflight::TargetReport identify_target() {`
- L419: `struct ProgressUi {`
- L428: `void draw_progress_bar(const installation_ui::ProgressPresentation &view, uint8_t phase) {`
- L451: `void draw_elapsed(const ProgressUi *state, uint32_t now_ms) {`
- L462: `void draw_progress_screen(ProgressUi *state) {`
- L495: `void installation_progress(void *context, official_legacy_ota::Stage stage, uint8_t percent) {`
- L554: `bool installation_cancel(void *context) {`
- L583: `void draw_result_icon(installation_ui::ResultKind kind) {`
- L651: `void draw_validation_failed(const fm1_ota_preflight::PackageReport &package) {`
- L816: `void run() {`
- L822: `void run_from_home() {`
- L828: `void run_path(const char *path) {`
- L832: `void run_path(const char *path, Source source) {`

### `src/fm1_installation_ui.h` (19 lines)
- L3: `namespace fm1_installation_ui {`
- L5: `enum Source {`
- L11: `void run();`
- L12: `void run_from_home();`
- L16: `void run_path(const char *path);`
- L17: `void run_path(const char *path, Source source);`

### `src/help_ui.cpp` (224 lines)
Includes: `help_ui.h`, `string.h`, `ui_keys.h`, `inspector_fonts.h`, `ui.h`, `ui_presentation.h`
- L7: `namespace help_ui {`
- L35: `static bool append_line(WrappedText *output, const char *text, size_t length) {`
- L89: `Input map_key(int key) {`
- L97: `Effect transition(State *state, Input input, uint8_t line_count) {`
- L113: `bool wrap_text(const ui_type::Font &font, const char *text, int maximum_width, WrappedText *output) {`
- L152: `bool has_below(const State &state, uint8_t line_count) {`
- L164: `namespace help_ui {`
- L173: `static void draw(const HelpTopic &topic, const WrappedText &wrapped, const State &state) {`
- L199: `void run(const HelpTopic &topic) {`

### `src/help_ui.h` (58 lines)
Includes: `stddef.h`, `stdint.h`, `ui_typography.h`
- L8: `namespace help_ui {`
- L16: `struct HelpTopic {`
- L21: `struct WrappedText {`
- L26: `enum Input : uint8_t {`
- L33: `enum Effect : uint8_t {`
- L39: `struct State {`
- L43: `const HelpTopic &topic_for_home(uint8_t home_item);`
- L44: `Input map_key(int key);`
- L45: `Effect transition(State *state, Input input, uint8_t line_count);`
- L46: `bool wrap_text(const ui_type::Font &font, const char *text, int maximum_width, WrappedText *output);`
- L47: `bool has_above(const State &state);`
- L48: `bool has_below(const State &state, uint8_t line_count);`
- L54: `void run(const HelpTopic &topic);`
- L55: `void run(uint8_t home_item);`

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

### `src/hub.cpp` (1168 lines)
Includes: `hub.h`, `HTTPClient.h`, `M5Cardputer.h`, `Preferences.h`, `WiFi.h`, `WiFiClientSecure.h`, `ctype.h`, `mbedtls/sha256.h`, `stdio.h`, `stdlib.h`
- L24: `namespace hub {`
- L34: `enum ChipCompat : uint8_t { CHIP_OLD = 0, CHIP_NEW = 1, CHIP_ANY = 2 };`
- L36: `struct __attribute__((packed)) HubEntry {`
- L49: `struct IndexHeader {`
- L54: `enum CatId : uint8_t {`
- L76: `static void free_ram_buf() {`
- L84: `static bool ensure_ram_buf() {`
- L91: `static void wifi_off() {`
- L96: `static int read_ascii_key(bool *is_enter = nullptr, bool *is_bs = nullptr, bool *is_esc = nullptr) {`
- L127: `static bool prompt_text(const char *title, const char *subtitle, char *out, size_t maxlen, bool mask) {`
- L172: `static bool load_wifi_creds(char *ssid, size_t slen, char *pass, size_t plen) {`
- L198: `static void save_wifi_creds(const char *ssid, const char *pass) {`
- L214: `static bool connect_wifi_with(const char *ssid, const char *pass, bool *want_scan = nullptr) {`
- L258: `static bool wifi_setup_ui() {`
- L400: `static bool ensure_wifi() {`
- L412: `static bool parse_json_str(const char *line, const char *key, char *out, size_t maxlen) {`
- L442: `static bool parse_json_u32(const char *line, const char *key, uint32_t *out) {`
- L453: `static CatId kind_to_cat(const char *kind) {`
- L461: `static bool fetch_catalog() {`
- L652: `static bool ci_contains(const char *hay, const char *needle) {`
- L663: `static bool entry_matches(const HubEntry &e, CatId cat) {`
- L673: `static void rebuild_view(CatId cat) {`
- L714: `static bool read_entry(int raw_idx, HubEntry *out) {`
- L728: `static void draw_category_menu(int sel) {`
- L748: `static void draw_fw_browser(CatId cat, const hub_ui::ListState &state) {`
- L802: `static bool download_firmware(const HubEntry &e, char *dst_path, size_t dst_len) {`
- L937: `static void show_detail(const HubEntry &e) {`
- L1053: `static void browse_category(CatId cat) {`
- L1106: `void run() {`

### `src/hub.h` (12 lines)
- L8: `namespace hub {`
- L10: `void run();`

### `src/hub_ui.cpp` (260 lines)
Includes: `hub_ui.h`, `stdio.h`, `string.h`, `ui_keys.h`
- L8: `namespace hub_ui {`
- L49: `static bool equals_ignore_case(const char *left, const char *right) {`
- L61: `static void normalize(ListState *state, int count, uint8_t visible_rows) {`
- L79: `Input map_key(Context context, int key) {`
- L109: `bool move_list(ListState *state, int count, int delta, uint8_t visible_rows) {`
- L119: `bool selection_visible(const ListState &state, uint8_t visible_rows) {`
- L125: `bool has_below(const ListState &state, int count, uint8_t visible_rows) {`
- L131: `const char *category_subtitle(uint8_t category) {`
- L135: `const char *human_kind(const char *kind) {`
- L147: `void format_size(uint32_t bytes, char *output, size_t output_size) {`
- L162: `void format_metadata(const char *kind, uint32_t bytes, uint16_t stars, char *output, size_t output_size) {`
- L174: `bool next_wrapped_line(const ui_type::Font &font, const char *text, int maximum_width, TextLine *line) {`
- L215: `uint16_t wrapped_line_count(const ui_type::Font &font, const char *text, int maximum_width) {`
- L246: `uint16_t maximum_scroll(uint16_t line_count, uint8_t visible_lines) {`
- L250: `const help_ui::HelpTopic &help_topic(Context context) {`
- L255: `const contextual_ui::Actions &actions(Context context) {`

### `src/hub_ui.h` (80 lines)
Includes: `stddef.h`, `stdint.h`, `contextual_ui.h`, `help_ui.h`, `ui_typography.h`
- L10: `namespace hub_ui {`
- L27: `enum Context : uint8_t {`
- L33: `enum Input : uint8_t {`
- L48: `struct ListState {`
- L53: `struct TextLine {`
- L59: `Input map_key(Context context, int key);`
- L60: `bool move_list(ListState *state, int count, int delta, uint8_t visible_rows = BROWSER_VISIBLE_ROWS);`
- L61: `bool selection_visible(const ListState &state, uint8_t visible_rows = BROWSER_VISIBLE_ROWS);`
- L62: `bool has_above(const ListState &state);`
- L63: `bool has_below(const ListState &state, int count, uint8_t visible_rows = BROWSER_VISIBLE_ROWS);`
- L65: `const char *category_name(uint8_t category);`
- L66: `const char *category_subtitle(uint8_t category);`
- L67: `const char *human_kind(const char *kind);`
- L68: `void format_size(uint32_t bytes, char *output, size_t output_size);`
- L69: `void format_metadata(const char *kind, uint32_t bytes, uint16_t stars, char *output, size_t output_size);`
- L71: `bool next_wrapped_line(const ui_type::Font &font, const char *text, int maximum_width, TextLine *line);`
- L72: `uint16_t wrapped_line_count(const ui_type::Font &font, const char *text, int maximum_width);`
- L75: `uint16_t maximum_scroll(uint16_t line_count, uint8_t visible_lines = DETAIL_VISIBLE_LINES);`
- L77: `const help_ui::HelpTopic &help_topic(Context context);`
- L78: `const contextual_ui::Actions &actions(Context context);`

### `src/inspector_fonts.cpp` (1203 lines)
Includes: `inspector_fonts.h`
- L6: `namespace inspector_fonts {`

### `src/inspector_fonts.h` (11 lines)
Includes: `ui_typography.h`
- L5: `namespace inspector_fonts {`

### `src/inspector_ui.cpp` (1105 lines)
Includes: `inspector_ui.h`, `stdio.h`, `string.h`, `hub_ui.h`, `ui_keys.h`, `ui.h`, `inspector_fonts.h`, `sd_readonly.h`, `sdcard.h`, `ui_typography.h`
- L9: `namespace inspector_ui {`
- L22: `static void normalize_browser(BrowserState *state, const sdreadonly::FirmwareCatalog &catalog) {`
- L35: `static bool live_is_findings(LiveView view) {`
- L39: `static void normalize_live(LiveState *state, const inspection_presenter::Model *model) {`
- L131: `Input map_key(int key) {`
- L147: `uint16_t browser_item_count(const BrowserState &state, const sdreadonly::FirmwareCatalog &catalog) {`
- L203: `void browser_restore_selection(BrowserState *state, const sdreadonly::FirmwareCatalog &catalog, const char *path) {`
- L216: `uint8_t catalog_issue_line_count(const sdreadonly::CatalogReport &report) {`
- L229: `const char *browser_category_name(BrowserCategory category) {`
- L235: `const char *extension_hint_name(sdreadonly::ExtensionHint extension) {`
- L244: `const char *source_directory_name(uint8_t root_index) {`
- L248: `void format_file_size(uint32_t bytes, char *output, size_t output_size) {`
- L269: `const char *file_metadata_status_name(FileMetadataStatus status) {`
- L279: `void live_inspection_finished(LiveState *state, const inspection::Result &result) {`
- L483: `uint8_t live_selected_row(const LiveState &state) {`
- L488: `uint8_t live_first_visible_row(const LiveState &state) {`
- L525: `namespace inspector_ui {`
- L559: `enum BrowseLoadStatus : uint8_t {`
- L592: `static void begin_screen(const char *title, const char *indicator) {`
- L602: `static void end_screen(const char *footer) {`
- L608: `static void draw_row(int row, bool selected, const char *label, const char *value, uint16_t value_color = COLOR_PRIMARY) {`
- L622: `static const char *issue_line(const sdreadonly::CatalogReport &report, uint8_t wanted) {`
- L650: `static void draw_browser_status(BrowseLoadStatus status) {`
- L661: `static void draw_browser(const BrowserState &state) {`
- L686: `static uint16_t presenter_color(inspection_presenter::Emphasis emphasis) {`
- L696: `static bool component_access_ok(inspection_presenter::ComponentAccessStatus status) {`
- L721: `static void draw_file_metadata(const FileMetadata &metadata) {`
- L733: `static void draw_inspection_running() {`
- L744: `static void draw_live_results(const LiveState &state) {`
- L771: `static bool selected_expanded_row(const LiveState &state, inspection_presenter::Row *out) {`

### `src/inspector_ui.h` (143 lines)
Includes: `stddef.h`, `stdint.h`, `inspection_presenter.h`, `sd_firmware_browser_ui.h`, `sd_readonly_core.h`, `ui_typography.h`
- L16: `namespace inspector_ui {`
- L21: `enum Input : uint8_t {`
- L33: `enum BrowserCategory : uint8_t {`
- L40: `enum BrowserEffect : uint8_t {`
- L49: `struct BrowserState {`
- L55: `enum FileMetadataStatus : uint8_t {`
- L61: `struct FileMetadata {`
- L72: `enum LiveView : uint8_t {`
- L85: `enum LiveEffect : uint8_t {`
- L93: `struct LiveState {`
- L106: `Input map_key(int key);`
- L107: `uint16_t browser_item_count(const BrowserState &state, const sdreadonly::FirmwareCatalog &catalog);`
- L112: `void browser_restore_selection(BrowserState *state, const sdreadonly::FirmwareCatalog &catalog, const char *path);`
- L113: `uint8_t catalog_issue_line_count(const sdreadonly::CatalogReport &report);`
- L114: `const char *browser_category_name(BrowserCategory category);`
- L115: `const char *extension_hint_name(sdreadonly::ExtensionHint extension);`
- L116: `const char *source_directory_name(uint8_t root_index);`
- L117: `void format_file_size(uint32_t bytes, char *output, size_t output_size);`
- L120: `const char *file_metadata_status_name(FileMetadataStatus status);`
- L121: `LiveState initial_live_state();`
- L122: `void live_inspection_finished(LiveState *state, const inspection::Result &result);`
- L125: `uint8_t live_selected_row(const LiveState &state);`
- L126: `uint8_t live_first_visible_row(const LiveState &state);`
- L140: `void run();`

### `src/installation_log_ui.cpp` (268 lines)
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

### `src/installation_ui.cpp` (265 lines)
Includes: `installation_ui.h`, `stdio.h`
- L5: `namespace installation_ui {`
- L7: `contextual_ui::Actions confirmation_actions(bool ready) {`
- L15: `ConfirmationEffect confirmation_effect(int key, bool ready, bool armed) {`
- L30: `bool measured_stage(official_legacy_ota::Stage stage) {`
- L35: `bool interval_elapsed(uint32_t now_ms, uint32_t then_ms, uint32_t interval_ms) {`
- L125: `ProgressRefresh service_progress(ProgressState *state, uint32_t now_ms) {`
- L231: `int measured_progress_width(uint8_t percent) {`
- L236: `int indeterminate_progress_x(uint8_t phase) {`
- L243: `int scanner_progress_x(uint8_t phase) {`
- L251: `uint32_t elapsed_installation_ms(const ProgressState &state, uint32_t now_ms) {`
- L255: `void format_elapsed(uint32_t elapsed_ms, char *out, size_t capacity) {`

### `src/installation_ui.h` (104 lines)
Includes: `stddef.h`, `stdint.h`, `contextual_ui.h`, `official_legacy_ota.h`, `official_legacy_ota_transport.h`
- L10: `namespace installation_ui {`
- L25: `enum ProgressMode : uint8_t {`
- L31: `struct ProgressPresentation {`
- L40: `enum ProgressRefresh : uint8_t {`
- L48: `struct ProgressState {`
- L60: `enum ResultKind : uint8_t {`
- L66: `struct ResultPresentation {`
- L73: `enum ConfirmationEffect : uint8_t {`
- L81: `contextual_ui::Actions confirmation_actions(bool ready);`
- L82: `contextual_ui::Actions critical_actions();`
- L83: `contextual_ui::Actions result_actions();`
- L84: `ConfirmationEffect confirmation_effect(int key, bool ready, bool armed);`
- L92: `ProgressRefresh service_progress(ProgressState *state, uint32_t now_ms);`
- L98: `int measured_progress_width(uint8_t percent);`
- L99: `int indeterminate_progress_x(uint8_t phase);`
- L100: `int scanner_progress_x(uint8_t phase);`
- L101: `uint32_t elapsed_installation_ms(const ProgressState &state, uint32_t now_ms);`
- L102: `void format_elapsed(uint32_t elapsed_ms, char *out, size_t capacity);`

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

### `src/search_ui.cpp` (34 lines)
Includes: `search_ui.h`, `string.h`
- L5: `namespace search_ui {`
- L7: `State initial_state(char *text, size_t capacity) {`
- L17: `Effect apply_key(State *state, int key, bool enter, bool backspace, bool escape) {`

### `src/search_ui.h` (24 lines)
Includes: `stddef.h`, `stdint.h`
- L6: `namespace search_ui {`
- L8: `enum Effect : uint8_t {`
- L15: `struct State {`
- L21: `State initial_state(char *text, size_t capacity);`
- L22: `Effect apply_key(State *state, int key, bool enter, bool backspace, bool escape);`

### `src/ui.cpp` (463 lines)
Includes: `ui.h`, `algorithm`, `memory`, `stdarg.h`, `utility/Adafruit_TCA8418/Adafruit_TCA8418.h`, `utility/Keyboard/KeyboardReader/KeyboardReader.h`, `help_ui.h`, `home_ui.h`, `firmware_source_ui.h`, `inspector_fonts.h`
- L25: `class AdvPolledKeyboardReader : public KeyboardReader {`
- L27: `void begin() override {`
- L33: `void update() override {`
- L81: `void _try_init() {`
- L104: `static void draw_console() {`
- L127: `void ulog(const char *fmt, ...) {`
- L151: `namespace ui {`
- L153: `void console(const char *title, uint16_t color) {`
- L160: `void status(const char *fmt, ...) {`
- L170: `void show_console() {`
- L178: `bool copy_log_text(char *output, size_t output_size) {`
- L212: `void init_keyboard() {`
- L222: `int read_key() {`
- L247: `void wait_released() {`
- L259: `bool any_key_cancel() {`
- L319: `void note(uint16_t color, const char *text) {`
- L329: `void progress(uint32_t done, uint32_t total) {`
- L346: `void spinner() {`
- L361: `int home_menu(int initial_sel) {`
- L405: `int firmware_source_menu(int initial_sel) {`
- L444: `void settings_screen() {`

### `src/ui.h` (62 lines)
Includes: `HWCDC.h`, `M5Cardputer.h`, `ui_keys.h`, `contextual_ui.h`
- L18: `void ulog(const char *fmt, ...);`
- L20: `namespace ui {`
- L26: `void init_keyboard();`
- L27: `bool g0_pressed();`
- L31: `int read_key();`
- L32: `void wait_released();`
- L33: `bool any_key_cancel();`
- L40: `void settings_screen();`
- L43: `void console(const char *title, uint16_t color);`
- L44: `void status(const char *fmt, ...);`
- L45: `void clear_log();`
- L47: `bool copy_log_text(char *output, size_t output_size);`
- L56: `void note(uint16_t color, const char *text);`
- L58: `void progress(uint32_t done, uint32_t total);`
- L60: `void spinner();`

### `src/ui_keys.h` (23 lines)
- L3: `namespace ui_key {`
- L14: `constexpr int normalize_cardputer_arrow(bool fn, char character) {`

### `src/ui_presentation.cpp` (299 lines)
Includes: `ui_presentation.h`, `stdio.h`, `battery_monitor.h`, `battery_policy.h`, `battery_ui.h`, `branding_ui.h`, `development_build.h`, `inspector_fonts.h`, `ui.h`
- L15: `namespace ui_present {`
- L35: `static void draw_icon(ListIcon icon, int x, int y, uint16_t color) {`
- L82: `static void draw_battery(uint16_t background) {`
- L113: `static void draw_brand_emblem(uint16_t foreground, uint16_t background) {`
- L165: `void header(const char *title, const char *status, uint16_t status_color) {`
- L169: `void instrument_header(const char *title, const char *status) {`
- L173: `void branded_instrument_header() {`
- L191: `void service_header_battery(uint32_t now_ms) {`
- L198: `void footer(const char *hint) {`
- L203: `void card(int x, int y, int width, int height, bool selected) {`
- L243: `void instrument_body_line(int y, const char *value, uint16_t color) {`
- L248: `void action_bar(const contextual_ui::Actions &actions) {`
- L265: `void instrument_action_bar(const contextual_ui::Actions &actions) {`
- L283: `void instrument_input_bar(const char *left, const char *right) {`

### `src/ui_presentation.h` (72 lines)
Includes: `stdint.h`, `contextual_ui.h`, `ui_typography.h`
- L8: `namespace ui_present {`
- L10: `constexpr uint16_t rgb565(uint8_t red, uint8_t green, uint8_t blue) {`
- L36: `enum ListIcon : uint8_t {`
- L56: `void header(const char *title, const char *status, uint16_t status_color);`
- L57: `void instrument_header(const char *title, const char *status = nullptr);`
- L58: `void branded_instrument_header();`
- L59: `void service_header_battery(uint32_t now_ms);`
- L60: `void footer(const char *hint);`
- L61: `void card(int x, int y, int width, int height, bool selected);`
- L66: `void action_bar(const contextual_ui::Actions &actions);`
- L67: `void instrument_action_bar(const contextual_ui::Actions &actions);`
- L68: `void instrument_input_bar(const char *left, const char *right);`
- L69: `void instrument_body_line(int y, const char *value, uint16_t color = COLOR_PALE_ORANGE);`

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

### `tests/advanced_ui_test.cpp` (317 lines)
Includes: `advanced_ui.h`, `contextual_ui.h`, `help_ui.h`, `home_ui.h`, `inspector_fonts.h`, `ui_keys.h`, `ui_typography.h`, `stdio.h`, `string.h`, `type_traits`
- L28: `struct has_execute : std::false_type {};`
- L30: `struct has_execute<T, std::void_t<decltype(&T::execute)>> : std::true_type {};`
- L35: `bool entries_and_order() {`
- L56: `bool initial_selection_and_bounds() {`
- L72: `bool navigation_and_scrolling() {`
- L100: `bool input_mapping_and_left_right_noop() {`
- L120: `bool selection_and_action_mapping() {`
- L150: `bool retained_shortcuts() {`
- L151: `struct Shortcut { int key; uint8_t action; };`
- L173: `bool help_and_inspector_shortcut_change() {`
- L187: `bool help_topics() {`
- L228: `bool help_close_and_state_restoration() {`
- L241: `bool exit_and_no_accidental_dispatch() {`
- L259: `bool measured_text_fit() {`
- L281: `bool home_help_regression() {`
- L290: `void run_test(const char *name, bool (*test)()) {`
- L302: `int main() {`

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

### `tests/home_ui_test.cpp` (275 lines)
Includes: `contextual_ui.h`, `battery_ui.h`, `branding_ui.h`, `development_build.h`, `firmware_source_ui.h`, `home_ui.h`, `inspector_fonts.h`, `sd_firmware_browser_ui.h`, `ui_keys.h`, `ui_presentation.h`
- L24: `bool visual_constants_fit_screen() {`
- L51: `bool action_labels_fit_without_shrinking() {`
- L75: `bool branded_header_geometry_and_title_fit() {`
- L102: `bool centralized_key_mapping() {`
- L118: `bool home_navigation_and_actions() {`
- L141: `bool firmware_source_navigation_and_dispatch() {`
- L159: `bool sd_browser_scrolls_and_dispatches() {`
- L186: `bool medium_typography_and_wrapping() {`
- L219: `bool file_details_navigation_is_read_only() {`
- L243: `bool navigation_never_dispatches() {`
- L255: `void run_test(const char *name, bool (*test)()) {`
- L262: `int main() {`

### `tests/hub_ui_test.cpp` (258 lines)
Includes: `advanced_ui.h`, `help_ui.h`, `home_ui.h`, `hub_ui.h`, `inspector_fonts.h`, `search_ui.h`, `ui_keys.h`, `ui_typography.h`, `stdio.h`, `string.h`
- L29: `struct has_execute : std::false_type {};`
- L31: `struct has_execute<T, std::void_t<decltype(&T::execute)>> : std::true_type {};`
- L36: `bool category_order_and_labels() {`
- L53: `bool context_local_key_mapping() {`
- L79: `bool firmware_list_navigation_and_preservation() {`
- L105: `bool metadata_and_file_sizes() {`
- L129: `bool measured_description_wrapping() {`
- L143: `bool long_description_has_no_ui_line_cap() {`
- L161: `bool help_topics_and_action_isolation() {`
- L179: `bool shared_help_regressions() {`
- L199: `bool contextual_actions_fit() {`
- L219: `bool numeric_search_input_is_not_a_soft_key() {`
- L233: `void run_test(const char *name, bool (*test)()) {`
- L245: `int main() {`

### `tests/inspector_ui_test.cpp` (1294 lines)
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
- L137: `bool browser_empty_and_issue_reports() {`
- L175: `bool browser_restore_selection_after_rescan() {`
- L196: `bool shared_catalog_views_filter_and_dispatch() {`
- L216: `bool metadata_presentation() {`
- L249: `inspection_presenter::Model make_live_model(inspection::Result *result) {`
- L270: `void open_live_parts(inspector_ui::LiveState *state, const inspection_presenter::Model &model) {`
- L299: `bool live_workflow_lifecycle() {`
- L322: `bool live_results_navigation_and_detail() {`
- L364: `bool live_failure_cancel_and_repeat_reset() {`
- L394: `bool live_component_browser_entry_and_unavailable() {`
- L432: `bool live_component_list_navigation_and_scrolling() {`
- L481: `bool live_component_detail_navigation_and_restore() {`
- L577: `bool live_component_fields_expand_and_restore() {`
- L655: `bool live_component_field_wrapping_and_scroll_bounds() {`
- L709: `bool live_component_field_invalid_state_fails_closed() {`
- L775: `bool live_component_reset_and_invalid_recovery() {`
- L843: `bool live_component_replacement_lifecycle_matrix() {`
- L852: `struct Replacement {`

### `tests/installation_ui_test.cpp` (216 lines)
Includes: `installation_ui.h`, `stdio.h`, `string.h`, `initializer_list`, `help_ui.h`, `inspector_fonts.h`
- L15: `bool confirmation_actions_and_transition_guard() {`
- L34: `bool measured_and_indeterminate_progress_mapping() {`
- L55: `bool inactivity_is_detected_without_progress_callbacks() {`
- L79: `bool writing_timer_and_scanner_are_serviced_periodically() {`
- L113: `bool measured_progress_resumes_and_stage_transitions_win() {`
- L154: `bool result_distinctions_are_evidence_based() {`
- L182: `bool geometry_typography_and_wrapping_fit() {`
- L199: `void run(const char *name, bool (*test)()) {`
- L206: `int main() {`

### `tests/rescue_ui_test.cpp` (123 lines)
Includes: `contextual_ui.h`, `help_ui.h`, `inspector_fonts.h`, `rescue_ui.h`, `ui_typography.h`, `stdio.h`, `string.h`
- L23: `bool soft_keys_only_dispatch_available_actions() {`
- L37: `bool legacy_confirmation_keys_are_preserved() {`
- L46: `bool action_labels_fit() {`
- L60: `bool rescue_body_geometry_preserves_safety_text() {`
- L104: `void run_test(const char *name, bool (*test)()) {`
- L116: `int main() {`
