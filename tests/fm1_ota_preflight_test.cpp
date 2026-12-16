#include "fm1_ota_preflight.h"
#include "official_legacy_ota_hardware.h"

#include <stdio.h>
#include <string.h>

#include <type_traits>
#include <utility>
#include <vector>
#include <fstream>
#include <initializer_list>

namespace {

int passed;
int failed;

#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); return false; } } while (0)

template <typename T, typename = void> struct has_run : std::false_type {};
template <typename T> struct has_run<T, std::void_t<decltype(&T::run)>> : std::true_type {};
template <typename T, typename = void> struct has_install : std::false_type {};
template <typename T> struct has_install<T, std::void_t<decltype(&T::install)>> : std::true_type {};

static_assert(!has_run<fm1_ota_preflight::PackageReport>::value, "preflight cannot run OTA");
static_assert(!has_install<fm1_ota_preflight::PackageReport>::value, "preflight cannot install");

struct Component {
    const char *name;
    uint16_t type;
    std::vector<uint8_t> data;
    uint32_t stored_extra = 0;
    bool materialize_stored_padding = false;
};

void put16(std::vector<uint8_t> &bytes, size_t at, uint16_t value) {
    bytes[at] = value & 0xff; bytes[at + 1] = value >> 8;
}
void put32(std::vector<uint8_t> &bytes, size_t at, uint32_t value) {
    for (size_t i = 0; i < 4; ++i) bytes[at + i] = (value >> (i * 8)) & 0xff;
}

std::vector<uint8_t> make_fwsc(const std::vector<Component> &components,
                               const char *identity = "FM1_COMMUNITY_1") {
    const size_t table_end = 64 + components.size() * 80;
    size_t logical_size = table_end;
    for (const Component &component : components) {
        logical_size += component.data.size();
        if (component.materialize_stored_padding) logical_size += component.stored_extra;
    }
    std::vector<uint8_t> logical(logical_size, 0);
    put32(logical, 4, static_cast<uint32_t>(logical_size));
    put16(logical, 8, static_cast<uint16_t>(components.size()));
    memcpy(logical.data() + 16, "AC791N", 6);
    size_t payload = table_end;
    for (size_t i = 0; i < components.size(); ++i) {
        const Component &component = components[i];
        std::vector<uint8_t> entry(80, 0);
        put16(entry, 0, component.type);
        put16(entry, 2, static_cast<uint16_t>(i));
        put16(entry, 4, fw::crc16_update(0, component.data.data(), component.data.size()));
        put32(entry, 8, static_cast<uint32_t>(payload));
        put32(entry, 12, static_cast<uint32_t>(component.data.size()));
        put32(entry, 16, static_cast<uint32_t>(component.data.size() + component.stored_extra));
        snprintf(reinterpret_cast<char *>(entry.data() + 64), 16, "%s", component.name);
        fw::enc(entry.data(), entry.size(), 0xFFFF);
        memcpy(logical.data() + 64 + i * 80, entry.data(), entry.size());
        memcpy(logical.data() + payload, component.data.data(), component.data.size());
        payload += component.data.size();
        if (component.materialize_stored_padding) payload += component.stored_extra;
    }
    put16(logical, 2, fw::crc16_update(0, logical.data() + 64, components.size() * 80));
    put16(logical, 0, fw::crc16_update(0, logical.data() + 2, 62));
    fw::enc(logical.data(), 64, 0xFFFF);
    std::vector<uint8_t> physical(logical.size() + 20, 0);
    for (size_t i = 0; i < 20; ++i) {
        memcpy(physical.data() + i * 48, logical.data() + i * 47, 47);
        physical[i * 48 + 47] = i < strlen(identity)
                                      ? static_cast<uint8_t>(identity[i] + i + 1) : 0x7D;
    }
    memcpy(physical.data() + 960, logical.data() + 940, logical.size() - 940);
    return physical;
}

struct MemoryStream : fw::Stream {
    explicit MemoryStream(std::vector<uint8_t> value) : data(std::move(value)) { size = data.size(); }
    bool read_at(uint32_t offset, uint8_t *out, size_t length) override {
        ++reads;
        if (fail_at_read && reads >= fail_at_read) return false;
        if (offset > data.size() || length > data.size() - offset) return false;
        memcpy(out, data.data() + offset, length); return true;
    }
    uint32_t source_revision() const override { return revision; }
    std::vector<uint8_t> data;
    uint32_t reads = 0;
    uint32_t fail_at_read = 0;
    uint32_t revision = 1;
};

struct FileStream : fw::Stream {
    bool open(const char *path) {
        file.open(path, std::ios::binary | std::ios::ate);
        if (!file) return false;
        const std::streamoff length = file.tellg();
        if (length < 0 || static_cast<uint64_t>(length) > UINT32_MAX) return false;
        size = static_cast<uint32_t>(length);
        return true;
    }
    bool read_at(uint32_t offset, uint8_t *out, size_t length) override {
        if (offset > size || length > size - offset) return false;
        file.clear();
        file.seekg(offset);
        file.read(reinterpret_cast<char *>(out), static_cast<std::streamsize>(length));
        return static_cast<size_t>(file.gcount()) == length;
    }
    std::ifstream file;
};

void digest_hex(const fm1pkg::Digest &digest, char out[65]) {
    for (size_t i = 0; i < sizeof digest.bytes; ++i)
        snprintf(out + i * 2, 65 - i * 2, "%02x", digest.bytes[i]);
}

MemoryStream valid_package(bool resource = false, uint16_t extra_type = 0xffff) {
    std::vector<Component> components = {
        {"flash.bin", 0, std::vector<uint8_t>(16384, 0x34)},
        {"ota.bin", 100, std::vector<uint8_t>(2048, 0x56)},
    };
    if (resource) components.push_back({"res.bin", 101, std::vector<uint8_t>(333, 0x78)});
    if (extra_type != 0xffff) components.push_back({"unknown.bin", extra_type, std::vector<uint8_t>(64, 0x9a)});
    return MemoryStream(make_fwsc(components));
}

MemoryStream package_with_identity(const char *identity) {
    return MemoryStream(make_fwsc({
        {"flash.bin", 0, std::vector<uint8_t>(16384, 0x34)},
        {"ota.bin", 100, std::vector<uint8_t>(2048, 0x56)},
    }, identity));
}

bool prepare(MemoryStream &stream, fm1_ota_preflight::PackageReport *report) {
    static fm1_ota_preflight::Workspace workspace;
    return fm1_ota_preflight::prepare_package(stream, "selected.fwsc", report, &workspace);
}

bool cancelled(void *context) {
    unsigned &polls = *static_cast<unsigned *>(context);
    return ++polls >= 2;
}

struct StageTrace {
    fm1_fwsc_package::Stage stage = fm1_fwsc_package::STAGE_START;
};

void record_stage(void *context, fm1_fwsc_package::Stage stage, uint32_t, uint32_t) {
    static_cast<StageTrace *>(context)->stage = stage;
}

bool valid_selection_and_preflight() {
    MemoryStream stream = package_with_identity("FM1_OFFICIAL_OPEN");
    fm1_ota_preflight::PackageReport report;
    CHECK(prepare(stream, &report));
    CHECK(report.status == fm1_ota_preflight::PACKAGE_PREPARED_CANDIDATE);
    CHECK(report.application_size == 16384 && report.loader_size == 2048);
    CHECK(report.logical_size == stream.size - 20);
    CHECK(strcmp(report.package_class, "OPEN") == 0);
    CHECK(strlen(report.package_sha256) == 64 && strlen(report.loader_sha256) == 64);
    CHECK(strcmp(report.loader_sha256,
                 "9958dd923b59a3981af666bda8fb06e82005b6058a8261dfb2ba21576f07e32a") == 0);
    CHECK(strcmp(report.filename, "selected.fwsc") == 0);
    return true;
}

bool prepared_package_retains_source_and_revision() {
    MemoryStream stream = package_with_identity("FM-1_901");
    fm1_ota_preflight::Workspace workspace;
    fm1_ota_preflight::PackageReport report;
    fm1_fwsc_package::Package package;
    CHECK(fm1_ota_preflight::prepare_package(stream, "community.fwsc", &report,
                                             &workspace, {}, &package));
    CHECK(report.status == fm1_ota_preflight::PACKAGE_PREPARED_CANDIDATE);
    CHECK(package.source == &stream);
    CHECK(package.source_revision == stream.source_revision());
    uint8_t byte = 0;
    CHECK(package.read(0, &byte, 1));
    ++stream.revision;
    CHECK(!package.read(0, &byte, 1));
    return true;
}

bool community_selection_and_capability_handoff() {
    MemoryStream stream = package_with_identity("FM-1_901");
    fm1_ota_preflight::Workspace workspace;
    fm1_ota_preflight::PackageReport report;
    fm1_fwsc_package::Package package;
    CHECK(fm1_ota_preflight::prepare_package(stream, "shrub.fwsc", &report,
                                             &workspace, {}, &package));
    ota_capability::Capability capability;
    capability.protocol_version = 1;
    capability.product_family = 7;
    capability.maximum_request_length = 512;
    capability.flash_size = 1048576;
    const auto target = fm1_ota_preflight::assess_target(
        0x1209, 0x0001, "FM-1_481", fm1_ota_preflight::CAPABILITY_VALID, &capability);
    CHECK(target.capability_data.product_family == 7);
    official_legacy_ota::SessionConfig config;
    official_legacy_ota::Selection selection;
    CHECK(fm1_ota_preflight::select_installation(package, target, false,
                                                 &config, &selection));
    CHECK(selection.mode == official_legacy_ota::MODE_COMMUNITY);
    CHECK(selection.community_timing);
    CHECK(strcmp(selection.target_identity, "FM-1_481") == 0);
    CHECK(!config.has_build_hash);
    return true;
}

bool verified_rescue_loader_selects_direct_application_mode() {
    MemoryStream stream = package_with_identity("FM-1_901");
    fm1_ota_preflight::Workspace workspace;
    fm1_ota_preflight::PackageReport report;
    fm1_fwsc_package::Package package;
    CHECK(fm1_ota_preflight::prepare_package(stream, "shrub.fwsc", &report,
                                             &workspace, {}, &package));
    ota_capability::BootloaderInfo bootloader;
    bootloader.protocol_version = 1;
    bootloader.kind = 1;
    bootloader.flags = 1;
    bootloader.chip_key = 0x980F;
    bootloader.flash_size = 1048576;
    bootloader.jedec_id = 0x856014;
    snprintf(bootloader.version, sizeof bootloader.version, "2.3-6BC8F45");
    const auto target = fm1_ota_preflight::assess_target(
        0x1209, 0x0001, "ota-FM-1_900",
        fm1_ota_preflight::CAPABILITY_RESCUE_LOADER, nullptr, &bootloader);
    CHECK(target.status == fm1_ota_preflight::TARGET_RESCUE_LOADER_OBSERVED);
    CHECK(fm1_ota_preflight::preparation_ready(report, target));
    official_legacy_ota::SessionConfig config;
    official_legacy_ota::Selection selection;
    CHECK(fm1_ota_preflight::select_installation(package, target, false,
                                                 &config, &selection));
    CHECK(selection.mode == official_legacy_ota::MODE_LOADER);
    CHECK(strcmp(selection.target_identity, "ota-FM-1_900") == 0);

    bootloader.kind = 2;
    const auto stage = fm1_ota_preflight::assess_target(
        0x1209, 0x0001, "ota-FM-1_900",
        fm1_ota_preflight::CAPABILITY_RESCUE_LOADER, nullptr, &bootloader);
    CHECK(stage.status == fm1_ota_preflight::TARGET_BLOCKED);
    bootloader.kind = 1;
    const auto other_loader = fm1_ota_preflight::assess_target(
        0x1209, 0x0001, "ota-FM-1_901",
        fm1_ota_preflight::CAPABILITY_RESCUE_LOADER, nullptr, &bootloader);
    CHECK(other_loader.status == fm1_ota_preflight::TARGET_BLOCKED);
    return true;
}

bool unavailable_metadata_and_stock_restore_are_specific() {
    MemoryStream open_stream = valid_package();
    fm1_ota_preflight::Workspace workspace;
    fm1_ota_preflight::PackageReport report;
    fm1_fwsc_package::Package package;
    CHECK(fm1_ota_preflight::prepare_package(open_stream, "open.fwsc", &report,
                                             &workspace, {}, &package));
    const auto target = fm1_ota_preflight::assess_target(
        0x1209, 0x0001, "FM1_OFFICIAL_OPEN", fm1_ota_preflight::CAPABILITY_VALID);
    official_legacy_ota::SessionConfig config;
    official_legacy_ota::Selection selection;
    CHECK(!fm1_ota_preflight::select_installation(package, target, false,
                                                  &config, &selection));
    CHECK(strstr(selection.reason, "build identifier") != nullptr);

    package.package_class = fm1_fwsc_package::PACKAGE_CLASS_STOCK;
    CHECK(!fm1_ota_preflight::select_installation(package, target, false,
                                                  &config, &selection));
    CHECK(strstr(selection.reason, "stock restoration") != nullptr);
    return true;
}

bool invalid_fwsc_rejected() {
    MemoryStream stream(std::vector<uint8_t>(2048, 0));
    fm1_ota_preflight::PackageReport report;
    CHECK(prepare(stream, &report));
    CHECK(report.status == fm1_ota_preflight::PACKAGE_BLOCKED);
    return true;
}

bool unsupported_package_identity_rejected() {
    MemoryStream stream = package_with_identity("SHRUB_BY_NAME_ONLY");
    fm1_ota_preflight::PackageReport report;
    CHECK(prepare(stream, &report));
    CHECK(report.status == fm1_ota_preflight::PACKAGE_BLOCKED);
    CHECK(strstr(report.reason, "identity") != nullptr);
    return true;
}

bool type_101_is_preserved_optional_data() {
    MemoryStream stream = valid_package(true);
    fm1_ota_preflight::PackageReport report;
    CHECK(prepare(stream, &report));
    CHECK(report.status == fm1_ota_preflight::PACKAGE_PREPARED_CANDIDATE);
    CHECK(report.has_opaque_type_101);
    CHECK(strstr(report.reason, "preserved") != nullptr);
    return true;
}

bool other_opaque_component_is_preserved() {
    MemoryStream stream = valid_package(false, 102);
    fm1_ota_preflight::PackageReport report;
    CHECK(prepare(stream, &report));
    CHECK(report.status == fm1_ota_preflight::PACKAGE_PREPARED_CANDIDATE);
    CHECK(report.has_other_opaque_components);
    CHECK(report.components[2].opaque_preserved);
    return true;
}

bool supported_identity_classes_and_unregistered_release() {
    for (const char *identity : {"FM1_OFFICIAL_OPEN", "FM1_COMMUNITY_42", "FM-1_8123456",
                                 "FM-1_8010602", "FM-1_8000500", "FM-1_987654"}) {
        MemoryStream stream = package_with_identity(identity);
        fm1_ota_preflight::PackageReport report;
        CHECK(prepare(stream, &report));
        CHECK(report.status == fm1_ota_preflight::PACKAGE_PREPARED_CANDIDATE);
        CHECK(strcmp(report.format_identity, identity) == 0);
    }
    CHECK(fm1_fwsc_package::classify_identity("FM1_OFFICIAL_OPEN") ==
          fm1_fwsc_package::PACKAGE_CLASS_OPEN);
    CHECK(fm1_fwsc_package::classify_identity("FM-1_8010602") ==
          fm1_fwsc_package::PACKAGE_CLASS_COMMUNITY);
    CHECK(fm1_fwsc_package::classify_identity("FM-1_8000500") ==
          fm1_fwsc_package::PACKAGE_CLASS_COMMUNITY);
    CHECK(fm1_fwsc_package::classify_identity("FM-1_8123456") ==
          fm1_fwsc_package::PACKAGE_CLASS_COMMUNITY);
    CHECK(fm1_fwsc_package::classify_identity("FM-1_015") ==
          fm1_fwsc_package::PACKAGE_CLASS_STOCK);
    return true;
}

bool ambiguous_stock_identity_is_resolved_by_hash() {
    const std::vector<Component> parts = {
        {"flash.bin", 0, std::vector<uint8_t>(16384, 0x34)},
        {"ota.bin", 100, std::vector<uint8_t>(2048, 0x56), 22},
    };
    MemoryStream stream(make_fwsc(parts, "FM-1_015"));
    fm1_fwsc_package::Workspace workspace;
    fm1_fwsc_package::Package package;
    char error[160] = {};
    CHECK(fm1_fwsc_package::prepare(stream, &package, &workspace, {}, error, sizeof error));
    CHECK(package.package_class == fm1_fwsc_package::PACKAGE_CLASS_COMMUNITY);
    CHECK(package.components[1].trimmed_padding);
    return true;
}

bool corrected_community_identities_and_padding_bounds() {
    const std::vector<Component> dub_parts = {
        {"flash.bin", 0, std::vector<uint8_t>(16384, 0x34)},
        {"ota.bin", 100, std::vector<uint8_t>(2048, 0x56), 29},
    };
    MemoryStream dub(make_fwsc(dub_parts, "FM-1_8010602"));
    fm1_ota_preflight::PackageReport report;
    CHECK(prepare(dub, &report));
    CHECK(report.status == fm1_ota_preflight::PACKAGE_PREPARED_CANDIDATE);
    CHECK(strcmp(report.package_class, "COMMUNITY") == 0);
    CHECK(report.has_trimmed_padding);

    const std::vector<Component> niagara_parts = {
        {"flash.bin", 0, std::vector<uint8_t>(16384, 0x34)},
        {"ota.bin", 100, std::vector<uint8_t>(2048, 0x56), 3},
    };
    MemoryStream niagara(make_fwsc(niagara_parts, "FM-1_8000500"));
    CHECK(prepare(niagara, &report));
    CHECK(report.status == fm1_ota_preflight::PACKAGE_PREPARED_CANDIDATE);
    CHECK(strcmp(report.package_class, "COMMUNITY") == 0);
    CHECK(report.has_trimmed_padding);

    const std::vector<Component> maximum_trimmed = {
        {"flash.bin", 0, std::vector<uint8_t>(16384, 0x34)},
        {"ota.bin", 100, std::vector<uint8_t>(2048, 0x56), 31},
    };
    MemoryStream community(make_fwsc(maximum_trimmed, "FM-1_777"));
    CHECK(prepare(community, &report));
    CHECK(report.status == fm1_ota_preflight::PACKAGE_PREPARED_CANDIDATE);
    CHECK(report.has_trimmed_padding);

    MemoryStream strict(make_fwsc(maximum_trimmed, "FM1_OFFICIAL_OPEN"));
    CHECK(prepare(strict, &report));
    CHECK(report.status == fm1_ota_preflight::PACKAGE_BLOCKED);
    CHECK(strstr(report.reason, "stored") != nullptr);

    const std::vector<Component> excessive_trimmed = {
        {"flash.bin", 0, std::vector<uint8_t>(16384, 0x34)},
        {"ota.bin", 100, std::vector<uint8_t>(2048, 0x56), 32},
    };
    MemoryStream excessive(make_fwsc(excessive_trimmed, "FM-1_777"));
    CHECK(prepare(excessive, &report));
    CHECK(report.status == fm1_ota_preflight::PACKAGE_BLOCKED);
    CHECK(strstr(report.reason, "stored") != nullptr);

    const std::vector<Component> fully_padded = {
        {"flash.bin", 0, std::vector<uint8_t>(16384, 0x34)},
        {"ota.bin", 100, std::vector<uint8_t>(2048, 0x56), 29, true},
    };
    MemoryStream padded(make_fwsc(fully_padded, "FM-1_8010602"));
    CHECK(prepare(padded, &report));
    CHECK(report.status == fm1_ota_preflight::PACKAGE_PREPARED_CANDIDATE);
    CHECK(!report.has_trimmed_padding);
    return true;
}

bool reference_logical_mapping_and_bounds() {
    MemoryStream stream = valid_package(true, 102);
    fm1_fwsc_package::Workspace workspace;
    fm1_fwsc_package::Package package;
    char error[160] = {};
    CHECK(fm1_fwsc_package::prepare(stream, &package, &workspace, {}, error, sizeof error));
    uint8_t actual[24] = {};
    CHECK(package.read(930, actual, sizeof actual));
    uint8_t expected[24] = {};
    // Pinned reference mapping: logical 930..939 is physical row 19 data
    // 38..47; logical 940 resumes at physical offset 960.
    memcpy(expected, stream.data.data() + 19 * 48 + 37, 10);
    memcpy(expected + 10, stream.data.data() + 960, 14);
    CHECK(memcmp(actual, expected, sizeof actual) == 0);
    uint8_t maximum[fm1_fwsc_package::MAX_LOGICAL_READ] = {};
    CHECK(package.read(0, maximum, sizeof maximum));
    CHECK(!package.read(0, maximum, sizeof maximum + 1));
    CHECK(!package.read(package.logical_size - 4, maximum, 8));
    stream.size--;
    CHECK(!package.read(0, maximum, 1));
    return true;
}

bool cancellation_read_failure_and_repeat_cleanup() {
    MemoryStream stream = valid_package(true, 102);
    fm1_fwsc_package::Workspace workspace;
    fm1_fwsc_package::Package package;
    fm1_fwsc_package::Options options;
    unsigned polls = 0;
    options.cancel = cancelled;
    options.cancel_context = &polls;
    char error[160] = {};
    CHECK(!fm1_fwsc_package::prepare(stream, &package, &workspace, options, error, sizeof error));
    CHECK(package.source == nullptr);
    CHECK(strstr(error, "cancelled") != nullptr);

    stream.reads = 0;
    stream.fail_at_read = 3;
    CHECK(!fm1_fwsc_package::prepare(stream, &package, &workspace, {}, error, sizeof error));
    CHECK(package.source == nullptr);

    stream.reads = 0;
    stream.fail_at_read = 0;
    CHECK(fm1_fwsc_package::prepare(stream, &package, &workspace, {}, error, sizeof error));
    const fm1pkg::Digest first = package.physical_sha256;
    CHECK(fm1_fwsc_package::prepare(stream, &package, &workspace, {}, error, sizeof error));
    CHECK(memcmp(first.bytes, package.physical_sha256.bytes, sizeof first.bytes) == 0);
    return true;
}

bool real_reference_fixtures_prepare() {
    struct Expected {
        const char *path;
        uint32_t size;
        const char *sha256;
        fm1_fwsc_package::PackageClass package_class;
        bool trimmed_padding;
    };
    static const Expected fixtures[] = {
        {".fm1pkg-imports/firmware-000001.fwsc", 610076,
         "b0446effb840740a3aa5c386ce004e79334e4f833d48d82a9eb5edbfde92ae67",
         fm1_fwsc_package::PACKAGE_CLASS_COMMUNITY, true},
        {".fm1pkg-imports/firmware-000002.fwsc", 610622,
         "3ba8541031b2973c6aec07dc91ff4d9499ae8c51658c6093c5e334e77979f668",
         fm1_fwsc_package::PACKAGE_CLASS_COMMUNITY, true},
        {".fm1pkg-imports/firmware-000003.fwsc", 610286,
         "770ea7c756088d08ac59a193f1ae78126476c3c8251a86938c837ead5ab0048a",
         fm1_fwsc_package::PACKAGE_CLASS_COMMUNITY, true},
    };
    for (const Expected &expected : fixtures) {
        FileStream stream;
        if (!stream.open(expected.path)) {
            fprintf(stderr, "REAL FIXTURE OPEN FAILED filename=%s physical_size=unavailable "
                            "stage=start error=could not open fixture\n", expected.path);
            return false;
        }
        if (stream.size != expected.size) {
            fprintf(stderr, "REAL FIXTURE SIZE FAILED filename=%s physical_size=%u "
                            "stage=start error=expected physical size %u\n",
                    expected.path, stream.size, expected.size);
            return false;
        }
        fm1_fwsc_package::Workspace workspace;
        fm1_fwsc_package::Package package;
        StageTrace trace;
        fm1_fwsc_package::Options options;
        options.checkpoint = record_stage;
        options.checkpoint_context = &trace;
        char error[160] = {};
        if (!fm1_fwsc_package::prepare(stream, &package, &workspace, options,
                                       error, sizeof error)) {
            fprintf(stderr, "REAL FIXTURE PREPARE FAILED filename=%s physical_size=%u "
                            "stage=%s error=%s\n", expected.path, stream.size,
                    fm1_fwsc_package::stage_name(trace.stage),
                    error[0] ? error : "unspecified parser failure");
            return false;
        }
        char actual[65] = {};
        digest_hex(package.physical_sha256, actual);
        CHECK(strcmp(actual, expected.sha256) == 0);
        CHECK(package.package_class == expected.package_class);
        bool has_trimmed_padding = false;
        for (uint8_t i = 0; i < package.component_count; ++i)
            has_trimmed_padding = has_trimmed_padding || package.components[i].trimmed_padding;
        CHECK(has_trimmed_padding == expected.trimmed_padding);
        CHECK(package.component_count >= 2);
        CHECK(package.application_size >= 16384);
        CHECK(package.loader_size > 0);
    }
    return true;
}

bool corruption_and_hash_consistency() {
    MemoryStream stream = valid_package();
    fm1_ota_preflight::PackageReport first;
    CHECK(prepare(stream, &first));
    stream.data.back() ^= 1;
    fm1_ota_preflight::PackageReport second;
    CHECK(prepare(stream, &second));
    CHECK(second.status == fm1_ota_preflight::PACKAGE_BLOCKED);
    CHECK(strcmp(first.package_sha256, second.package_sha256) != 0 ||
          strstr(second.reason, "CRC") != nullptr || strstr(second.reason, "integrity") != nullptr);
    return true;
}

bool target_observations_preserve_selection_boundary() {
    auto timeout = fm1_ota_preflight::assess_target(0x1209, 0x0001, "FM-1_481",
                                                    fm1_ota_preflight::CAPABILITY_TIMED_OUT);
    CHECK(timeout.status == fm1_ota_preflight::TARGET_TIMEOUT_OBSERVED);
    CHECK(timeout.identity_valid);
    CHECK(strstr(timeout.reason, "confirmation") != nullptr);
    auto tagged = fm1_ota_preflight::assess_target(0xffff, 0xffff, "FM1_OFFICIAL_OPEN",
                                                   fm1_ota_preflight::CAPABILITY_VALID);
    CHECK(tagged.status == fm1_ota_preflight::TARGET_TAGGED_OBSERVED);
    auto malformed = fm1_ota_preflight::assess_target(0x1209, 0x0001, "FM-1_999",
                                                      fm1_ota_preflight::CAPABILITY_MALFORMED);
    CHECK(malformed.status == fm1_ota_preflight::TARGET_BLOCKED);
    auto invalid = fm1_ota_preflight::assess_target(0x1209, 0x0001, "",
                                                    fm1_ota_preflight::CAPABILITY_TIMED_OUT);
    CHECK(invalid.status == fm1_ota_preflight::TARGET_BLOCKED);
    return true;
}

bool deliberate_confirmation_and_cancel() {
    using namespace fm1_ota_preflight;
    CHECK(confirm_transition(CONFIRM_REVIEW, CONFIRM_INPUT_LOCK_KEY, true) == CONFIRM_REVIEW);
    CHECK(confirm_transition(CONFIRM_REVIEW, CONFIRM_INPUT_ENTER, true) == CONFIRM_ARMED);
    CHECK(confirm_transition(CONFIRM_ARMED, CONFIRM_INPUT_LOCK_KEY, true) == CONFIRM_LOCKED);
    CHECK(confirm_transition(CONFIRM_REVIEW, CONFIRM_INPUT_ENTER, false) == CONFIRM_REVIEW);
    CHECK(confirm_transition(CONFIRM_ARMED, CONFIRM_INPUT_CANCEL, true) == CONFIRM_CANCELLED);
    return true;
}

bool hardware_remains_inaccessible() {
    CHECK(!official_legacy_ota_hardware::enabled());
    fm1_fwsc_package::Package package;
    official_legacy_ota::SessionConfig config;
    official_legacy_ota::Selection selection;
    CHECK(official_legacy_ota_hardware::run(nullptr, package, config, selection, 0, nullptr, nullptr) ==
          official_legacy_ota_transport::RESULT_INVALID_ARGUMENT);
    return true;
}

// Synthetic loader fixtures use the existing FWSC builder and real parser.
std::vector<uint8_t> loader_fixture(size_t marker_at = 0, uint32_t inner_size = 0x14000u) {
    std::vector<uint8_t> bytes(1024, 0);
    put32(bytes, 4, 0x20);
    put32(bytes, 8, static_cast<uint32_t>(bytes.size() - 32));
    bytes[12] = 0x41;
    put32(bytes, 36, inner_size);
    put32(bytes, 40, 0x01c0a800);
    if (marker_at) memcpy(bytes.data() + marker_at, "FELUCCA-LOADER-1", 16);
    put16(bytes, 32, fw::crc16_update(0, bytes.data() + 34, 30));
    put16(bytes, 2, fw::crc16_update(0, bytes.data() + 32, bytes.size() - 32));
    put16(bytes, 0, fw::crc16_update(0, bytes.data() + 2, 30));
    return bytes;
}

bool classify_fixture(std::vector<uint8_t> loader, fm1_loader_classifier::Kind expected) {
    std::vector<uint8_t> head(fw::BOOT_AREA, 0x34);
    MemoryStream stream(make_fwsc({{"flash.bin", 0, head}, {"ota.bin", 100, loader}}));
    fm1_ota_preflight::PackageReport report;
    fm1_ota_preflight::Workspace workspace;
    CHECK(fm1_ota_preflight::prepare_package(stream, "fixture.fwsc", &report, &workspace));
    CHECK(report.status == fm1_ota_preflight::PACKAGE_PREPARED_CANDIDATE);
    const auto &e = report.loader_evidence;
    CHECK(e.kind == expected);
    CHECK(e.flash_head_known);
    CHECK(e.flash_head_crc16 == fw::crc16_update(0, head.data(), head.size()));
    const auto digest = fm1pkg::sha256(head.data(), head.size());
    CHECK(memcmp(e.flash_head_sha256.bytes, digest.bytes, 32) == 0);
    CHECK(e.felucca_marker == (expected == fm1_loader_classifier::FELUCCA_MARKER));
    CHECK(!e.official_exact);
    return true;
}

bool loader_classifier_marker_bounds() {
    using namespace fm1_loader_classifier;
    CHECK(classify_fixture(loader_fixture(0x48), FELUCCA_MARKER));
    CHECK(classify_fixture(loader_fixture(0x48 + 64 - 16), FELUCCA_MARKER));
    CHECK(classify_fixture(loader_fixture(0x48 + 64 - 15), OTHER_CUSTOM));
    CHECK(classify_fixture(loader_fixture(0x48, 0x14001), OTHER_CUSTOM));
    CHECK(classify_fixture(loader_fixture(), OTHER_CUSTOM));
    auto wrong_marker = loader_fixture(0x48);
    wrong_marker[0x48 + 15] = 'X';
    put16(wrong_marker, 2, fw::crc16_update(0, wrong_marker.data() + 32, wrong_marker.size() - 32));
    put16(wrong_marker, 0, fw::crc16_update(0, wrong_marker.data() + 2, 30));
    CHECK(classify_fixture(wrong_marker, OTHER_CUSTOM));
    return true;
}

bool loader_classifier_invalid_headers_and_body() {
    using namespace fm1_loader_classifier;
    auto bytes = loader_fixture(0x48);
    bytes[0] ^= 1;
    CHECK(classify_fixture(bytes, INVALID_STRUCTURE));
    bytes = loader_fixture(0x48);
    bytes[32] ^= 1;
    CHECK(classify_fixture(bytes, INVALID_STRUCTURE));
    bytes = loader_fixture(0x48);
    bytes.back() ^= 1;
    CHECK(classify_fixture(bytes, INVALID_STRUCTURE));
    CHECK(classify_fixture(std::vector<uint8_t>(31, 0), INVALID_STRUCTURE));
    bytes = loader_fixture(0x48);
    put32(bytes, 8, 0xffffffffu);
    put16(bytes, 0, fw::crc16_update(0, bytes.data() + 2, 30));
    CHECK(classify_fixture(bytes, INVALID_STRUCTURE));
    return true;
}

bool loader_classifier_stale_and_read_failure() {
    using namespace fm1_loader_classifier;
    MemoryStream stream(make_fwsc({{"flash.bin", 0, std::vector<uint8_t>(fw::BOOT_AREA, 0x34)},
                                   {"ota.bin", 100, loader_fixture(0x48)}}));
    fm1_fwsc_package::Package package;
    fm1_fwsc_package::Workspace workspace;
    char error[160] = {};
    CHECK(fm1_fwsc_package::prepare(stream, &package, &workspace, {}, error, sizeof error));
    CHECK(classify(package).kind == FELUCCA_MARKER);
    stream.fail_at_read = stream.reads + 1;
    auto evidence = classify(package);
    CHECK(evidence.kind == UNAVAILABLE && !evidence.flash_head_known);
    stream.fail_at_read = 0;
    stream.data[package.loader_offset + 20 + 512] ^= 1;
    CHECK(classify(package).kind == UNAVAILABLE);
    ++stream.revision;
    CHECK(classify(package).kind == UNAVAILABLE);
    CHECK(classify(fm1_fwsc_package::Package{}).kind == UNAVAILABLE);
    return true;
}

bool loader_classifier_real_files(int argc, char **argv) {
    using namespace fm1_loader_classifier;
    const struct Expected {
        const char *sha;
        Kind kind;
        uint16_t head;
    } expected[] = {
        {"200939f25a28649b24d7fb8b52e01c6439dab34950b02bc2ac4bc24047e23ef9", FELUCCA_MARKER, 0xe75f},
        {"770ea7c756088d08ac59a193f1ae78126476c3c8251a86938c837ead5ab0048a", FELUCCA_MARKER, 0xe75f},
        {"3787073aa636579e3151a3310be5af5465b31a343606ca00af36ff98e89cd61a", OFFICIAL_EXACT, 0xf6ea},
        {"5f4f5604b47a275f5eac1507f6056fff0d655d6493c909257e5109c7ef305b91", OTHER_CUSTOM, 0x28b2},
    };
    CHECK(argc == 6);
    for (int i = 0; i < 4; ++i) {
        FileStream stream;
        CHECK(stream.open(argv[i + 2]));
        fm1_ota_preflight::PackageReport report;
        fm1_ota_preflight::Workspace workspace;
        CHECK(fm1_ota_preflight::prepare_package(stream, argv[i + 2], &report, &workspace));
        CHECK(report.status == fm1_ota_preflight::PACKAGE_PREPARED_CANDIDATE);
        CHECK(strcmp(report.package_sha256, expected[i].sha) == 0);
        const auto &e = report.loader_evidence;
        printf("%s: %s, head CRC=%04X, headers=%d, body=%d\n", argv[i + 2], kind_name(e.kind),
               static_cast<unsigned>(e.flash_head_crc16), e.header_checks_pass, e.body_crc_pass);
        CHECK(e.kind == expected[i].kind);
        CHECK(e.header_checks_pass && e.body_crc_pass && e.flash_head_known);
        CHECK(e.flash_head_crc16 == expected[i].head);
    }
    return true;
}

void run(const char *name, bool (*test)()) {
    if (test()) { ++passed; printf("PASS %s\n", name); }
    else { ++failed; printf("FAIL %s\n", name); }
}

}  // namespace

int main(int argc, char **argv) {
    run("loader marker window and size bounds", loader_classifier_marker_bounds);
    run("invalid loader headers and body CRC", loader_classifier_invalid_headers_and_body);
    run("stale loader evidence and failed reads", loader_classifier_stale_and_read_failure);
    if (argc > 1) {
        if (strcmp(argv[1], "--loader-only") == 0) return failed ? 1 : 0;
        if (strcmp(argv[1], "--loader-fixtures") == 0) {
            const bool ok = loader_classifier_real_files(argc, argv);
            return failed || !ok ? 1 : 0;
        }
        fprintf(stderr, "Unknown test argument\n");
        return 1;
    }
    run("valid package selection and preflight", valid_selection_and_preflight);
    run("prepared package retains source and revision", prepared_package_retains_source_and_revision);
    run("community selection and capability handoff", community_selection_and_capability_handoff);
    run("verified rescue loader direct application mode", verified_rescue_loader_selects_direct_application_mode);
    run("unavailable metadata and stock restore are specific", unavailable_metadata_and_stock_restore_are_specific);
    run("invalid FWSC rejection", invalid_fwsc_rejected);
    run("unsupported package identity rejection", unsupported_package_identity_rejected);
    run("supported identity classes and unregistered release", supported_identity_classes_and_unregistered_release);
    run("ambiguous stock identity resolved by physical hash", ambiguous_stock_identity_is_resolved_by_hash);
    run("type 101 preserved optional data", type_101_is_preserved_optional_data);
    run("other opaque component preserved", other_opaque_component_is_preserved);
    run("corrected community identities and padding bounds", corrected_community_identities_and_padding_bounds);
    run("reference logical mapping and bounds", reference_logical_mapping_and_bounds);
    run("cancellation read failure and repeat cleanup", cancellation_read_failure_and_repeat_cleanup);
    run("real reference fixtures prepare", real_reference_fixtures_prepare);
    run("hash and package consistency", corruption_and_hash_consistency);
    run("target observations preserve selection boundary", target_observations_preserve_selection_boundary);
    run("deliberate confirmation and cancellation", deliberate_confirmation_and_cancel);
    run("hardware installation inaccessible", hardware_remains_inaccessible);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}