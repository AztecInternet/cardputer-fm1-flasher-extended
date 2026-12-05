# User Interface Map

Navigation index only; source files are authoritative.

### `src/advanced.cpp` (472 lines)
Includes: `advanced.h`, `advanced_ui.h`, `engine.h`, `flasher.h`, `fm1_installation_ui.h`, `help_ui.h`, `hub.h`, `inspector_fonts.h`, `inspector_ui.h`, `modes.h`
- L22: `namespace advanced {`
- L26: `static void draw_adv_menu(const advanced_ui::State &state) {`
- L55: `static bool key_poll(const usbkey::KeyStats *s) {`
- L71: `static bool enter_download_mode() {`
- L100: `static void run_handoff() {`
- L110: `static int choose(const char *keys) {`
- L124: `static void read_progress(uint32_t done, uint32_t total) {`
- L127: `static void compare_progress(uint32_t done, uint32_t total) {`
- L130: `static void write_progress(uint32_t done, uint32_t total) {`
- L140: `static void rescue(const jl::Info &info) {`
- L238: `static void connected_menu(const jl::Info &info) {`
- L274: `static void run_session() {`
- L291: `static void run_midi_session() {`
- L310: `static void run_midi_identity() {`
- L368: `static void end_session() {`
- L375: `void run() {`

### `src/advanced.h` (7 lines)
- L4: `namespace advanced {`
- L6: `void run();`

### `src/advanced_ui.cpp` (159 lines)
Includes: `advanced_ui.h`, `ui_keys.h`
- L5: `namespace advanced_ui {`
- L68: `static void normalize(State *state) {`
- L78: `static uint8_t shortcut_action(Input input) {`
- L92: `State initial_state(int selection) {`
- L99: `Input map_key(int key) {`
- L119: `Effect transition(State *state, Input input, uint8_t *action) {`
- L147: `bool selection_visible(const State &state) {`

### `src/advanced_ui.h` (55 lines)
Includes: `stdint.h`, `help_ui.h`
- L7: `namespace advanced_ui {`
- L16: `enum Input : uint8_t {`
- L33: `enum Effect : uint8_t {`
- L41: `struct State {`
- L47: `Input map_key(int key);`
- L48: `Effect transition(State *state, Input input, uint8_t *action = nullptr);`
- L49: `bool selection_visible(const State &state);`
- L50: `bool has_above(const State &state);`
- L51: `bool has_below(const State &state);`
- L52: `const char *label(uint8_t item);`
- L53: `const help_ui::HelpTopic &help_topic(uint8_t item);`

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

### `src/fm1_installation_ui.cpp` (791 lines)
Includes: `fm1_installation_ui.h`, `Arduino.h`, `esp_system.h`, `freertos/FreeRTOS.h`, `freertos/task.h`, `stdarg.h`, `stdio.h`, `string.h`, `firmware_dispatch.h`, `fm1_ota_preflight.h`
- L27: `namespace fm1_installation_ui {`
- L33: `struct PreparationDiagnostics {`
- L38: `const char *preparation_stage_name(fm1_fwsc_package::Stage stage) {`
- L49: `void draw_preparation(fm1_fwsc_package::Stage stage) {`
- L65: `const char *reset_reason_name(esp_reset_reason_t reason) {`
- L77: `bool preparation_cancel(void *) {`
- L82: `void preparation_yield(void *) {`
- L100: `void wait_back() {`
- L105: `void show_file_details(const sdreadonly::CatalogEntry &entry) {`
- L160: `bool select_fwsc(sdreadonly::CatalogEntry *selected) {`
- L267: `struct DetailLines {`
- L272: `void add_detail(DetailLines *details, const char *format, ...) {`
- L281: `void show_details(const char *title, const DetailLines &details) {`
- L322: `DetailLines package_details(const fm1_ota_preflight::PackageReport &package) {`
- L352: `fm1_ota_preflight::CapabilityStatus capability_status(host::MidiCapabilityStatus status) {`
- L363: `fm1_ota_preflight::TargetReport identify_target() {`
- L440: `struct ProgressUi {`
- L446: `void draw_progress_bar(const installation_ui::ProgressPresentation &view, uint8_t phase) {`
- L469: `void draw_elapsed(const ProgressUi *state, uint32_t now_ms) {`
- L480: `void draw_progress_screen(ProgressUi *state) {`
- L510: `void installation_progress(void *context, official_legacy_ota::Stage stage, uint8_t percent) {`
- L538: `bool installation_cancel(void *context) {`
- L567: `void draw_result_icon(installation_ui::ResultKind kind) {`
- L635: `void draw_validation_failed(const fm1_ota_preflight::PackageReport &package) {`
- L717: `void run_selected(const sdreadonly::CatalogEntry &selected, modes::Mode return_mode) {`
- L748: `void run() {`
- L754: `void run_from_home() {`
- L760: `void run_path(const char *path) {`

### `src/fm1_installation_ui.h` (13 lines)
- L3: `namespace fm1_installation_ui {`
- L6: `void run();`
- L7: `void run_from_home();`
- L11: `void run_path(const char *path);`

### `src/help_ui.cpp` (223 lines)
Includes: `help_ui.h`, `string.h`, `ui_keys.h`, `inspector_fonts.h`, `ui.h`, `ui_presentation.h`
- L7: `namespace help_ui {`
- L34: `static bool append_line(WrappedText *output, const char *text, size_t length) {`
- L88: `Input map_key(int key) {`
- L96: `Effect transition(State *state, Input input, uint8_t line_count) {`
- L112: `bool wrap_text(const ui_type::Font &font, const char *text, int maximum_width, WrappedText *output) {`
- L151: `bool has_below(const State &state, uint8_t line_count) {`
- L163: `namespace help_ui {`
- L172: `static void draw(const HelpTopic &topic, const WrappedText &wrapped, const State &state) {`
- L198: `void run(const HelpTopic &topic) {`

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

### `src/hub.cpp` (1200 lines)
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
- L1106: `void debug_test() {`
- L1138: `void run() {`

### `src/hub.h` (13 lines)
- L8: `namespace hub {`
- L10: `void run();`
- L11: `void debug_test();`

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

### `src/inspector_ui.cpp` (1497 lines)
Includes: `inspector_ui.h`, `stdio.h`, `string.h`, `hub_ui.h`, `ui_keys.h`, `ui.h`, `inspector_fonts.h`, `sd_readonly.h`, `sdcard.h`, `ui_typography.h`
- L9: `namespace inspector_ui {`
- L33: `static bool is_firmware_hint(sdreadonly::ExtensionHint extension) {`
- L51: `static void normalize_browser(BrowserState *state, const sdreadonly::FirmwareCatalog &catalog) {`
- L77: `static void normalize(State *state) {`
- L87: `static bool live_is_findings(LiveView view) {`
- L91: `static void normalize_live(LiveState *state, const inspection_presenter::Model *model) {`
- L181: `static uint8_t detail_lines(DetailKind detail) {`
- L202: `uint8_t selection_count(Section section) {`
- L207: `uint8_t detail_line_count(const State &state) {`
- L212: `const char *section_name(Section section) {`
- L218: `Input map_key(int key) {`
- L231: `uint16_t browser_item_count(const BrowserState &state, const sdreadonly::FirmwareCatalog &catalog) {`
- L299: `void browser_restore_selection(BrowserState *state, const sdreadonly::FirmwareCatalog &catalog, const char *path) {`
- L318: `uint8_t catalog_issue_line_count(const sdreadonly::CatalogReport &report) {`
- L331: `const char *browser_category_name(BrowserCategory category) {`
- L337: `const char *extension_hint_name(sdreadonly::ExtensionHint extension) {`
- L346: `const char *source_directory_name(uint8_t root_index) {`
- L351: `void format_file_size(uint32_t bytes, char *output, size_t output_size) {`
- L383: `const char *file_metadata_status_name(FileMetadataStatus status) {`
- L393: `void live_inspection_finished(LiveState *state, const inspection::Result &result) {`
- L597: `uint8_t live_selected_row(const LiveState &state) {`
- L602: `uint8_t live_first_visible_row(const LiveState &state) {`
- L629: `Effect transition(State *state, Input input) {`
- L718: `bool truncate_label(const char *input, char *output, size_t output_size, size_t max_chars) {`
- L750: `namespace inspector_ui {`
- L784: `enum BrowseLoadStatus : uint8_t {`
- L817: `static void begin_screen(const char *title, const char *indicator, bool demo) {`
- L833: `static void end_screen(const char *footer) {`
- L839: `static void draw_row(int row, bool selected, const char *label, const char *value, uint16_t value_color = COLOR_PRIMARY) {`
- L853: `static void draw_entry(const State &state) {`

### `src/inspector_ui.h` (216 lines)
Includes: `stddef.h`, `stdint.h`, `inspection_presenter.h`, `sd_readonly_core.h`, `ui_typography.h`
- L15: `namespace inspector_ui {`
- L23: `enum View : uint8_t {`
- L30: `enum Section : uint8_t {`
- L37: `enum Input : uint8_t {`
- L48: `enum Effect : uint8_t {`
- L55: `enum BrowserCategory : uint8_t {`
- L62: `enum BrowserEffect : uint8_t {`
- L70: `struct BrowserState {`
- L77: `enum FileMetadataStatus : uint8_t {`
- L83: `struct FileMetadata {`
- L94: `enum LiveView : uint8_t {`
- L107: `enum LiveEffect : uint8_t {`
- L115: `struct LiveState {`
- L128: `enum DetailKind : uint8_t {`
- L136: `struct State {`
- L146: `struct DemoPart {`
- L154: `struct DemoFixture {`
- L169: `const DemoFixture &demo_fixture();`
- L170: `State initial_state();`
- L171: `Effect transition(State *state, Input input);`
- L172: `uint8_t selection_count(Section section);`
- L173: `uint8_t detail_line_count(const State &state);`
- L174: `const char *section_name(Section section);`
- L175: `Input map_key(int key);`
- L176: `uint16_t browser_item_count(const BrowserState &state, const sdreadonly::FirmwareCatalog &catalog);`
- L181: `void browser_restore_selection(BrowserState *state, const sdreadonly::FirmwareCatalog &catalog, const char *path);`
- L182: `uint8_t catalog_issue_line_count(const sdreadonly::CatalogReport &report);`
- L183: `const char *browser_category_name(BrowserCategory category);`
- L184: `const char *extension_hint_name(sdreadonly::ExtensionHint extension);`
- L185: `const char *source_directory_name(uint8_t root_index);`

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

### `src/ui.cpp` (462 lines)
Includes: `ui.h`, `algorithm`, `memory`, `stdarg.h`, `utility/Adafruit_TCA8418/Adafruit_TCA8418.h`, `utility/Keyboard/KeyboardReader/KeyboardReader.h`, `fm1pkg_cardputer_linkage.h`, `help_ui.h`, `home_ui.h`, `firmware_source_ui.h`
- L27: `class AdvPolledKeyboardReader : public KeyboardReader {`
- L29: `void begin() override {`
- L35: `void update() override {`
- L83: `void _try_init() {`
- L105: `static void draw_console() {`
- L128: `static void report_fm1pkg_linkage() {`
- L151: `void ulog(const char *fmt, ...) {`
- L173: `namespace ui {`
- L175: `void console(const char *title, uint16_t color) {`
- L182: `void status(const char *fmt, ...) {`
- L192: `void show_console() {`
- L203: `void init_keyboard() {`
- L213: `int read_key() {`
- L237: `void wait_released() {`
- L249: `bool any_key_cancel() {`
- L309: `void note(uint16_t color, const char *text) {`
- L319: `void progress(uint32_t done, uint32_t total) {`
- L336: `void spinner() {`
- L351: `int home_menu(int initial_sel) {`
- L404: `int firmware_source_menu(int initial_sel) {`
- L443: `void settings_screen() {`

### `src/ui.h` (61 lines)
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
- L55: `void note(uint16_t color, const char *text);`
- L57: `void progress(uint32_t done, uint32_t total);`
- L59: `void spinner();`

### `src/ui_fonts.h` (364 lines)
Includes: `M5GFX.h`
- No matching top-level declarations (inspect source if needed)

### `src/ui_keys.h` (23 lines)
- L3: `namespace ui_key {`
- L14: `constexpr int normalize_cardputer_arrow(bool fn, char character) {`

### `src/ui_presentation.cpp` (212 lines)
Includes: `ui_presentation.h`, `inspector_fonts.h`, `ui.h`
- L8: `namespace ui_present {`
- L22: `static void draw_icon(ListIcon icon, int x, int y, uint16_t color) {`
- L95: `void header(const char *title, const char *status, uint16_t status_color) {`
- L102: `void instrument_header(const char *title, const char *status) {`
- L111: `void footer(const char *hint) {`
- L116: `void card(int x, int y, int width, int height, bool selected) {`
- L156: `void instrument_body_line(int y, const char *value, uint16_t color) {`
- L161: `void action_bar(const contextual_ui::Actions &actions) {`
- L178: `void instrument_action_bar(const contextual_ui::Actions &actions) {`
- L196: `void instrument_input_bar(const char *left, const char *right) {`

### `src/ui_presentation.h` (70 lines)
Includes: `stdint.h`, `contextual_ui.h`, `ui_typography.h`
- L8: `namespace ui_present {`
- L10: `constexpr uint16_t rgb565(uint8_t red, uint8_t green, uint8_t blue) {`
- L36: `enum ListIcon : uint8_t {`
- L56: `void header(const char *title, const char *status, uint16_t status_color);`
- L57: `void instrument_header(const char *title, const char *status = nullptr);`
- L58: `void footer(const char *hint);`
- L59: `void card(int x, int y, int width, int height, bool selected);`
- L64: `void action_bar(const contextual_ui::Actions &actions);`
- L65: `void instrument_action_bar(const contextual_ui::Actions &actions);`
- L66: `void instrument_input_bar(const char *left, const char *right);`
- L67: `void instrument_body_line(int y, const char *value, uint16_t color = COLOR_PALE_ORANGE);`

### `src/ui_typography.cpp` (192 lines)
Includes: `ui_typography.h`, `string.h`
- L5: `namespace ui_type {`
- L7: `const Glyph *glyph(const Font &font, char character) {`
- L13: `int kerning(const Font &font, char left, char right) {`
- L31: `int text_width(const Font &font, const char *text, int letter_spacing) {`
- L47: `uint16_t blend_rgb565(uint16_t foreground, uint16_t background, uint8_t coverage) {`
- L63: `static bool contains(const Rect &rect, int16_t x, int16_t y) {`
- L162: `uint16_t wrapped_line_count(const Font &font, const char *text, int maximum_width, int letter_spacing) {`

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

### `tests/advanced_ui_test.cpp` (238 lines)
Includes: `advanced_ui.h`, `contextual_ui.h`, `help_ui.h`, `home_ui.h`, `inspector_fonts.h`, `ui_keys.h`, `ui_typography.h`, `stdio.h`, `string.h`, `type_traits`
- L28: `struct has_execute : std::false_type {};`
- L30: `struct has_execute<T, std::void_t<decltype(&T::execute)>> : std::true_type {};`
- L35: `bool entries_and_order() {`
- L44: `bool initial_selection_and_bounds() {`
- L59: `bool navigation_and_scrolling() {`
- L77: `bool input_mapping_and_left_right_noop() {`
- L97: `bool selection_and_action_mapping() {`
- L107: `bool retained_shortcuts() {`
- L108: `struct Shortcut { int key; uint8_t action; };`
- L125: `bool help_and_inspector_shortcut_change() {`
- L139: `bool help_topics() {`
- L165: `bool help_close_and_state_restoration() {`
- L176: `bool exit_and_no_accidental_dispatch() {`
- L186: `bool measured_text_fit() {`
- L202: `bool home_help_regression() {`
- L211: `void run_test(const char *name, bool (*test)()) {`
- L223: `int main() {`

### `tests/help_ui_test.cpp` (214 lines)
Includes: `help_ui.h`, `home_ui.h`, `inspector_fonts.h`, `ui_keys.h`, `ui_typography.h`, `stdio.h`, `string.h`, `type_traits`
- L26: `struct has_callback : std::false_type {};`
- L28: `struct has_callback<T, std::void_t<decltype(&T::callback)>> : std::true_type {};`
- L31: `struct has_execute : std::false_type {};`
- L33: `struct has_execute<T, std::void_t<decltype(&T::execute)>> : std::true_type {};`
- L41: `bool topics_are_correct_and_bounded() {`
- L60: `bool home_i_opens_without_dispatch() {`
- L70: `bool close_inputs() {`
- L80: `bool direct_and_fn_scrolling() {`
- L97: `bool scroll_bounds_and_indicators() {`
- L113: `bool measured_word_wrapping() {`
- L126: `bool long_text_is_bounded() {`
- L143: `bool repeated_open_close_preserves_home() {`
- L156: `bool help_isolates_home_actions() {`
- L168: `bool help_mapping_is_context_local() {`
- L176: `bool topics_fit() {`
- L188: `void run_test(const char *name, bool (*test)()) {`
- L200: `int main() {`

### `tests/home_ui_test.cpp` (244 lines)
Includes: `contextual_ui.h`, `firmware_source_ui.h`, `home_ui.h`, `inspector_fonts.h`, `sd_firmware_browser_ui.h`, `ui_keys.h`, `ui_presentation.h`, `ui_typography.h`, `stdio.h`, `string.h`
- L21: `bool visual_constants_fit_screen() {`
- L48: `bool action_labels_fit_without_shrinking() {`
- L72: `bool centralized_key_mapping() {`
- L88: `bool home_navigation_and_actions() {`
- L111: `bool firmware_source_navigation_and_dispatch() {`
- L129: `bool sd_browser_scrolls_and_dispatches() {`
- L156: `bool medium_typography_and_wrapping() {`
- L189: `bool file_details_navigation_is_read_only() {`
- L213: `bool navigation_never_dispatches() {`
- L225: `void run_test(const char *name, bool (*test)()) {`
- L232: `int main() {`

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

### `tests/inspector_ui_test.cpp` (1391 lines)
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
- L80: `bool initial_section() {`
- L88: `bool browse_entry_dispatch() {`
- L96: `bool browser_categories_and_mixed_extensions() {`
- L118: `bool browser_selection_scrolling_and_bounds() {`
- L150: `bool browser_empty_and_issue_reports() {`
- L188: `bool browser_restore_selection_after_rescan() {`
- L205: `bool metadata_presentation() {`
- L238: `inspection_presenter::Model make_live_model(inspection::Result *result) {`
- L259: `void open_live_parts(inspector_ui::LiveState *state, const inspection_presenter::Model &model) {`
- L288: `bool live_workflow_lifecycle() {`
- L311: `bool live_results_navigation_and_detail() {`
- L353: `bool live_failure_cancel_and_repeat_reset() {`
- L383: `bool live_component_browser_entry_and_unavailable() {`
- L421: `bool live_component_list_navigation_and_scrolling() {`
- L468: `bool live_component_detail_navigation_and_restore() {`
- L548: `bool live_component_fields_expand_and_restore() {`
- L622: `bool live_component_field_wrapping_and_scroll_bounds() {`
- L676: `bool live_component_field_invalid_state_fails_closed() {`
- L737: `bool live_component_reset_and_invalid_recovery() {`
- L805: `bool live_component_replacement_lifecycle_matrix() {`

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

### `tests/rescue_ui_test.cpp` (122 lines)
Includes: `contextual_ui.h`, `help_ui.h`, `inspector_fonts.h`, `rescue_ui.h`, `ui_typography.h`, `stdio.h`, `string.h`
- L23: `bool soft_keys_only_dispatch_available_actions() {`
- L37: `bool legacy_confirmation_keys_are_preserved() {`
- L46: `bool action_labels_fit() {`
- L60: `bool rescue_body_geometry_preserves_safety_text() {`
- L103: `void run_test(const char *name, bool (*test)()) {`
- L115: `int main() {`
