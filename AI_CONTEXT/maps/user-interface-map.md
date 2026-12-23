# User Interface Map

Navigation index only; source files are authoritative.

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

### `src/firmware_category_ui.h` (61 lines)
Includes: `stdint.h`, `strings.h`, `ui_presentation.h`, `firmware_category_masks.h`
- L9: `namespace firmware_category_ui {`
- L13: `inline ui_present::ListIcon kind_icon(const char *kind) {`
- L25: `inline ui_present::ListIcon row_icon(ui_present::ListIcon category, bool favourite) {`
- L30: `inline ui_present::ListIcon tile_icon(uint8_t category) {`
- L39: `inline const uint8_t *icon_mask(ui_present::ListIcon icon) {`
- L55: `inline uint8_t icon_coverage(const uint8_t *mask, uint8_t row, uint8_t col) {`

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

### `tests/rescue_ui_test.cpp` (123 lines)
Includes: `contextual_ui.h`, `help_ui.h`, `inspector_fonts.h`, `rescue_ui.h`, `ui_typography.h`, `stdio.h`, `string.h`
- L23: `bool soft_keys_only_dispatch_available_actions() {`
- L37: `bool legacy_confirmation_keys_are_preserved() {`
- L46: `bool action_labels_fit() {`
- L60: `bool rescue_body_geometry_preserves_safety_text() {`
- L104: `void run_test(const char *name, bool (*test)()) {`
- L116: `int main() {`

### `tests/ui_key_repeat_test.cpp` (109 lines)
Includes: `ui_key_repeat.h`, `contextual_ui.h`, `hub_ui.h`, `wifi_ui.h`, `stdio.h`, `initializer_list`
- L12: `bool tap_and_hold() {`
- L29: `bool reset_and_change_direction() {`
- L44: `bool single_press_actions() {`
- L56: `bool slow_frames_and_rollover() {`
- L70: `bool navigation_only_mapping() {`
- L93: `int main() {`
- L94: `struct Test { const char *name; bool (*run)(); };`
