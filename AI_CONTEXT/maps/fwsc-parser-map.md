# Fwsc Parser Map

Navigation index only; source files are authoritative.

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

### `src/fw_file.cpp` (692 lines)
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
- L680: `bool model_matches(const PackageInfo &pkg, bool is_fm1, bool is_smk37) {`

### `src/fw_file.h` (176 lines)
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
- L174: `bool model_matches(const PackageInfo &pkg, bool is_fm1, bool is_smk37);`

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
