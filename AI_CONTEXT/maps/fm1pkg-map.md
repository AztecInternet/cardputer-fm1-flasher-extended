# Fm1Pkg Map

Navigation index only; source files are authoritative.

### `src/fm1pkg_cardputer_linkage.cpp` (13 lines)
Includes: `fm1pkg_cardputer_linkage.h`
- L3: `namespace fm1pkg {`
- L4: `namespace cardputer {`

### `src/fm1pkg_cardputer_linkage.h` (28 lines)
Includes: `fm1pkg_stream_builder.h`
- L5: `namespace fm1pkg {`
- L6: `namespace cardputer {`
- L8: `using RegistryEntryPoint = portable::RegistryView (*)();`
- L9: `using RecognitionEntryPoint = bool (*)(fw::Stream &, portable::RecognitionReport *,`
- L11: `using BuilderEntryPoint = bool (*)(fw::Stream &, const portable::Profile &, ByteWriter *,`
- L19: `struct LinkageIntegration {`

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

### `src/fm1pkg_profile_registry.cpp` (231 lines)
Includes: `fm1pkg_profile_registry.h`, `string.h`
- L5: `namespace fm1pkg {`
- L6: `namespace portable {`
- L10: `constexpr ArrayView<T> view(const T (&items)[N]) {`
- L214: `RegistryView profile_registry() {`
- L218: `const Profile *find_profile(const char *profile_id) {`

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

### `tests/fm1pkg_test.cpp` (1515 lines)
Includes: `fm1pkg.h`, `fm1pkg_cardputer_linkage.h`, `fm1pkg_import.h`, `stdio.h`, `string.h`, `string`, `vector`, `filesystem`, `limits`
- L26: `struct TestComponent {`
- L34: `void put16(std::vector<uint8_t> &data, size_t at, uint16_t value) {`
- L39: `void put32(std::vector<uint8_t> &data, size_t at, uint32_t value) {`
- L81: `struct Fixture {`
- L100: `fm1pkg::MemoryStream stream(fwsc);`
- L121: `class TrackingStream : public fw::Stream {`
- L127: `bool read_at(uint32_t offset, uint8_t *buf, size_t length) override {`
- L144: `class ShortByteWriter : public fm1pkg::ByteWriter {`
- L146: `bool write(const uint8_t *, size_t length) override {`
- L157: `class FailingPackageWriter : public fm1pkg::ByteWriter {`
- L161: `bool write(const uint8_t *data, size_t length) override {`
- L176: `fm1pkg::PackagingProfile fixture_registry_profile(Fixture &fixture);`
- L178: `bool build_fixture(Fixture &fixture, std::vector<uint8_t> *encoded, fm1pkg::Package *package = nullptr) {`
- L179: `fm1pkg::MemoryStream stream(fixture.fwsc);`
- L193: `bool sha256_known_vector() {`
- L200: `bool portable_streaming_range_extraction() {`
- L202: `TrackingStream source(fixture.fwsc);`
- L213: `fm1pkg::VectorByteWriter writer(&output);`
- L234: `bool portable_streaming_zero_length_range() {`
- L236: `fm1pkg::MemoryStream source(fixture.fwsc);`
- L242: `fm1pkg::VectorByteWriter writer(&output);`
- L256: `bool portable_streaming_range_validation() {`
- L258: `fm1pkg::MemoryStream source(fixture.fwsc);`
- L287: `bool portable_streaming_short_read_failure() {`
- L289: `TrackingStream source(fixture.fwsc);`
- L308: `bool portable_streaming_short_write_failure() {`
- L310: `fm1pkg::MemoryStream source(fixture.fwsc);`
- L328: `bool portable_streaming_is_deterministic() {`
- L330: `fm1pkg::MemoryStream source(fixture.fwsc);`
- L353: `bool exact_package_recognition() {`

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
