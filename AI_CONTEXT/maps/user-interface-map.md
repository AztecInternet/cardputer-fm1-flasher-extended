# User Interface Map

Navigation index only; source files are authoritative.

### `src/advanced.cpp` (477 lines)
Includes: `advanced.h`, `advanced_ui.h`, `engine.h`, `flasher.h`, `fm1_installation_ui.h`, `help_ui.h`, `hub.h`, `inspector_fonts.h`, `inspector_ui.h`, `modes.h`
- L22: `namespace advanced {`
- L26: `static void draw_adv_menu(const advanced_ui::State &state) {`
- L60: `static bool key_poll(const usbkey::KeyStats *s) {`
- L76: `static bool enter_download_mode() {`
- L105: `static void run_handoff() {`
- L115: `static int choose(const char *keys) {`
- L129: `static void read_progress(uint32_t done, uint32_t total) {`
- L132: `static void compare_progress(uint32_t done, uint32_t total) {`
- L135: `static void write_progress(uint32_t done, uint32_t total) {`
- L145: `static void rescue(const jl::Info &info) {`
- L243: `static void connected_menu(const jl::Info &info) {`
- L279: `static void run_session() {`
- L296: `static void run_midi_session() {`
- L315: `static void run_midi_identity() {`
- L373: `static void end_session() {`
- L380: `void run() {`

### `src/advanced.h` (7 lines)
- L4: `namespace advanced {`
- L6: `void run();`

### `src/advanced_ui.cpp` (160 lines)
Includes: `advanced_ui.h`, `ui_keys.h`
- L5: `namespace advanced_ui {`
- L70: `static void normalize(State *state) {`
- L80: `static uint8_t shortcut_action(Input input) {`
- L94: `State initial_state(int selection) {`
- L101: `Input map_key(int key) {`
- L118: `Effect transition(State *state, Input input, uint8_t *action) {`
- L146: `bool selection_visible(const State &state) {`

### `src/advanced_ui.h` (54 lines)
Includes: `stdint.h`, `help_ui.h`
- L7: `namespace advanced_ui {`
- L14: `enum Input : uint8_t {`
- L31: `enum Effect : uint8_t {`
- L39: `struct State {`
- L45: `Input map_key(int key);`
- L46: `Effect transition(State *state, Input input, uint8_t *action = nullptr);`
- L47: `bool selection_visible(const State &state);`
- L48: `bool has_above(const State &state);`
- L49: `bool has_below(const State &state);`
- L50: `const char *label(uint8_t item);`
- L51: `const help_ui::HelpTopic &help_topic(uint8_t item);`
- L52: `const char *footer_text();`

### `src/fm1_installation_ui.cpp` (426 lines)
Includes: `fm1_installation_ui.h`, `Arduino.h`, `esp_system.h`, `freertos/FreeRTOS.h`, `freertos/task.h`, `stdio.h`, `string.h`, `fm1_ota_preflight.h`, `inspection_presenter.h`, `modes.h`
- L20: `namespace fm1_installation_ui {`
- L26: `struct PreparationDiagnostics {`
- L31: `const char *reset_reason_name(esp_reset_reason_t reason) {`
- L43: `bool preparation_cancel(void *) {`
- L47: `void preparation_yield(void *) {`
- L64: `void wait_back() {`
- L69: `bool select_fwsc(sdreadonly::CatalogEntry *selected) {`
- L166: `bool wait_continue(const char *status) {`
- L177: `bool review_package(const fm1_ota_preflight::PackageReport &package) {`
- L230: `fm1_ota_preflight::CapabilityStatus capability_status(host::MidiCapabilityStatus status) {`
- L241: `fm1_ota_preflight::TargetReport identify_target() {`
- L297: `bool installation_cancel(void *) {`
- L301: `const char *progress_name(official_legacy_ota::Stage stage) {`
- L315: `void installation_progress(void *, official_legacy_ota::Stage stage, uint8_t percent) {`
- L411: `void run() {`

### `src/fm1_installation_ui.h` (9 lines)
- L3: `namespace fm1_installation_ui {`
- L7: `void run();`

### `src/help_ui.cpp` (224 lines)
Includes: `help_ui.h`, `string.h`, `ui_keys.h`, `inspector_fonts.h`, `ui.h`, `ui_presentation.h`
- L7: `namespace help_ui {`
- L37: `static bool append_line(WrappedText *output, const char *text, size_t length) {`
- L91: `Input map_key(int key) {`
- L98: `Effect transition(State *state, Input input, uint8_t line_count) {`
- L114: `bool wrap_text(const ui_type::Font &font, const char *text, int maximum_width, WrappedText *output) {`
- L153: `bool has_below(const State &state, uint8_t line_count) {`
- L167: `namespace help_ui {`
- L176: `static void draw(const HelpTopic &topic, const WrappedText &wrapped, const State &state) {`
- L199: `void run(const HelpTopic &topic) {`

### `src/help_ui.h` (59 lines)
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
- L49: `const char *footer_text();`
- L55: `void run(const HelpTopic &topic);`
- L56: `void run(uint8_t home_item);`

### `src/home_ui.cpp` (57 lines)
Includes: `home_ui.h`, `ui_keys.h`
- L5: `namespace home_ui {`
- L14: `State initial_state(int selection) {`
- L20: `Input map_key(int key) {`
- L33: `Effect transition(State *state, Input input, uint8_t *action) {`

### `src/home_ui.h` (48 lines)
Includes: `stdint.h`
- L5: `namespace home_ui {`
- L17: `enum Input : uint8_t {`
- L31: `enum Effect : uint8_t {`
- L38: `struct State {`
- L43: `Input map_key(int key);`
- L44: `Effect transition(State *state, Input input, uint8_t *action = nullptr);`
- L45: `const char *label(uint8_t item);`
- L46: `const char *footer_text();`

### `src/hub.cpp` (1348 lines)
Includes: `hub.h`, `HTTPClient.h`, `M5Cardputer.h`, `Preferences.h`, `WiFi.h`, `WiFiClientSecure.h`, `ctype.h`, `mbedtls/sha256.h`, `stdio.h`, `stdlib.h`
- L23: `namespace hub {`
- L33: `enum ChipCompat : uint8_t { CHIP_OLD = 0, CHIP_NEW = 1, CHIP_ANY = 2 };`
- L35: `struct __attribute__((packed)) HubEntry {`
- L48: `struct IndexHeader {`
- L53: `enum CatId : uint8_t {`
- L79: `static void free_ram_buf() {`
- L87: `static bool ensure_ram_buf() {`
- L94: `static void wifi_off() {`
- L99: `static int read_ascii_key(bool *is_enter = nullptr, bool *is_bs = nullptr, bool *is_esc = nullptr) {`
- L130: `static bool prompt_text(const char *title, const char *subtitle, char *out, size_t maxlen, bool mask) {`
- L188: `static bool load_wifi_creds(char *ssid, size_t slen, char *pass, size_t plen) {`
- L214: `static void save_wifi_creds(const char *ssid, const char *pass) {`
- L230: `static bool connect_wifi_with(const char *ssid, const char *pass, bool *want_scan = nullptr) {`
- L274: `static bool wifi_setup_ui() {`
- L416: `static bool ensure_wifi() {`
- L428: `static bool parse_json_str(const char *line, const char *key, char *out, size_t maxlen) {`
- L458: `static bool parse_json_u32(const char *line, const char *key, uint32_t *out) {`
- L469: `static CatId kind_to_cat(const char *kind) {`
- L477: `static bool fetch_catalog() {`
- L668: `static bool ci_contains(const char *hay, const char *needle) {`
- L679: `static bool entry_matches(const HubEntry &e, CatId cat) {`
- L689: `static void rebuild_view(CatId cat) {`
- L730: `static bool read_entry(int raw_idx, HubEntry *out) {`
- L745: `static void draw_cat_preview(CatId cat, int x, int y, int w, int h, uint16_t col, bool mini = false) {`
- L824: `static void draw_category_menu(int sel) {`
- L868: `static void draw_fw_browser(CatId cat, const hub_ui::ListState &state) {`
- L933: `static bool download_firmware(const HubEntry &e, char *dst_path, size_t dst_len) {`
- L1068: `static void show_detail(const HubEntry &e) {`
- L1201: `static void browse_category(CatId cat) {`
- L1254: `void debug_test() {`

### `src/hub.h` (13 lines)
- L8: `namespace hub {`
- L10: `void run();`
- L11: `void debug_test();`

### `src/hub_ui.cpp` (254 lines)
Includes: `hub_ui.h`, `stdio.h`, `string.h`, `ui_keys.h`
- L8: `namespace hub_ui {`
- L47: `static bool equals_ignore_case(const char *left, const char *right) {`
- L59: `static void normalize(ListState *state, int count, uint8_t visible_rows) {`
- L77: `Input map_key(Context context, int key) {`
- L104: `bool move_list(ListState *state, int count, int delta, uint8_t visible_rows) {`
- L114: `bool selection_visible(const ListState &state, uint8_t visible_rows) {`
- L120: `bool has_below(const ListState &state, int count, uint8_t visible_rows) {`
- L126: `const char *category_subtitle(uint8_t category) {`
- L130: `const char *human_kind(const char *kind) {`
- L142: `void format_size(uint32_t bytes, char *output, size_t output_size) {`
- L157: `void format_metadata(const char *kind, uint32_t bytes, uint16_t stars, char *output, size_t output_size) {`
- L169: `bool next_wrapped_line(const ui_type::Font &font, const char *text, int maximum_width, TextLine *line) {`
- L210: `uint16_t wrapped_line_count(const ui_type::Font &font, const char *text, int maximum_width) {`
- L241: `uint16_t maximum_scroll(uint16_t line_count, uint8_t visible_lines) {`
- L245: `const help_ui::HelpTopic &help_topic(Context context) {`

### `src/hub_ui.h` (71 lines)
Includes: `stddef.h`, `stdint.h`, `help_ui.h`, `ui_typography.h`
- L9: `namespace hub_ui {`
- L16: `enum Context : uint8_t {`
- L22: `enum Input : uint8_t {`
- L37: `struct ListState {`
- L42: `struct TextLine {`
- L48: `Input map_key(Context context, int key);`
- L49: `bool move_list(ListState *state, int count, int delta, uint8_t visible_rows = BROWSER_VISIBLE_ROWS);`
- L50: `bool selection_visible(const ListState &state, uint8_t visible_rows = BROWSER_VISIBLE_ROWS);`
- L51: `bool has_above(const ListState &state);`
- L52: `bool has_below(const ListState &state, int count, uint8_t visible_rows = BROWSER_VISIBLE_ROWS);`
- L54: `const char *category_name(uint8_t category);`
- L55: `const char *category_subtitle(uint8_t category);`
- L56: `const char *human_kind(const char *kind);`
- L57: `void format_size(uint32_t bytes, char *output, size_t output_size);`
- L58: `void format_metadata(const char *kind, uint32_t bytes, uint16_t stars, char *output, size_t output_size);`
- L60: `bool next_wrapped_line(const ui_type::Font &font, const char *text, int maximum_width, TextLine *line);`
- L61: `uint16_t wrapped_line_count(const ui_type::Font &font, const char *text, int maximum_width);`
- L64: `uint16_t maximum_scroll(uint16_t line_count, uint8_t visible_lines = DETAIL_VISIBLE_LINES);`
- L66: `const help_ui::HelpTopic &help_topic(Context context);`
- L67: `const char *category_footer_text();`
- L68: `const char *browser_footer_text();`
- L69: `const char *detail_footer_text();`

### `src/inspector_fonts.cpp` (784 lines)
Includes: `inspector_fonts.h`
- L6: `namespace inspector_fonts {`

### `src/inspector_fonts.h` (10 lines)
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

### `src/ui.cpp` (495 lines)
Includes: `ui.h`, `algorithm`, `memory`, `stdarg.h`, `utility/Adafruit_TCA8418/Adafruit_TCA8418.h`, `utility/Keyboard/KeyboardReader/KeyboardReader.h`, `art.h`, `fm1pkg_cardputer_linkage.h`, `help_ui.h`, `home_ui.h`
- L27: `class AdvPolledKeyboardReader : public KeyboardReader {`
- L29: `void begin() override {`
- L35: `void update() override {`
- L83: `void _try_init() {`
- L105: `static void draw_console() {`
- L126: `static void report_fm1pkg_linkage() {`
- L149: `void ulog(const char *fmt, ...) {`
- L171: `namespace ui {`
- L173: `void console(const char *title, uint16_t color) {`
- L180: `void status(const char *fmt, ...) {`
- L190: `void show_console() {`
- L201: `void init_keyboard() {`
- L211: `int read_key() {`
- L235: `void wait_released() {`
- L247: `bool any_key_cancel() {`
- L275: `static int wrap(const char *s, int x, int y, int w, int pitch = LINE) {`
- L310: `void footer(uint16_t color, const char *text) {`
- L320: `static void key_footer(const char *key, const char *hint, const char *right) {`
- L365: `void note(uint16_t color, const char *text) {`
- L375: `void progress(uint32_t done, uint32_t total) {`
- L392: `void spinner() {`
- L406: `static void draw_menu_icon(int idx, int cx, int cy, uint16_t col) {`
- L430: `int home_menu(int initial_sel) {`

### `src/ui.h` (57 lines)
Includes: `HWCDC.h`, `M5Cardputer.h`, `ui_keys.h`
- L17: `void ulog(const char *fmt, ...);`
- L19: `namespace ui {`
- L25: `void init_keyboard();`
- L26: `bool g0_pressed();`
- L30: `int read_key();`
- L31: `void wait_released();`
- L32: `bool any_key_cancel();`
- L38: `void console(const char *title, uint16_t color);`
- L39: `void status(const char *fmt, ...);`
- L40: `void clear_log();`
- L49: `void note(uint16_t color, const char *text);`
- L51: `void progress(uint32_t done, uint32_t total);`
- L53: `void footer(uint16_t color, const char *text);`
- L55: `void spinner();`

### `src/ui_fonts.h` (364 lines)
Includes: `M5GFX.h`
- No matching top-level declarations (inspect source if needed)

### `src/ui_keys.h` (23 lines)
- L3: `namespace ui_key {`
- L14: `constexpr int normalize_cardputer_arrow(bool fn, char character) {`

### `src/ui_presentation.cpp` (69 lines)
Includes: `ui_presentation.h`, `inspector_fonts.h`, `ui.h`
- L8: `namespace ui_present {`
- L48: `void header(const char *title, const char *status, uint16_t status_color) {`
- L55: `void footer(const char *hint) {`
- L60: `void card(int x, int y, int width, int height, bool selected) {`

### `src/ui_presentation.h` (34 lines)
Includes: `stdint.h`, `ui_typography.h`
- L7: `namespace ui_present {`
- L29: `void header(const char *title, const char *status, uint16_t status_color);`
- L30: `void footer(const char *hint);`
- L31: `void card(int x, int y, int width, int height, bool selected);`

### `src/ui_typography.cpp` (127 lines)
Includes: `ui_typography.h`, `string.h`
- L5: `namespace ui_type {`
- L7: `const Glyph *glyph(const Font &font, char character) {`
- L13: `int kerning(const Font &font, char left, char right) {`
- L31: `int text_width(const Font &font, const char *text, int letter_spacing) {`
- L47: `uint16_t blend_rgb565(uint16_t foreground, uint16_t background, uint8_t coverage) {`
- L63: `static bool contains(const Rect &rect, int16_t x, int16_t y) {`

### `src/ui_typography.h` (65 lines)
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

### `tests/advanced_ui_test.cpp` (232 lines)
Includes: `advanced_ui.h`, `help_ui.h`, `home_ui.h`, `inspector_fonts.h`, `ui_keys.h`, `ui_typography.h`, `stdio.h`, `string.h`, `type_traits`
- L27: `struct has_execute : std::false_type {};`
- L29: `struct has_execute<T, std::void_t<decltype(&T::execute)>> : std::true_type {};`
- L34: `bool entries_and_order() {`
- L43: `bool initial_selection_and_bounds() {`
- L58: `bool navigation_and_scrolling() {`
- L76: `bool input_mapping_and_left_right_noop() {`
- L93: `bool selection_and_action_mapping() {`
- L103: `bool retained_shortcuts() {`
- L104: `struct Shortcut { int key; uint8_t action; };`
- L121: `bool help_and_inspector_shortcut_change() {`
- L135: `bool help_topics() {`
- L161: `bool help_close_and_state_restoration() {`
- L172: `bool exit_and_no_accidental_dispatch() {`
- L182: `bool measured_text_fit() {`
- L196: `bool home_help_regression() {`
- L205: `void run_test(const char *name, bool (*test)()) {`
- L217: `int main() {`

### `tests/help_ui_test.cpp` (216 lines)
Includes: `help_ui.h`, `home_ui.h`, `inspector_fonts.h`, `ui_keys.h`, `ui_typography.h`, `stdio.h`, `string.h`, `type_traits`
- L26: `struct has_callback : std::false_type {};`
- L28: `struct has_callback<T, std::void_t<decltype(&T::callback)>> : std::true_type {};`
- L31: `struct has_execute : std::false_type {};`
- L33: `struct has_execute<T, std::void_t<decltype(&T::execute)>> : std::true_type {};`
- L41: `bool topics_are_correct_and_bounded() {`
- L61: `bool home_i_opens_without_dispatch() {`
- L71: `bool close_inputs() {`
- L80: `bool direct_and_fn_scrolling() {`
- L97: `bool scroll_bounds_and_indicators() {`
- L113: `bool measured_word_wrapping() {`
- L126: `bool long_text_is_bounded() {`
- L143: `bool repeated_open_close_preserves_home() {`
- L156: `bool help_isolates_home_actions() {`
- L168: `bool help_mapping_is_context_local() {`
- L176: `bool footer_and_topics_fit() {`
- L190: `void run_test(const char *name, bool (*test)()) {`
- L202: `int main() {`

### `tests/home_ui_test.cpp` (198 lines)
Includes: `home_ui.h`, `inspector_fonts.h`, `ui_keys.h`, `ui_typography.h`, `stdio.h`, `string.h`
- L22: `bool initial_selection() {`
- L30: `bool every_directional_movement() {`
- L31: `struct Case { uint8_t from; home_ui::Input input; uint8_t to; };`
- L46: `bool bounded_without_wrapping() {`
- L47: `struct Case { uint8_t from; home_ui::Input input; };`
- L60: `bool direct_and_normalized_navigation() {`
- L94: `bool enter_and_g0_selection() {`
- L107: `bool number_shortcuts_and_action_mapping() {`
- L122: `bool legacy_aliases_are_directional() {`
- L135: `bool navigation_never_dispatches() {`
- L155: `bool typography_and_layout_fit() {`
- L174: `void run_test(const char *name, bool (*test)()) {`
- L186: `int main() {`

### `tests/hub_ui_test.cpp` (213 lines)
Includes: `advanced_ui.h`, `help_ui.h`, `home_ui.h`, `hub_ui.h`, `inspector_fonts.h`, `ui_keys.h`, `ui_typography.h`, `stdio.h`, `string.h`, `type_traits`
- L28: `struct has_execute : std::false_type {};`
- L30: `struct has_execute<T, std::void_t<decltype(&T::execute)>> : std::true_type {};`
- L35: `bool category_order_and_labels() {`
- L45: `bool context_local_key_mapping() {`
- L62: `bool firmware_list_navigation_and_preservation() {`
- L88: `bool metadata_and_file_sizes() {`
- L112: `bool measured_description_wrapping() {`
- L126: `bool long_description_has_no_ui_line_cap() {`
- L144: `bool help_topics_and_action_isolation() {`
- L162: `bool shared_help_regressions() {`
- L182: `bool footer_fit() {`
- L189: `void run_test(const char *name, bool (*test)()) {`
- L201: `int main() {`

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
