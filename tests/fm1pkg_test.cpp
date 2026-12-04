#include "fm1pkg.h"
#include "fm1pkg_cardputer_linkage.h"
#include "fm1pkg_import.h"

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>
#include <filesystem>
#include <limits>

namespace {

static int passed;
static int failed;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                                      \
            return false;                                                                                              \
        }                                                                                                              \
    } while (0)

struct TestComponent {
    std::string name;
    uint16_t type;
    uint16_t index;
    uint32_t logical_offset;
    std::vector<uint8_t> data;
};

void put16(std::vector<uint8_t> &data, size_t at, uint16_t value) {
    data[at] = (uint8_t)value;
    data[at + 1] = (uint8_t)(value >> 8);
}

void put32(std::vector<uint8_t> &data, size_t at, uint32_t value) {
    for (size_t i = 0; i < 4; i++) data[at + i] = (uint8_t)(value >> (i * 8));
}

std::vector<uint8_t> make_fwsc(const std::vector<TestComponent> &components,
                               uint32_t logical_size, const char *identity = "TEST_FM1") {
    std::vector<uint8_t> logical(logical_size, 0xFF);
    std::vector<uint8_t> encrypted_table(components.size() * 0x50, 0);
    for (size_t i = 0; i < components.size(); i++) {
        const TestComponent &component = components[i];
        std::vector<uint8_t> entry(0x50, 0);
        put16(entry, 0, component.type);
        put16(entry, 2, component.index);
        put16(entry, 4, fw::crc16_update(0, component.data.data(), component.data.size()));
        put32(entry, 8, component.logical_offset);
        put32(entry, 12, (uint32_t)component.data.size());
        memcpy(entry.data() + 0x40, component.name.data(), component.name.size());
        fw::enc(entry.data(), entry.size(), 0xFFFF);
        memcpy(encrypted_table.data() + i * 0x50, entry.data(), entry.size());
        memcpy(logical.data() + component.logical_offset, component.data.data(), component.data.size());
    }
    memcpy(logical.data() + 0x40, encrypted_table.data(), encrypted_table.size());
    std::vector<uint8_t> header(0x40, 0);
    put16(header, 2, fw::crc16_update(0, encrypted_table.data(), encrypted_table.size()));
    put32(header, 4, logical_size);
    put16(header, 8, (uint16_t)components.size());
    put16(header, 0, fw::crc16_update(0, header.data() + 2, header.size() - 2));
    fw::enc(header.data(), header.size(), 0xFFFF);
    memcpy(logical.data(), header.data(), header.size());

    const size_t woven_blocks = 20, keep = 0x2F, block = 0x30;
    std::vector<uint8_t> physical(logical.size() + woven_blocks, 0xFF);
    size_t identity_length = strlen(identity);
    for (size_t i = 0; i < woven_blocks; i++) {
        memcpy(physical.data() + i * block, logical.data() + i * keep, keep);
        physical[i * block + keep] = i < identity_length ? (uint8_t)(identity[i] + i + 1) : 0x7D;
    }
    memcpy(physical.data() + woven_blocks * block, logical.data() + woven_blocks * keep,
           logical.size() - woven_blocks * keep);
    return physical;
}

struct Fixture {
    std::vector<uint8_t> head;
    std::vector<uint8_t> app;
    std::vector<uint8_t> ota;
    std::vector<uint8_t> fwsc;
    std::string profile_hash;
    fm1pkg::SourceProfile profile;

    Fixture() : head(0x4000), app(0x8F000), ota(96) {
        for (size_t i = 0; i < head.size(); i++) head[i] = (uint8_t)(i * 3 + 1);
        for (size_t i = 0; i < app.size(); i++) app[i] = (uint8_t)(i * 7 + 5);
        for (size_t i = 0; i < ota.size(); i++) ota[i] = (uint8_t)(0xA0 + i);
        std::vector<uint8_t> flash = head;
        flash.insert(flash.end(), app.begin(), app.end());
        const uint32_t flash_offset = 0x400;
        const uint32_t ota_offset = 0x93400;
        const uint32_t logical_size = ota_offset + ota.size();
        fwsc = make_fwsc({{"flash.bin", 0, 0, flash_offset, flash},
                          {"ota.bin", 100, 1, ota_offset, ota}}, logical_size);
        fm1pkg::MemoryStream stream(fwsc);
        fm1pkg::Digest digest;
        std::string error;
        fm1pkg::sha256_stream(stream, &digest, &error);
        profile.profile_id = "TEST.profile";
        profile.recipe_revision = 9;
        profile.expected_size = (uint32_t)fwsc.size();
        profile_hash = fm1pkg::digest_hex(digest);
        profile.expected_sha256 = profile_hash.c_str();
        profile.expected_identity = "TEST_FM1";
        profile.expected_logical_size = logical_size;
        profile.expected_woven_blocks = 20;
        profile.components = {
            {"flash.bin", 0, 0, flash_offset, (uint32_t)flash.size(),
             fw::crc16_update(0, flash.data(), flash.size())},
            {"ota.bin", 100, 1, ota_offset, (uint32_t)ota.size(),
             fw::crc16_update(0, ota.data(), ota.size())},
        };
    }
};

class TrackingStream : public fw::Stream {
public:
    explicit TrackingStream(const std::vector<uint8_t> &bytes) : bytes_(bytes) {
        size = bytes.size() <= UINT32_MAX ? (uint32_t)bytes.size() : 0;
    }

    bool read_at(uint32_t offset, uint8_t *buf, size_t length) override {
        read_count++;
        if (length > maximum_read) maximum_read = length;
        if (fail_after_reads != SIZE_MAX && read_count > fail_after_reads) return false;
        if (offset > bytes_.size() || length > bytes_.size() - offset) return false;
        memcpy(buf, bytes_.data() + offset, length);
        return true;
    }

    size_t maximum_read = 0;
    size_t read_count = 0;
    size_t fail_after_reads = SIZE_MAX;

private:
    const std::vector<uint8_t> &bytes_;
};

class ShortByteWriter : public fm1pkg::ByteWriter {
public:
    bool write(const uint8_t *, size_t length) override {
        position_ += length == 0 ? 0 : length - 1;
        return true;
    }

    uint64_t position() const override { return position_; }

private:
    uint64_t position_ = 0;
};

class FailingPackageWriter : public fm1pkg::ByteWriter {
public:
    explicit FailingPackageWriter(uint64_t fail_at) : fail_at_(fail_at) {}

    bool write(const uint8_t *data, size_t length) override {
        if (position_ > fail_at_ || length > fail_at_ - position_) return false;
        bytes.insert(bytes.end(), data, data + length);
        position_ += length;
        return true;
    }

    uint64_t position() const override { return position_; }
    std::vector<uint8_t> bytes;

private:
    uint64_t fail_at_;
    uint64_t position_ = 0;
};

fm1pkg::PackagingProfile fixture_registry_profile(Fixture &fixture);

bool build_fixture(Fixture &fixture, std::vector<uint8_t> *encoded, fm1pkg::Package *package = nullptr) {
    fm1pkg::MemoryStream stream(fixture.fwsc);
    fm1pkg::PackagingProfile profile = fixture_registry_profile(fixture);
    std::string error;
    if (!fm1pkg::build_profile_package(stream, profile, encoded, &error)) {
        fprintf(stderr, "build_profile_package: %s\n", error.c_str());
        return false;
    }
    if (package && !fm1pkg::decode_package(*encoded, package, &error)) {
        fprintf(stderr, "decode_package: %s\n", error.c_str());
        return false;
    }
    return true;
}

bool sha256_known_vector() {
    const char *text = "abc";
    fm1pkg::Digest digest = fm1pkg::sha256((const uint8_t *)text, strlen(text));
    CHECK(fm1pkg::digest_hex(digest) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    return true;
}

bool portable_streaming_range_extraction() {
    Fixture fixture;
    TrackingStream source(fixture.fwsc);
    fw::PackageContents contents;
    char fw_error[160] = {};
    CHECK(fw::inspect_components(source, &contents, fw_error, sizeof(fw_error)));
    source.maximum_read = 0;
    source.read_count = 0;

    const fw::ComponentInfo &component = contents.components[0];
    const uint32_t range_offset = 0x3F80;
    const uint32_t range_length = fm1pkg::STREAM_BUFFER_SIZE * 2 + 137;
    std::vector<uint8_t> output;
    fm1pkg::VectorByteWriter writer(&output);
    fm1pkg::StreamWorkspace workspace;
    fm1pkg::Digest digest;
    char error[128] = {};
    CHECK(fm1pkg::process_ufw_component_range(
        source, contents.ufw_woven_blocks, contents.logical_size,
        component.logical_offset, component.size, range_offset, range_length,
        &writer, &digest, &workspace, error, sizeof(error)));

    std::vector<uint8_t> expected;
    expected.insert(expected.end(), fixture.head.begin() + range_offset, fixture.head.end());
    size_t app_bytes = range_length - expected.size();
    expected.insert(expected.end(), fixture.app.begin(), fixture.app.begin() + (ptrdiff_t)app_bytes);
    CHECK(output == expected);
    CHECK(writer.position() == range_length);
    CHECK(fm1pkg::digest_equal(digest, fm1pkg::sha256(expected.data(), expected.size())));
    CHECK(source.maximum_read <= fm1pkg::STREAM_BUFFER_SIZE);
    CHECK(source.read_count == 3);
    return true;
}

bool portable_streaming_zero_length_range() {
    Fixture fixture;
    fm1pkg::MemoryStream source(fixture.fwsc);
    fw::PackageContents contents;
    char fw_error[160] = {};
    CHECK(fw::inspect_components(source, &contents, fw_error, sizeof(fw_error)));
    const fw::ComponentInfo &component = contents.components[0];
    std::vector<uint8_t> output = {0xA5};
    fm1pkg::VectorByteWriter writer(&output);
    fm1pkg::StreamWorkspace workspace;
    fm1pkg::Digest digest;
    char error[128] = {};
    CHECK(fm1pkg::process_ufw_component_range(
        source, contents.ufw_woven_blocks, contents.logical_size,
        component.logical_offset, component.size, component.size, 0,
        &writer, &digest, &workspace, error, sizeof(error)));
    CHECK(output == std::vector<uint8_t>({0xA5}));
    CHECK(writer.position() == 1);
    CHECK(fm1pkg::digest_equal(digest, fm1pkg::sha256(nullptr, 0)));
    return true;
}

bool portable_streaming_range_validation() {
    Fixture fixture;
    fm1pkg::MemoryStream source(fixture.fwsc);
    fw::PackageContents contents;
    char fw_error[160] = {};
    CHECK(fw::inspect_components(source, &contents, fw_error, sizeof(fw_error)));
    const fw::ComponentInfo &component = contents.components[0];
    fm1pkg::StreamWorkspace workspace;
    fm1pkg::Digest digest;
    char error[128] = {};

    CHECK(!fm1pkg::process_ufw_component_range(
        source, contents.ufw_woven_blocks, contents.logical_size,
        component.logical_offset, component.size, component.size, 1,
        nullptr, &digest, &workspace, error, sizeof(error)));
    CHECK(strstr(error, "outside the source component") != nullptr);

    CHECK(!fm1pkg::process_ufw_component_range(
        source, contents.ufw_woven_blocks, contents.logical_size,
        std::numeric_limits<uint32_t>::max(), 1, 1, 1,
        nullptr, &digest, &workspace, error, sizeof(error)));
    CHECK(strstr(error, "outside the logical UFW stream") != nullptr);

    source.size = std::numeric_limits<uint32_t>::max();
    CHECK(!fm1pkg::process_ufw_component_range(
        source, std::numeric_limits<uint32_t>::max(), 0,
        0, 0, 0, 0, nullptr, &digest, &workspace, error, sizeof(error)));
    CHECK(strstr(error, "invalid logical UFW layout") != nullptr);
    return true;
}

bool portable_streaming_short_read_failure() {
    Fixture fixture;
    TrackingStream source(fixture.fwsc);
    fw::PackageContents contents;
    char fw_error[160] = {};
    CHECK(fw::inspect_components(source, &contents, fw_error, sizeof(fw_error)));
    source.read_count = 0;
    source.fail_after_reads = 1;
    fm1pkg::StreamWorkspace workspace;
    fm1pkg::Digest digest;
    char error[128] = {};
    const fw::ComponentInfo &component = contents.components[0];
    CHECK(!fm1pkg::process_ufw_component_range(
        source, contents.ufw_woven_blocks, contents.logical_size,
        component.logical_offset, component.size, 0,
        fm1pkg::STREAM_BUFFER_SIZE + 1, nullptr, &digest, &workspace,
        error, sizeof(error)));
    CHECK(strstr(error, "short read") != nullptr);
    return true;
}

bool portable_streaming_short_write_failure() {
    Fixture fixture;
    fm1pkg::MemoryStream source(fixture.fwsc);
    fw::PackageContents contents;
    char fw_error[160] = {};
    CHECK(fw::inspect_components(source, &contents, fw_error, sizeof(fw_error)));
    ShortByteWriter writer;
    fm1pkg::StreamWorkspace workspace;
    fm1pkg::Digest digest;
    char error[128] = {};
    const fw::ComponentInfo &component = contents.components[0];
    CHECK(!fm1pkg::process_ufw_component_range(
        source, contents.ufw_woven_blocks, contents.logical_size,
        component.logical_offset, component.size, 0, 64,
        &writer, &digest, &workspace, error, sizeof(error)));
    CHECK(strstr(error, "short write") != nullptr);
    CHECK(writer.position() == 63);
    return true;
}

bool portable_streaming_is_deterministic() {
    Fixture fixture;
    fm1pkg::MemoryStream source(fixture.fwsc);
    fw::PackageContents contents;
    char fw_error[160] = {};
    CHECK(fw::inspect_components(source, &contents, fw_error, sizeof(fw_error)));
    const fw::ComponentInfo &component = contents.components[0];
    std::vector<uint8_t> first, second;
    fm1pkg::VectorByteWriter first_writer(&first), second_writer(&second);
    fm1pkg::StreamWorkspace workspace;
    fm1pkg::Digest first_digest, second_digest;
    char error[128] = {};
    CHECK(fm1pkg::process_ufw_component_range(
        source, contents.ufw_woven_blocks, contents.logical_size,
        component.logical_offset, component.size, 123, 5000,
        &first_writer, &first_digest, &workspace, error, sizeof(error)));
    CHECK(fm1pkg::process_ufw_component_range(
        source, contents.ufw_woven_blocks, contents.logical_size,
        component.logical_offset, component.size, 123, 5000,
        &second_writer, &second_digest, &workspace, error, sizeof(error)));
    CHECK(first == second);
    CHECK(fm1pkg::digest_equal(first_digest, second_digest));
    return true;
}

bool exact_package_recognition() {
    fm1pkg::SourceProfile profile = fm1pkg::sloop_285_profile();
    fm1pkg::Digest exact, wrong;
    CHECK(fm1pkg::digest_from_hex(profile.expected_sha256, &exact));
    wrong = exact;
    wrong.bytes[0] ^= 1;
    CHECK(fm1pkg::source_identity_matches(profile, profile.expected_size, exact));
    CHECK(!fm1pkg::source_identity_matches(profile, profile.expected_size + 1, exact));
    CHECK(!fm1pkg::source_identity_matches(profile, profile.expected_size, wrong));
    return true;
}

fm1pkg::PackagingProfile fixture_registry_profile(Fixture &fixture) {
    fm1pkg::PackagingProfile entry;
    entry.registry_schema_version = 1;
    entry.profile_schema_version = 1;
    entry.family_id = "TEST_FAMILY";
    entry.release_id = "test-release";
    entry.source = fixture.profile;
    entry.transformation = "test_split";
    entry.target_model = "TEST_TARGET";
    entry.flash_geometry = fm1pkg::FM1_FLASH_SIZE;
    entry.chip_key = 0x980F;
    entry.jedec_ids = {0x856014};
    entry.payload_rules = {
        {"device-head-reference", "comparison_data", 0, 0, 0x4000, false},
        {"application-ciphertext", "candidate_write_payload", 0, 0x4000, 0x8F000, true},
    };
    entry.operations = {
        {"compare-device-head", "compare_equal", "device-head-reference", 0, 0,
         0, 0x4000, nullptr, nullptr},
        {"candidate-application-write", "write", "application-ciphertext", 0, 0x8F000,
         0x4000, 0x8F000, nullptr, nullptr},
        {"verify-application-readback", "verify_readback", nullptr, 0, 0, 0, 0,
         "candidate-application-write", "byte_compare_and_sha256"},
    };
    entry.installation_map = {
        {"test-head", 0x00000, 0x04000, "protected"},
        {"test-application", 0x04000, 0x8F000, "candidate_write"},
        {"test-upper", 0x93000, 0x6D000, "preserve"},
    };
    entry.unresolved_requirements = {
        {"test_validation", "synthetic_test_evidence"},
    };
    entry.policy_manifest_fields = {
        {"backup.integrity_required", "true"},
        {"backup.required", "true"},
        {"backup.same_device_binding_required", "true"},
        {"backup.scope", "full_device"},
        {"backup.versioned_manifest_required", "true"},
        {"post_install.0.id", "reported-device-identity"},
        {"post_install.0.required_value", "TEST_FM1"},
        {"post_install.0.type", "device_identity_equals"},
        {"post_install.1.id", "full-flash-reconciliation"},
        {"post_install.1.type", "protected_and_preserved_regions_unchanged"},
        {"post_install.count", "2"},
        {"precondition.0.id", "device-head-equality"},
        {"precondition.0.operation", "compare-device-head"},
        {"precondition.0.required", "true"},
        {"precondition.count", "1"},
        {"recovery.prevalidated_restore_required", "true"},
        {"recovery.required", "true"},
        {"recovery.same_device_required", "true"},
        {"verification.readback.required", "true"},
        {"verification.readback.scope", "every_written_byte"},
        {"verification.unchanged_regions.required", "true"},
    };
    entry.source_package_name = "test.fwsc";
    entry.provenance_project = "TEST/project";
    entry.provenance_release = "test-release";
    entry.provenance_review_status = "synthetic_test_only";
    entry.post_install_identity = "TEST_FM1";
    entry.installation_architecture = "synthetic_test_architecture";
    entry.ota_payload_role = "synthetic_test_component";
    entry.simulation_limit = "synthetic_test_only";
    entry.builder = fm1pkg::build_profile_package;
    return entry;
}

bool registered_packaging_profiles() {
    const std::vector<fm1pkg::PackagingProfile> &registry = fm1pkg::packaging_profile_registry();
    CHECK(registry.size() == 3);
    CHECK(std::string(registry[0].family_id) == "SLOOP_FELUCCA");
    CHECK(std::string(registry[0].release_id) == "2.8.5");
    CHECK(std::string(registry[0].source.expected_sha256) ==
          "b0446effb840740a3aa5c386ce004e79334e4f833d48d82a9eb5edbfde92ae67");
    CHECK(registry[0].builder != nullptr);
    CHECK(registry[0].source.components[0].expected_crc16 == 0xDA10);
    CHECK(registry[0].source.components[1].expected_crc16 == 0x9F7A);
    CHECK(registry[0].source.components[0].manifest_size_hex);
    CHECK(!registry[0].source.components[1].manifest_size_hex);
    CHECK(registry[0].payload_rules.size() == 2);
    CHECK(registry[0].operations.size() == 3);
    CHECK(registry[0].installation_map.size() == 5);
    CHECK(registry[0].unresolved_requirements.size() == 3);
    CHECK(std::string(registry[1].family_id) == "TRANSITFM1");
    CHECK(std::string(registry[1].release_id) == "0.1.4");
    CHECK(std::string(registry[1].source.profile_id) == "transitfm1.0.1.4");
    CHECK(std::string(registry[1].source.expected_sha256) ==
          "3ba8541031b2973c6aec07dc91ff4d9499ae8c51658c6093c5e334e77979f668");
    CHECK(registry[1].source.expected_size == 610622);
    CHECK(std::string(registry[1].source.expected_identity) == "FM-1_015");
    CHECK(registry[1].source.expected_logical_size == 610602);
    CHECK(registry[1].source.components.size() == 2);
    CHECK(registry[1].source.components[1].size == 7466);
    CHECK(registry[1].source.components[0].expected_crc16 == 0x3F1E);
    CHECK(registry[1].source.components[1].expected_crc16 == 0xAEDF);
    CHECK(registry[1].source.components[0].manifest_size_hex);
    CHECK(registry[1].source.components[1].manifest_size_hex);
    CHECK(registry[1].payload_rules.size() == 2);
    CHECK(registry[1].operations.size() == 3);
    CHECK(registry[1].installation_map.size() == 5);
    CHECK(registry[1].unresolved_requirements.size() == 4);
    CHECK(std::string(registry[1].installation_architecture) ==
          "persistent_rescue_loader_boot_stub_and_commit_marker");
    CHECK(registry[1].builder != nullptr);
    CHECK(std::string(registry[2].family_id) == "FELUCCA");
    CHECK(std::string(registry[2].release_id) == "1.8.2");
    CHECK(std::string(registry[2].source.profile_id) == "felucca.1.8.2");
    CHECK(std::string(registry[2].source.expected_sha256) ==
          "770ea7c756088d08ac59a193f1ae78126476c3c8251a86938c837ead5ab0048a");
    CHECK(registry[2].source.expected_size == 610286);
    CHECK(std::string(registry[2].source.expected_identity) == "FM-1_918");
    CHECK(registry[2].source.expected_logical_size == 610266);
    CHECK(registry[2].source.expected_woven_blocks == 20);
    CHECK(registry[2].source.components.size() == 2);
    CHECK(registry[2].source.components[0].size == 0x93000);
    CHECK(registry[2].source.components[1].size == 7130);
    CHECK(registry[2].source.components[0].expected_crc16 == 0xCB11);
    CHECK(registry[2].source.components[1].expected_crc16 == 0x1AE0);
    CHECK(registry[2].source.components[0].manifest_size_hex);
    CHECK(registry[2].source.components[1].manifest_size_hex);
    CHECK(registry[2].payload_rules.size() == 2);
    CHECK(registry[2].operations.size() == 3);
    CHECK(registry[2].installation_map.size() == 3);
    CHECK(registry[2].unresolved_requirements.size() == 3);
    CHECK(std::string(registry[2].installation_architecture) ==
          "two_stage_staged_loader_with_resumable_sector_install");
    CHECK(registry[2].builder != nullptr);
    return true;
}

bool shared_registry_matches_host_profiles() {
    fm1pkg::portable::RegistryView shared = fm1pkg::portable::profile_registry();
    const std::vector<fm1pkg::PackagingProfile> &host = fm1pkg::packaging_profile_registry();
    CHECK(shared.count == host.size());
    for (size_t i = 0; i < shared.count; i++) {
        const fm1pkg::portable::Profile &left = shared.profiles[i];
        const fm1pkg::PackagingProfile &right = host[i];
        CHECK(left.registry_schema_version == right.registry_schema_version);
        CHECK(left.profile_schema_version == right.profile_schema_version);
        CHECK(std::string(left.family_id) == right.family_id);
        CHECK(std::string(left.release_id) == right.release_id);
        CHECK(std::string(left.source.profile_id) == right.source.profile_id);
        CHECK(left.source.recipe_revision == right.source.recipe_revision);
        CHECK(std::string(left.source.expected_sha256_hex) == right.source.expected_sha256);
        fm1pkg::Digest host_digest;
        CHECK(fm1pkg::digest_from_hex(right.source.expected_sha256, &host_digest));
        CHECK(fm1pkg::digest_equal(left.source.expected_sha256, host_digest));
        CHECK(left.source.expected_size == right.source.expected_size);
        CHECK(std::string(left.source.expected_identity) == right.source.expected_identity);
        CHECK(left.source.expected_logical_size == right.source.expected_logical_size);
        CHECK(left.source.expected_woven_blocks == right.source.expected_woven_blocks);
        CHECK(left.source.components.size() == right.source.components.size());
        for (size_t j = 0; j < left.source.components.size(); j++) {
            const auto &a = left.source.components[j];
            const auto &b = right.source.components[j];
            CHECK(std::string(a.name) == b.name);
            CHECK(a.type == b.type && a.index == b.index);
            CHECK(a.logical_offset == b.logical_offset && a.size == b.size);
            CHECK(a.expected_crc16 == b.expected_crc16);
            CHECK(a.manifest_size_hex == b.manifest_size_hex);
        }
        CHECK(left.jedec_ids.size() == right.jedec_ids.size());
        for (size_t j = 0; j < left.jedec_ids.size(); j++) CHECK(left.jedec_ids[j] == right.jedec_ids[j]);
        CHECK(left.payload_rules.size() == right.payload_rules.size());
        for (size_t j = 0; j < left.payload_rules.size(); j++) {
            const auto &a = left.payload_rules[j];
            const auto &b = right.payload_rules[j];
            CHECK(std::string(a.payload_id) == b.payload_id);
            CHECK(std::string(a.role) == b.role);
            CHECK(a.component_index == b.component_index);
            CHECK(a.source_offset == b.source_offset && a.length == b.length);
            CHECK(a.writable == b.writable);
        }
        CHECK(left.operations.size() == right.operations.size());
        for (size_t j = 0; j < left.operations.size(); j++) {
            const auto &a = left.operations[j];
            const auto &b = right.operations[j];
            CHECK(std::string(a.id) == b.id && std::string(a.type) == b.type);
            CHECK((a.payload_id == nullptr) == (b.payload_id == nullptr));
            if (a.payload_id) CHECK(std::string(a.payload_id) == b.payload_id);
            CHECK(a.source_start == b.source_start && a.source_length == b.source_length);
            CHECK(a.destination_start == b.destination_start &&
                  a.destination_length == b.destination_length);
            CHECK((a.target_operation == nullptr) == (b.target_operation == nullptr));
            if (a.target_operation) CHECK(std::string(a.target_operation) == b.target_operation);
            CHECK((a.method == nullptr) == (b.method == nullptr));
            if (a.method) CHECK(std::string(a.method) == b.method);
        }
        CHECK(left.installation_map.size() == right.installation_map.size());
        for (size_t j = 0; j < left.installation_map.size(); j++) {
            const auto &a = left.installation_map[j];
            const auto &b = right.installation_map[j];
            CHECK(std::string(a.id) == b.id && std::string(a.policy) == b.policy);
            CHECK(a.start == b.start && a.length == b.length);
        }
        CHECK(left.unresolved_requirements.size() == right.unresolved_requirements.size());
        for (size_t j = 0; j < left.unresolved_requirements.size(); j++) {
            CHECK(std::string(left.unresolved_requirements[j].id) ==
                  right.unresolved_requirements[j].id);
            CHECK(std::string(left.unresolved_requirements[j].required_evidence) ==
                  right.unresolved_requirements[j].required_evidence);
        }
        CHECK(left.policy_manifest_fields.size() == right.policy_manifest_fields.size());
        for (size_t j = 0; j < left.policy_manifest_fields.size(); j++) {
            CHECK(std::string(left.policy_manifest_fields[j].key) == right.policy_manifest_fields[j].key);
            CHECK(std::string(left.policy_manifest_fields[j].value) == right.policy_manifest_fields[j].value);
        }
        CHECK(std::string(left.source_package_name) == right.source_package_name);
        CHECK(std::string(left.provenance_project) == right.provenance_project);
        CHECK(std::string(left.provenance_release) == right.provenance_release);
        CHECK(std::string(left.provenance_review_status) == right.provenance_review_status);
        CHECK(std::string(left.post_install_identity) == right.post_install_identity);
        CHECK((left.installation_architecture == nullptr) == (right.installation_architecture == nullptr));
        if (left.installation_architecture)
            CHECK(std::string(left.installation_architecture) == right.installation_architecture);
        CHECK((left.ota_payload_role == nullptr) == (right.ota_payload_role == nullptr));
        if (left.ota_payload_role) CHECK(std::string(left.ota_payload_role) == right.ota_payload_role);
        CHECK((left.simulation_limit == nullptr) == (right.simulation_limit == nullptr));
        if (left.simulation_limit) CHECK(std::string(left.simulation_limit) == right.simulation_limit);
        CHECK(left.offline_packaging_available == (right.builder != nullptr));
    }
    return true;
}

bool cardputer_linkage_exposes_real_shared_entry_points() {
    const fm1pkg::cardputer::LinkageIntegration &integration =
        fm1pkg::cardputer::CARDPUTER_LINKAGE_INTEGRATION;
    CHECK(integration.registry == &fm1pkg::portable::profile_registry);
    CHECK(integration.recognise ==
          static_cast<fm1pkg::cardputer::RecognitionEntryPoint>(
              &fm1pkg::portable::recognise_firmware));
    CHECK(integration.build == &fm1pkg::portable::build_package);

    const fm1pkg::portable::RegistryView registry = integration.registry();
    CHECK(registry.count == 3);
    CHECK(std::string(registry.profiles[0].source.profile_id) == "sloop.felucca.2.8.5");
    CHECK(std::string(registry.profiles[0].family_id) == "SLOOP_FELUCCA");
    CHECK(registry.profiles[0].source.expected_size == 610076);
    CHECK(std::string(registry.profiles[1].source.profile_id) == "transitfm1.0.1.4");
    CHECK(std::string(registry.profiles[1].family_id) == "TRANSITFM1");
    CHECK(registry.profiles[1].source.expected_size == 610622);
    CHECK(std::string(registry.profiles[2].source.profile_id) == "felucca.1.8.2");
    CHECK(std::string(registry.profiles[2].family_id) == "FELUCCA");
    CHECK(registry.profiles[2].source.expected_size == 610286);

    Fixture fixture;
    const std::vector<uint8_t> original = fixture.fwsc;
    TrackingStream through_integration(fixture.fwsc);
    fm1pkg::StreamWorkspace integration_workspace;
    fm1pkg::portable::RecognitionReport integration_report;
    char integration_error[fm1pkg::portable::MAX_INSPECTION_ERROR] = {};
    CHECK(integration.recognise(through_integration, &integration_report,
                                &integration_workspace, integration_error,
                                sizeof(integration_error)));

    TrackingStream direct(fixture.fwsc);
    fm1pkg::StreamWorkspace direct_workspace;
    fm1pkg::portable::RecognitionReport direct_report;
    char direct_error[fm1pkg::portable::MAX_INSPECTION_ERROR] = {};
    CHECK(fm1pkg::portable::recognise_firmware(direct, &direct_report,
                                                &direct_workspace, direct_error,
                                                sizeof(direct_error)));
    CHECK(integration_report.level == direct_report.level);
    CHECK(integration_report.inspection == direct_report.inspection);
    CHECK(integration_report.selected_profile == direct_report.selected_profile);
    CHECK(integration_report.evidence.count == direct_report.evidence.count);
    CHECK(integration_report.discrepancies.count == direct_report.discrepancies.count);
    CHECK(through_integration.read_count > 0);
    CHECK(through_integration.maximum_read <= fm1pkg::STREAM_BUFFER_SIZE);
    CHECK(fixture.fwsc == original);
    return true;
}

bool portable_recognition_is_bounded_and_deterministic() {
    Fixture fixture;
    fm1pkg::Digest expected;
    CHECK(fm1pkg::digest_from_hex(fixture.profile.expected_sha256, &expected));
    fm1pkg::portable::ComponentExpectation components[2] = {
        {"flash.bin", 0, 0, 0x400, 0x93000, fixture.profile.components[0].expected_crc16, true},
        {"ota.bin", 100, 1, 0x93400, (uint32_t)fixture.ota.size(),
         fixture.profile.components[1].expected_crc16, true},
    };
    fm1pkg::portable::Profile profile = {};
    profile.family_id = "TEST_FAMILY";
    profile.release_id = "test-release";
    profile.source = {"TEST.profile", 9, fixture.profile.expected_sha256, expected,
                      fixture.profile.expected_size, "TEST_FM1",
                      fixture.profile.expected_logical_size, 20, {components, 2}};
    profile.offline_packaging_available = true;
    TrackingStream source(fixture.fwsc);
    fm1pkg::StreamWorkspace workspace;
    fm1pkg::portable::RecognitionReport first, second;
    char error[160] = {};
    CHECK(fm1pkg::portable::recognise_firmware(source, {&profile, 1}, &first,
                                                &workspace, error, sizeof(error)));
    CHECK(first.level == fm1pkg::portable::RECOGNITION_EXACT_MATCH);
    CHECK(first.selected_profile == &profile);
    CHECK(source.maximum_read <= fm1pkg::STREAM_BUFFER_SIZE);
    source.maximum_read = 0;
    source.read_count = 0;
    CHECK(fm1pkg::portable::recognise_firmware(source, {&profile, 1}, &second,
                                                &workspace, error, sizeof(error)));
    CHECK(second.level == first.level);
    CHECK(second.inspection == first.inspection);
    CHECK(fm1pkg::digest_equal(second.sha256, first.sha256));
    CHECK(second.evidence.count == first.evidence.count);
    for (uint8_t i = 0; i < first.evidence.count; i++)
        CHECK(second.evidence.items[i] == first.evidence.items[i]);
    CHECK(!first.evidence.truncated && !first.discrepancies.truncated);
    CHECK(first.evidence.count <= fm1pkg::portable::MAX_REPORT_EVIDENCE);
    CHECK(first.discrepancies.count <= fm1pkg::portable::MAX_REPORT_DISCREPANCIES);
    CHECK(source.maximum_read <= fm1pkg::STREAM_BUFFER_SIZE);
    return true;
}

bool portable_registry_capacity_and_conflict_fail_closed() {
    Fixture fixture;
    TrackingStream source(fixture.fwsc);
    fm1pkg::StreamWorkspace workspace;
    fm1pkg::portable::RecognitionReport report;
    char error[160] = {};
    CHECK(!fm1pkg::portable::recognise_firmware(
        source, {nullptr, fm1pkg::portable::PROFILE_REGISTRY_CAPACITY + 1},
        &report, &workspace, error, sizeof(error)));
    CHECK(source.read_count == 0);
    CHECK(report.discrepancies.count == 1);
    CHECK(report.discrepancies.items[0] == fm1pkg::portable::REPORT_CAPACITY_EXCEEDED);

    fm1pkg::Digest expected;
    CHECK(fm1pkg::digest_from_hex(fixture.profile.expected_sha256, &expected));
    fm1pkg::portable::ComponentExpectation components[2] = {
        {"flash.bin", 0, 0, 0x400, 0x93000, fixture.profile.components[0].expected_crc16, true},
        {"ota.bin", 100, 1, 0x93400, (uint32_t)fixture.ota.size(),
         fixture.profile.components[1].expected_crc16, true},
    };
    fm1pkg::portable::Profile profiles[2] = {};
    for (size_t i = 0; i < 2; i++) {
        profiles[i].family_id = i == 0 ? "FAMILY_A" : "FAMILY_B";
        profiles[i].release_id = "test-release";
        profiles[i].source = {i == 0 ? "test.a" : "test.b", 1,
                              fixture.profile.expected_sha256, expected,
                              fixture.profile.expected_size, "TEST_FM1",
                              fixture.profile.expected_logical_size, 20, {components, 2}};
        profiles[i].offline_packaging_available = true;
    }
    source.read_count = 0;
    CHECK(fm1pkg::portable::recognise_firmware(source, {profiles, 2}, &report,
                                                &workspace, error, sizeof(error)));
    CHECK(report.level == fm1pkg::portable::RECOGNITION_UNKNOWN);
    CHECK(report.selected_profile == nullptr);
    CHECK(report.discrepancies.count == 1);
    CHECK(report.discrepancies.items[0] == fm1pkg::portable::REPORT_AMBIGUOUS_EXACT_PROFILES);
    return true;
}

bool portable_recognition_mismatch_matrix() {
    Fixture fixture;
    fm1pkg::Digest expected;
    CHECK(fm1pkg::digest_from_hex(fixture.profile.expected_sha256, &expected));
    fm1pkg::portable::ComponentExpectation components[2] = {
        {"flash.bin", 0, 0, 0x400, 0x93000, fixture.profile.components[0].expected_crc16, true},
        {"ota.bin", 100, 1, 0x93400, (uint32_t)fixture.ota.size(),
         fixture.profile.components[1].expected_crc16, true},
    };
    fm1pkg::portable::Profile profile = {};
    profile.family_id = "TEST_FAMILY";
    profile.release_id = "test-release";
    profile.source = {"TEST.profile", 9, fixture.profile.expected_sha256, expected,
                      fixture.profile.expected_size + 1, "TEST_FM1",
                      fixture.profile.expected_logical_size, 20, {components, 2}};
    profile.offline_packaging_available = true;
    fm1pkg::MemoryStream source(fixture.fwsc);
    fm1pkg::StreamWorkspace workspace;
    fm1pkg::portable::RecognitionReport report;
    char error[160] = {};
    CHECK(fm1pkg::portable::recognise_firmware(source, {&profile, 1}, &report,
                                                &workspace, error, sizeof(error)));
    CHECK(report.level == fm1pkg::portable::RECOGNITION_EXACT_LAYOUT_CANDIDATE);

    profile.source.expected_identity = "OTHER_IDENTITY";
    CHECK(fm1pkg::portable::recognise_firmware(source, {&profile, 1}, &report,
                                                &workspace, error, sizeof(error)));
    CHECK(report.level == fm1pkg::portable::RECOGNITION_SHARED_ARCHITECTURE_EVIDENCE);

    profile.source.expected_identity = "TEST_FM1";
    components[1].expected_crc16 ^= 1;
    CHECK(fm1pkg::portable::recognise_firmware(source, {&profile, 1}, &report,
                                                &workspace, error, sizeof(error)));
    CHECK(report.level == fm1pkg::portable::RECOGNITION_SHARED_ARCHITECTURE_EVIDENCE);

    components[1].name = "other.bin";
    CHECK(fm1pkg::portable::recognise_firmware(source, {&profile, 1}, &report,
                                                &workspace, error, sizeof(error)));
    CHECK(report.level == fm1pkg::portable::RECOGNITION_UNKNOWN);

    const fm1pkg::portable::Profile *sloop =
        fm1pkg::portable::find_profile("sloop.felucca.2.8.5");
    const fm1pkg::portable::Profile *felucca =
        fm1pkg::portable::find_profile("felucca.1.8.2");
    CHECK(sloop && felucca);
    CHECK(!fm1pkg::portable::source_identity_matches(
        felucca->source, sloop->source.expected_size, sloop->source.expected_sha256));
    return true;
}

bool transit_identity_does_not_imply_exact_match() {
    Fixture fixture;
    std::vector<uint8_t> flash = fixture.head;
    flash.insert(flash.end(), fixture.app.begin(), fixture.app.end());
    std::vector<uint8_t> same_identity = make_fwsc(
        {{"flash.bin", 0, 0, 0x400, flash}, {"ota.bin", 100, 1, 0x93400, fixture.ota}},
        0x93400 + (uint32_t)fixture.ota.size(), "FM-1_015");
    fm1pkg::MemoryStream source(same_identity);
    fm1pkg::RecognitionReport report;
    std::string error;
    CHECK(fm1pkg::recognise_firmware(source, &report, &error));
    CHECK(report.level == fm1pkg::RECOGNITION_UNKNOWN);
    CHECK(report.inspection == fm1pkg::INSPECTION_VALID_FWSC);
    CHECK(report.family_id.empty());
    CHECK(report.profile_id.empty());
    return true;
}

bool exact_recognition_with_registered_profile() {
    Fixture fixture;
    std::vector<fm1pkg::PackagingProfile> registry = {fixture_registry_profile(fixture)};
    fm1pkg::MemoryStream source(fixture.fwsc);
    fm1pkg::RecognitionReport report;
    std::string error;
    CHECK(fm1pkg::recognise_firmware(source, registry, &report, &error));
    CHECK(report.level == fm1pkg::RECOGNITION_EXACT_MATCH);
    CHECK(report.inspection == fm1pkg::INSPECTION_VALID_FWSC);
    CHECK(report.family_id == "TEST_FAMILY");
    CHECK(report.release_id == "test-release");
    CHECK(report.profile_id == "TEST.profile");
    return true;
}

bool exact_layout_candidate_without_authorisation() {
    Fixture original;
    std::vector<fm1pkg::PackagingProfile> registry = {fixture_registry_profile(original)};
    registry[0].source.expected_sha256 =
        "0000000000000000000000000000000000000000000000000000000000000001";
    fm1pkg::MemoryStream source(original.fwsc);
    fm1pkg::RecognitionReport report;
    std::string error;
    CHECK(fm1pkg::recognise_firmware(source, registry, &report, &error));
    CHECK(report.level == fm1pkg::RECOGNITION_EXACT_LAYOUT_CANDIDATE);
    CHECK(report.family_id == "TEST_FAMILY");
    CHECK(report.release_id.empty());
    CHECK(report.profile_id.empty());
    CHECK(!report.discrepancies.empty());
    return true;
}

bool shared_architecture_without_authorisation() {
    Fixture original;
    std::vector<fm1pkg::PackagingProfile> registry = {fixture_registry_profile(original)};
    std::vector<uint8_t> changed_ota = original.ota;
    changed_ota[0] ^= 1;
    std::vector<uint8_t> flash = original.head;
    flash.insert(flash.end(), original.app.begin(), original.app.end());
    std::vector<uint8_t> changed = make_fwsc({{"flash.bin", 0, 0, 0x400, flash},
                                              {"ota.bin", 100, 1, 0x93400, changed_ota}},
                                             0x93400 + (uint32_t)changed_ota.size());
    fm1pkg::MemoryStream source(changed);
    fm1pkg::RecognitionReport report;
    std::string error;
    CHECK(fm1pkg::recognise_firmware(source, registry, &report, &error));
    CHECK(report.level == fm1pkg::RECOGNITION_SHARED_ARCHITECTURE_EVIDENCE);
    CHECK(report.family_id.empty());
    CHECK(report.release_id.empty());
    CHECK(report.profile_id.empty());
    CHECK(!report.discrepancies.empty());
    return true;
}

bool expected_component_crc_rejected() {
    Fixture fixture;
    fixture.profile.components[1].expected_crc16 ^= 1;
    fm1pkg::MemoryStream stream(fixture.fwsc);
    fm1pkg::PackagingProfile profile = fixture_registry_profile(fixture);
    std::vector<uint8_t> encoded;
    std::string error;
    CHECK(!fm1pkg::build_profile_package(stream, profile, &encoded, &error));
    return true;
}

bool altered_layout_is_unknown() {
    Fixture fixture;
    std::vector<fm1pkg::PackagingProfile> registry = {fixture_registry_profile(fixture)};
    std::vector<uint8_t> changed = make_fwsc({{"other.bin", 7, 2, 0x400, fixture.head}},
                                             0x400 + (uint32_t)fixture.head.size(), "OTHER_FIRMWARE");
    fm1pkg::MemoryStream source(changed);
    fm1pkg::RecognitionReport report;
    std::string error;
    CHECK(fm1pkg::recognise_firmware(source, registry, &report, &error));
    CHECK(report.level == fm1pkg::RECOGNITION_UNKNOWN);
    CHECK(report.inspection == fm1pkg::INSPECTION_VALID_FWSC);
    return true;
}

bool corrupted_and_unsupported_recognition() {
    Fixture fixture;
    fixture.fwsc.back() ^= 1;
    fm1pkg::MemoryStream corrupted(fixture.fwsc);
    fm1pkg::RecognitionReport damaged_report;
    std::string error;
    CHECK(fm1pkg::recognise_firmware(corrupted, &damaged_report, &error));
    CHECK(damaged_report.level == fm1pkg::RECOGNITION_UNKNOWN);
    CHECK(damaged_report.inspection == fm1pkg::INSPECTION_CORRUPTED_OR_MALFORMED);

    std::vector<uint8_t> random(123, 0xA5);
    fm1pkg::MemoryStream unsupported(random);
    fm1pkg::RecognitionReport unsupported_report;
    CHECK(fm1pkg::recognise_firmware(unsupported, &unsupported_report, &error));
    CHECK(unsupported_report.level == fm1pkg::RECOGNITION_UNKNOWN);
    CHECK(unsupported_report.inspection == fm1pkg::INSPECTION_UNSUPPORTED);
    return true;
}

class FailingDownloader : public fm1pkg::Downloader {
public:
    bool download(const std::string &, const std::string &,
                  const fm1pkg::DownloadLimits &, std::string *error) override {
        if (error) *error = "synthetic download failure";
        return false;
    }
};

class BytesDownloader : public fm1pkg::Downloader {
public:
    explicit BytesDownloader(std::vector<uint8_t> bytes) : bytes_(std::move(bytes)) {}
    bool download(const std::string &, const std::string &destination,
                  const fm1pkg::DownloadLimits &, std::string *error) override {
        return fm1pkg::write_file(destination.c_str(), bytes_, error);
    }
private:
    std::vector<uint8_t> bytes_;
};

bool safe_url_policy_and_curl_arguments() {
    std::string error;
    CHECK(fm1pkg::validate_https_url("https://example.test/firmware.fwsc", &error));
    CHECK(!fm1pkg::validate_https_url("http://example.test/firmware.fwsc", &error));
    CHECK(!fm1pkg::validate_https_url("file:///tmp/firmware.fwsc", &error));
    CHECK(!fm1pkg::validate_https_url("https://user@example.test/firmware.fwsc", &error));
    CHECK(fm1pkg::redirect_scheme_allowed("https"));
    CHECK(!fm1pkg::redirect_scheme_allowed("http"));
    CHECK(!fm1pkg::redirect_scheme_allowed("file"));
    fm1pkg::DownloadLimits limits;
    std::vector<std::string> arguments = fm1pkg::curl_arguments(
        "https://example.test/firmware.fwsc", "/ignored/output", limits);
    bool found_initial = false, found_redirect = false, found_size = false;
    for (size_t i = 0; i + 1 < arguments.size(); i++) {
        if (arguments[i] == "--proto" && arguments[i + 1] == "=https") found_initial = true;
        if (arguments[i] == "--proto-redir" && arguments[i + 1] == "=https") found_redirect = true;
        if (arguments[i] == "--max-filesize") found_size = true;
    }
    CHECK(found_initial && found_redirect && found_size);
    return true;
}

bool download_failure_is_reported() {
    FailingDownloader downloader;
    fm1pkg::ImportResult result;
    fm1pkg::DownloadLimits limits;
    std::string error;
    CHECK(!fm1pkg::import_url("https://example.test/firmware.fwsc",
                              ".fm1pkg-test-download-failure", "", downloader,
                              limits, &result, &error));
    CHECK(error == "synthetic download failure");
    return true;
}

bool corrupted_download_is_inspection_only() {
    Fixture fixture;
    fixture.fwsc.back() ^= 1;
    BytesDownloader downloader(fixture.fwsc);
    const std::string directory = ".fm1pkg-test-corrupted-download";
    std::filesystem::remove_all(directory);
    fm1pkg::ImportResult result;
    fm1pkg::DownloadLimits limits;
    std::string error;
    CHECK(fm1pkg::import_url("https://example.test/corrupted.fwsc", directory, "",
                             downloader, limits, &result, &error));
    CHECK(result.recognition.inspection == fm1pkg::INSPECTION_CORRUPTED_OR_MALFORMED);
    CHECK(result.recognition.level == fm1pkg::RECOGNITION_UNKNOWN);
    CHECK(!result.package_created);
    std::filesystem::remove_all(directory);
    return true;
}

bool incorrect_source_hash_rejected() {
    Fixture fixture;
    fixture.profile.expected_sha256 = "0000000000000000000000000000000000000000000000000000000000000001";
    fm1pkg::MemoryStream stream(fixture.fwsc);
    fm1pkg::PackagingProfile profile = fixture_registry_profile(fixture);
    std::vector<uint8_t> encoded;
    std::string error;
    CHECK(!fm1pkg::build_profile_package(stream, profile, &encoded, &error));
    return true;
}

bool corrupted_input_rejected() {
    Fixture fixture;
    fixture.fwsc.back() ^= 1;
    fm1pkg::MemoryStream changed(fixture.fwsc);
    fm1pkg::Digest digest;
    std::string error;
    CHECK(fm1pkg::sha256_stream(changed, &digest, &error));
    std::string changed_hash = fm1pkg::digest_hex(digest);
    fixture.profile.expected_sha256 = changed_hash.c_str();
    fm1pkg::PackagingProfile profile = fixture_registry_profile(fixture);
    std::vector<uint8_t> encoded;
    CHECK(!fm1pkg::build_profile_package(changed, profile, &encoded, &error));
    return true;
}

bool incorrect_component_boundary_rejected() {
    Fixture fixture;
    fixture.profile.components[1].logical_offset++;
    fm1pkg::MemoryStream stream(fixture.fwsc);
    fm1pkg::PackagingProfile profile = fixture_registry_profile(fixture);
    std::vector<uint8_t> encoded;
    std::string error;
    CHECK(!fm1pkg::build_profile_package(stream, profile, &encoded, &error));
    return true;
}

bool correct_payload_extraction() {
    Fixture fixture;
    std::vector<uint8_t> encoded;
    fm1pkg::Package package;
    CHECK(build_fixture(fixture, &encoded, &package));
    CHECK(package.payloads.size() == 2);
    CHECK(package.payloads[0].data == fixture.head);
    CHECK(!package.payloads[0].writable);
    CHECK(package.payloads[1].data == fixture.app);
    CHECK(package.payloads[1].writable);
    return true;
}

bool manifest_validation() {
    Fixture fixture;
    std::vector<uint8_t> encoded;
    fm1pkg::Package package;
    CHECK(build_fixture(fixture, &encoded, &package));
    std::string error;
    CHECK(fm1pkg::validate_manifest(package.manifest, package.payloads, &error));
    CHECK(*package.manifest.find("authorization.live_flashing") == "denied");
    CHECK(*package.manifest.find("unresolved.0.blocking") == "true");
    CHECK(*package.manifest.find("operation.0.type") == "compare_equal");
    CHECK(*package.manifest.find("operation.1.type") == "write");
    CHECK(*package.manifest.find("firmware.family") == "TEST_FAMILY");
    CHECK(*package.manifest.find("source.package_name") == "test.fwsc");
    return true;
}

bool deterministic_output() {
    Fixture fixture;
    std::vector<uint8_t> first, second;
    CHECK(build_fixture(fixture, &first));
    CHECK(build_fixture(fixture, &second));
    CHECK(first == second);
    return true;
}

bool portable_package_builder_behaviour() {
    Fixture fixture;
    fm1pkg::PackagingProfile host = fixture_registry_profile(fixture);
    fm1pkg::Digest expected;
    CHECK(fm1pkg::digest_from_hex(host.source.expected_sha256, &expected));
    fm1pkg::portable::ComponentExpectation components[2];
    fm1pkg::portable::PayloadRule payloads[2];
    fm1pkg::portable::Operation operations[3];
    fm1pkg::portable::Region regions[3];
    fm1pkg::portable::Requirement requirements[1];
    fm1pkg::portable::Field fields[21];
    uint32_t jedec_ids[1] = {host.jedec_ids[0]};
    for (size_t i = 0; i < 2; i++) {
        const auto &component = host.source.components[i];
        components[i] = {component.name, component.type, component.index,
                         component.logical_offset, component.size,
                         component.expected_crc16, component.manifest_size_hex};
        const auto &payload = host.payload_rules[i];
        payloads[i] = {payload.payload_id, payload.role, payload.component_index,
                       payload.source_offset, payload.length, payload.writable};
    }
    for (size_t i = 0; i < 3; i++) {
        const auto &operation = host.operations[i];
        operations[i] = {operation.id, operation.type, operation.payload_id,
                         operation.source_start, operation.source_length,
                         operation.destination_start, operation.destination_length,
                         operation.target_operation, operation.method};
        const auto &region = host.installation_map[i];
        regions[i] = {region.id, region.start, region.length, region.policy};
    }
    requirements[0] = {host.unresolved_requirements[0].id,
                       host.unresolved_requirements[0].required_evidence};
    CHECK(host.policy_manifest_fields.size() == 21);
    for (size_t i = 0; i < 21; i++)
        fields[i] = {host.policy_manifest_fields[i].key, host.policy_manifest_fields[i].value};
    fm1pkg::portable::Profile profile = {};
    profile.registry_schema_version = host.registry_schema_version;
    profile.profile_schema_version = host.profile_schema_version;
    profile.family_id = host.family_id;
    profile.release_id = host.release_id;
    profile.source = {host.source.profile_id, host.source.recipe_revision,
                      host.source.expected_sha256, expected, host.source.expected_size,
                      host.source.expected_identity, host.source.expected_logical_size,
                      host.source.expected_woven_blocks, {components, 2}};
    profile.transformation = host.transformation;
    profile.target_model = host.target_model;
    profile.flash_geometry = host.flash_geometry;
    profile.chip_key = host.chip_key;
    profile.jedec_ids = {jedec_ids, 1};
    profile.payload_rules = {payloads, 2};
    profile.operations = {operations, 3};
    profile.installation_map = {regions, 3};
    profile.unresolved_requirements = {requirements, 1};
    profile.policy_manifest_fields = {fields, 21};
    profile.source_package_name = host.source_package_name;
    profile.provenance_project = host.provenance_project;
    profile.provenance_release = host.provenance_release;
    profile.provenance_review_status = host.provenance_review_status;
    profile.post_install_identity = host.post_install_identity;
    profile.installation_architecture = host.installation_architecture;
    profile.ota_payload_role = host.ota_payload_role;
    profile.simulation_limit = host.simulation_limit;
    profile.offline_packaging_available = true;

    std::vector<uint8_t> legacy;
    std::string host_error;
    fm1pkg::MemoryStream legacy_source(fixture.fwsc);
    CHECK(fm1pkg::build_profile_package_legacy(legacy_source, host, &legacy, &host_error));
    TrackingStream source(fixture.fwsc);
    fm1pkg::portable::PackageBuilderWorkspace workspace;
    fm1pkg::portable::PackageBuildPlan first_plan;
    char error[fm1pkg::portable::PACKAGE_ERROR_SIZE] = {};
    CHECK(fm1pkg::portable::prepare_package(source, profile, &first_plan,
                                             &workspace, error, sizeof(error)));
    CHECK(first_plan.prepared);
    CHECK(first_plan.total_size == legacy.size());
    CHECK(source.maximum_read <= fm1pkg::STREAM_BUFFER_SIZE);

    std::vector<uint8_t> generated;
    fm1pkg::VectorByteWriter writer(&generated);
    CHECK(fm1pkg::portable::write_prepared_package(source, first_plan, &workspace,
                                                    &writer, first_plan.total_size,
                                                    error, sizeof(error)));
    CHECK(writer.position() == first_plan.total_size);
    CHECK(generated == legacy);

    std::vector<uint8_t> second;
    fm1pkg::VectorByteWriter second_writer(&second);
    fm1pkg::portable::PackageBuildPlan second_plan;
    CHECK(fm1pkg::portable::build_package(source, profile, &second_writer, UINT32_MAX,
                                           &second_plan, &workspace, error, sizeof(error)));
    CHECK(second == generated);
    CHECK(second_plan.manifest_size == first_plan.manifest_size);
    CHECK(second_plan.total_size == first_plan.total_size);
    CHECK(fm1pkg::digest_equal(second_plan.manifest_sha256, first_plan.manifest_sha256));

    std::vector<uint8_t> stale_output;
    fm1pkg::VectorByteWriter stale_writer(&stale_output);
    CHECK(!fm1pkg::portable::write_prepared_package(source, first_plan, &workspace,
                                                     &stale_writer, first_plan.total_size,
                                                     error, sizeof(error)));
    CHECK(stale_output.empty());
    CHECK(strstr(error, "not prepared") != nullptr);

    std::vector<uint8_t> nonzero_output = {0xA5};
    fm1pkg::VectorByteWriter nonzero_writer(&nonzero_output);
    CHECK(!fm1pkg::portable::write_prepared_package(source, second_plan, &workspace,
                                                     &nonzero_writer, second_plan.total_size,
                                                     error, sizeof(error)));
    CHECK(nonzero_output == std::vector<uint8_t>({0xA5}));
    CHECK(strstr(error, "position zero") != nullptr);

    ShortByteWriter position_mismatch_writer;
    CHECK(!fm1pkg::portable::write_prepared_package(
        source, second_plan, &workspace, &position_mismatch_writer,
        second_plan.total_size, error, sizeof(error)));
    CHECK(position_mismatch_writer.position() == 67);
    CHECK(strstr(error, "position mismatch") != nullptr);

    std::vector<uint8_t> too_small;
    fm1pkg::VectorByteWriter too_small_writer(&too_small);
    CHECK(!fm1pkg::portable::write_prepared_package(source, second_plan, &workspace,
                                                     &too_small_writer, first_plan.total_size - 1,
                                                     error, sizeof(error)));
    CHECK(too_small.empty());
    FailingPackageWriter failing(first_plan.data_offset + 100);
    CHECK(!fm1pkg::portable::write_prepared_package(source, second_plan, &workspace,
                                                     &failing, first_plan.total_size,
                                                     error, sizeof(error)));
    CHECK(failing.position() > 0);
    CHECK(strstr(error, "partial package output") != nullptr);

    TrackingStream read_failure_source(fixture.fwsc);
    fm1pkg::portable::PackageBuilderWorkspace read_failure_workspace;
    fm1pkg::portable::PackageBuildPlan read_failure_plan;
    CHECK(fm1pkg::portable::prepare_package(read_failure_source, profile, &read_failure_plan,
                                             &read_failure_workspace, error, sizeof(error)));
    const size_t complete_hash_reads =
        (read_failure_source.size + fm1pkg::STREAM_BUFFER_SIZE - 1) /
        fm1pkg::STREAM_BUFFER_SIZE;
    read_failure_source.fail_after_reads = read_failure_source.read_count + complete_hash_reads;
    FailingPackageWriter read_failure_writer(read_failure_plan.total_size);
    CHECK(!fm1pkg::portable::write_prepared_package(
        read_failure_source, read_failure_plan, &read_failure_workspace,
        &read_failure_writer, read_failure_plan.total_size, error, sizeof(error)));
    CHECK(read_failure_writer.position() == read_failure_plan.data_offset);
    CHECK(strstr(error, "partial package output") != nullptr);
    CHECK(strstr(error, "short read") != nullptr);

    std::vector<uint8_t> changed_bytes = fixture.fwsc;
    changed_bytes.back() ^= 1;
    fm1pkg::MemoryStream changed(changed_bytes);
    std::vector<uint8_t> unchanged_output;
    fm1pkg::VectorByteWriter unchanged_writer(&unchanged_output);
    CHECK(!fm1pkg::portable::write_prepared_package(changed, second_plan, &workspace,
                                                     &unchanged_writer, first_plan.total_size,
                                                     error, sizeof(error)));
    CHECK(unchanged_output.empty());

    fm1pkg::portable::Profile malformed = profile;
    malformed.payload_rules = {payloads, fm1pkg::portable::PACKAGE_MAX_PAYLOADS + 1};
    fm1pkg::portable::PackageBuildPlan rejected;
    CHECK(!fm1pkg::portable::prepare_package(source, malformed, &rejected,
                                              &workspace, error, sizeof(error)));
    malformed = profile;
    malformed.source.expected_sha256.bytes[0] ^= 1;
    CHECK(!fm1pkg::portable::prepare_package(source, malformed, &rejected,
                                              &workspace, error, sizeof(error)));
    malformed = profile;
    malformed.source.components = {nullptr, 2};
    CHECK(!fm1pkg::portable::prepare_package(source, malformed, &rejected,
                                              &workspace, error, sizeof(error)));
    fm1pkg::portable::Operation invalid_operations[3] = {
        operations[0], operations[1], operations[2],
    };
    malformed = profile;
    invalid_operations[1].payload_id = "missing-payload";
    malformed.operations = {invalid_operations, 3};
    CHECK(!fm1pkg::portable::prepare_package(source, malformed, &rejected,
                                              &workspace, error, sizeof(error)));
    invalid_operations[1] = operations[1];
    invalid_operations[1].source_start = payloads[1].length;
    malformed.operations = {invalid_operations, 3};
    CHECK(!fm1pkg::portable::prepare_package(source, malformed, &rejected,
                                              &workspace, error, sizeof(error)));
    invalid_operations[1] = operations[1];
    invalid_operations[2].target_operation = "missing-operation";
    malformed.operations = {invalid_operations, 3};
    CHECK(!fm1pkg::portable::prepare_package(source, malformed, &rejected,
                                              &workspace, error, sizeof(error)));
    invalid_operations[0] = operations[2];
    invalid_operations[0].target_operation = operations[1].id;
    invalid_operations[1] = operations[1];
    invalid_operations[2] = operations[0];
    malformed.operations = {invalid_operations, 3};
    CHECK(!fm1pkg::portable::prepare_package(source, malformed, &rejected,
                                              &workspace, error, sizeof(error)));
    invalid_operations[1] = operations[1];
    invalid_operations[1].type = nullptr;
    malformed.operations = {invalid_operations, 3};
    CHECK(!fm1pkg::portable::prepare_package(source, malformed, &rejected,
                                              &workspace, error, sizeof(error)));

    fm1pkg::Package portable_package;
    CHECK(fm1pkg::decode_package(generated, &portable_package, &host_error));
    CHECK(*portable_package.manifest.find("authorization.live_flashing") == "denied");
    std::string denial_reason;
    CHECK(!fm1pkg::authorised_for_live_installation(portable_package, &denial_reason));
    return true;
}

bool optional_real_profile_artifacts() {
    const std::string directory = ".pio/firmware-packages/";
    const std::string sloop_source = directory + "sloop-2.8.5.fwsc";
    const std::string sloop_golden = directory + "sloop-2.8.5.fm1pkg";
    const std::string transit_source = directory + "transit-0.1.4.fwsc";
    const std::string felucca_source = directory + "felucca-1.8.2.fwsc";
    std::string error;

    if (std::filesystem::exists(sloop_source)) {
        std::vector<uint8_t> source_bytes, generated, legacy;
        CHECK(fm1pkg::read_file(sloop_source.c_str(), &source_bytes, &error));
        fm1pkg::MemoryStream source(source_bytes);
        fm1pkg::RecognitionReport report;
        CHECK(fm1pkg::recognise_firmware(source, &report, &error));
        CHECK(report.level == fm1pkg::RECOGNITION_EXACT_MATCH);
        CHECK(report.profile_id == "sloop.felucca.2.8.5");
        const fm1pkg::PackagingProfile *felucca_profile =
            fm1pkg::find_packaging_profile("felucca.1.8.2");
        CHECK(felucca_profile != nullptr);
        std::vector<fm1pkg::PackagingProfile> wrong_registry = {*felucca_profile};
        fm1pkg::MemoryStream wrong_source(source_bytes);
        fm1pkg::RecognitionReport wrong_report;
        CHECK(fm1pkg::recognise_firmware(wrong_source, wrong_registry, &wrong_report, &error));
        CHECK(wrong_report.level != fm1pkg::RECOGNITION_EXACT_MATCH);
        CHECK(fm1pkg::build_sloop_285_package(source, &generated, &error));
        const fm1pkg::PackagingProfile *profile =
            fm1pkg::find_packaging_profile("sloop.felucca.2.8.5");
        CHECK(profile != nullptr);
        fm1pkg::MemoryStream legacy_source(source_bytes);
        CHECK(fm1pkg::build_profile_package_legacy(legacy_source, *profile, &legacy, &error));
        CHECK(generated == legacy);
        fm1pkg::Package generated_package;
        CHECK(fm1pkg::decode_package(generated, &generated_package, &error));
        CHECK(*generated_package.manifest.find("source.component.0.size") == "0x93000");
        CHECK(*generated_package.manifest.find("source.component.1.size") == "6920");
        if (std::filesystem::exists(sloop_golden)) {
            std::vector<uint8_t> golden;
            CHECK(fm1pkg::read_file(sloop_golden.c_str(), &golden, &error));
            CHECK(generated == golden);
        }
    }

    if (std::filesystem::exists(transit_source)) {
        std::vector<uint8_t> source_bytes, first, second, legacy;
        CHECK(fm1pkg::read_file(transit_source.c_str(), &source_bytes, &error));
        fm1pkg::MemoryStream source(source_bytes);
        fm1pkg::RecognitionReport report;
        CHECK(fm1pkg::recognise_firmware(source, &report, &error));
        CHECK(report.level == fm1pkg::RECOGNITION_EXACT_MATCH);
        CHECK(report.profile_id == "transitfm1.0.1.4");
        const fm1pkg::PackagingProfile *felucca_profile =
            fm1pkg::find_packaging_profile("felucca.1.8.2");
        CHECK(felucca_profile != nullptr);
        std::vector<fm1pkg::PackagingProfile> wrong_registry = {*felucca_profile};
        fm1pkg::MemoryStream wrong_source(source_bytes);
        fm1pkg::RecognitionReport wrong_report;
        CHECK(fm1pkg::recognise_firmware(wrong_source, wrong_registry, &wrong_report, &error));
        CHECK(wrong_report.level != fm1pkg::RECOGNITION_EXACT_MATCH);
        const fm1pkg::PackagingProfile *profile =
            fm1pkg::find_packaging_profile("transitfm1.0.1.4");
        CHECK(profile != nullptr);
        CHECK(fm1pkg::build_profile_package(source, *profile, &first, &error));
        CHECK(fm1pkg::build_profile_package(source, *profile, &second, &error));
        CHECK(first == second);
        fm1pkg::MemoryStream legacy_source(source_bytes);
        CHECK(fm1pkg::build_profile_package_legacy(legacy_source, *profile, &legacy, &error));
        CHECK(first == legacy);
        fm1pkg::Package package;
        CHECK(fm1pkg::decode_package(first, &package, &error));
        CHECK(*package.manifest.find("source.component.0.crc16") == "0x3F1E");
        CHECK(*package.manifest.find("source.component.1.crc16") == "0xAEDF");
        CHECK(*package.manifest.find("source.component.0.size") == "0x93000");
        CHECK(*package.manifest.find("source.component.1.size") == "0x1D2A");
        CHECK(*package.manifest.find("recognition.outer_identity_limit") ==
              "FM-1_015_is_shared_and_not_stock_v15_proof");
        CHECK(package.payloads.size() == 2);
        CHECK(package.payloads[0].data.size() == 0x4000);
        CHECK(package.payloads[1].data.size() == 0x8F000);
    }

    if (std::filesystem::exists(felucca_source)) {
        std::vector<uint8_t> source_bytes, first, second, legacy;
        CHECK(fm1pkg::read_file(felucca_source.c_str(), &source_bytes, &error));
        fm1pkg::MemoryStream source(source_bytes);
        fm1pkg::RecognitionReport report;
        CHECK(fm1pkg::recognise_firmware(source, &report, &error));
        CHECK(report.level == fm1pkg::RECOGNITION_EXACT_MATCH);
        CHECK(report.family_id == "FELUCCA");
        CHECK(report.release_id == "1.8.2");
        CHECK(report.profile_id == "felucca.1.8.2");
        CHECK(report.source_size == 610286);
        CHECK(fm1pkg::digest_hex(report.sha256) ==
              "770ea7c756088d08ac59a193f1ae78126476c3c8251a86938c837ead5ab0048a");
        CHECK(strcmp(report.contents.identity, "FM-1_918") == 0);
        CHECK(report.contents.logical_size == 610266);
        CHECK(report.contents.ufw_woven_blocks == 20);
        CHECK(report.contents.component_count == 2);
        CHECK(report.contents.components[0].declared_crc == 0xCB11);
        CHECK(report.contents.components[1].declared_crc == 0x1AE0);

        const fm1pkg::PackagingProfile *profile = fm1pkg::find_packaging_profile("felucca.1.8.2");
        CHECK(profile != nullptr);
        CHECK(profile->builder == fm1pkg::build_profile_package);
        CHECK(fm1pkg::build_profile_package(source, *profile, &first, &error));
        CHECK(fm1pkg::build_profile_package(source, *profile, &second, &error));
        CHECK(first == second);
        fm1pkg::MemoryStream legacy_source(source_bytes);
        CHECK(fm1pkg::build_profile_package_legacy(legacy_source, *profile, &legacy, &error));
        CHECK(first == legacy);

        fm1pkg::Package package;
        CHECK(fm1pkg::decode_package(first, &package, &error));
        CHECK(*package.manifest.find("firmware.family") == "FELUCCA");
        CHECK(*package.manifest.find("firmware.release") == "1.8.2");
        CHECK(*package.manifest.find("package.profile_id") == "felucca.1.8.2");
        CHECK(*package.manifest.find("hardware.chip_key") == "0x980F");
        CHECK(*package.manifest.find("hardware.jedec_ids") == "0x856014,0xB36014");
        CHECK(*package.manifest.find("source.package_size") == "610286");
        CHECK(*package.manifest.find("source.fwsc_identity") == "FM-1_918");
        CHECK(*package.manifest.find("source.logical_size") == "610266");
        CHECK(*package.manifest.find("source.component.0.crc16") == "0xCB11");
        CHECK(*package.manifest.find("source.component.1.crc16") == "0x1AE0");
        CHECK(*package.manifest.find("source.component.0.size") == "0x93000");
        CHECK(*package.manifest.find("source.component.1.size") == "0x1BDA");
        CHECK(*package.manifest.find("installation.application_range") ==
              "0x4000_through_0x92FFF");
        CHECK(*package.manifest.find("installation.direct_rom_equivalence") ==
              "not_equivalent_to_felucca_two_stage_update_loader");
        CHECK(*package.manifest.find("installation.ota_staging") ==
              "real_updater_stages_loader_at_0xE0000_and_record_at_0xE4F00");
        CHECK(*package.manifest.find("authorization.live_flashing") == "denied");
        CHECK(package.payloads.size() == 2);

        fw::PackageInfo source_package;
        char fw_error[160] = {};
        CHECK(fw::inspect(source, felucca_source.c_str(), &source_package,
                          fw_error, sizeof(fw_error)));
        std::vector<uint8_t> expected_head(0x4000), expected_app(0x8F000);
        CHECK(fw::read_flash_bytes(source, source_package, 0, expected_head.data(), expected_head.size()));
        CHECK(fw::read_flash_bytes(source, source_package, 0x4000, expected_app.data(), expected_app.size()));
        CHECK(package.payloads[0].data == expected_head);
        CHECK(!package.payloads[0].writable);
        CHECK(package.payloads[1].data == expected_app);
        CHECK(package.payloads[1].writable);

        std::vector<uint8_t> initial(fm1pkg::FM1_FLASH_SIZE, 0xCC), result;
        memcpy(initial.data(), expected_head.data(), expected_head.size());
        CHECK(fm1pkg::simulate(package, initial, &result, &error));
        CHECK(memcmp(result.data(), initial.data(), 0x4000) == 0);
        CHECK(memcmp(result.data() + 0x4000, expected_app.data(), expected_app.size()) == 0);
        CHECK(memcmp(result.data() + 0x93000, initial.data() + 0x93000,
                     initial.size() - 0x93000) == 0);
        initial[3] ^= 1;
        CHECK(!fm1pkg::simulate(package, initial, &result, &error));
        std::string reason;
        CHECK(!fm1pkg::authorised_for_live_installation(package, &reason));

        const fm1pkg::PackagingProfile *sloop_profile =
            fm1pkg::find_packaging_profile("sloop.felucca.2.8.5");
        const fm1pkg::PackagingProfile *transit_profile =
            fm1pkg::find_packaging_profile("transitfm1.0.1.4");
        CHECK(sloop_profile != nullptr);
        CHECK(transit_profile != nullptr);
        std::vector<fm1pkg::PackagingProfile> wrong_registry = {
            *sloop_profile, *transit_profile};
        fm1pkg::MemoryStream wrong_source(source_bytes);
        fm1pkg::RecognitionReport wrong_report;
        CHECK(fm1pkg::recognise_firmware(wrong_source, wrong_registry, &wrong_report, &error));
        CHECK(wrong_report.level != fm1pkg::RECOGNITION_EXACT_MATCH);
        CHECK(wrong_report.profile_id.empty());
    }
    return true;
}

bool corrupted_internal_payload_rejected() {
    Fixture fixture;
    std::vector<uint8_t> encoded;
    CHECK(build_fixture(fixture, &encoded));
    encoded.back() ^= 1;
    fm1pkg::Package package;
    std::string error;
    CHECK(!fm1pkg::decode_package(encoded, &package, &error));
    return true;
}

bool protected_region_preservation() {
    Fixture fixture;
    std::vector<uint8_t> encoded;
    fm1pkg::Package package;
    CHECK(build_fixture(fixture, &encoded, &package));
    std::vector<uint8_t> initial(fm1pkg::FM1_FLASH_SIZE, 0xCC), result;
    memcpy(initial.data(), fixture.head.data(), fixture.head.size());
    std::string error;
    CHECK(fm1pkg::simulate(package, initial, &result, &error));
    CHECK(memcmp(result.data(), initial.data(), 0x4000) == 0);
    CHECK(memcmp(result.data() + 0x4000, fixture.app.data(), fixture.app.size()) == 0);
    CHECK(memcmp(result.data() + 0x93000, initial.data() + 0x93000,
                 initial.size() - 0x93000) == 0);
    return true;
}

bool device_head_mismatch_rejected() {
    Fixture fixture;
    std::vector<uint8_t> encoded;
    fm1pkg::Package package;
    CHECK(build_fixture(fixture, &encoded, &package));
    std::vector<uint8_t> initial(fm1pkg::FM1_FLASH_SIZE, 0xCC), result;
    memcpy(initial.data(), fixture.head.data(), fixture.head.size());
    initial[3] ^= 1;
    std::string error;
    CHECK(!fm1pkg::simulate(package, initial, &result, &error));
    return true;
}

bool live_installation_rejected() {
    Fixture fixture;
    std::vector<uint8_t> encoded;
    fm1pkg::Package package;
    CHECK(build_fixture(fixture, &encoded, &package));
    std::string reason;
    CHECK(!fm1pkg::authorised_for_live_installation(package, &reason));
    CHECK(reason.find("denied") != std::string::npos);
    return true;
}

void run(const char *name, bool (*test)()) {
    if (test()) { passed++; printf("PASS %s\n", name); }
    else { failed++; printf("FAIL %s\n", name); }
}

}  // namespace

int main() {
    run("SHA-256 known vector", sha256_known_vector);
    run("portable streaming range extraction", portable_streaming_range_extraction);
    run("portable streaming zero-length range", portable_streaming_zero_length_range);
    run("portable streaming range validation", portable_streaming_range_validation);
    run("portable streaming short-read failure", portable_streaming_short_read_failure);
    run("portable streaming short-write failure", portable_streaming_short_write_failure);
    run("portable streaming deterministic operation", portable_streaming_is_deterministic);
    run("exact package recognition", exact_package_recognition);
    run("registered packaging profiles", registered_packaging_profiles);
    run("shared registry matches host profiles", shared_registry_matches_host_profiles);
    run("Cardputer linkage exposes real shared entry points", cardputer_linkage_exposes_real_shared_entry_points);
    run("portable recognition bounded deterministic operation", portable_recognition_is_bounded_and_deterministic);
    run("portable registry capacity and conflict rejection", portable_registry_capacity_and_conflict_fail_closed);
    run("portable recognition mismatch matrix", portable_recognition_mismatch_matrix);
    run("Transit identity does not imply exact match", transit_identity_does_not_imply_exact_match);
    run("exact recognition with registered profile", exact_recognition_with_registered_profile);
    run("exact-layout candidate without authorisation", exact_layout_candidate_without_authorisation);
    run("shared architecture without authorisation", shared_architecture_without_authorisation);
    run("altered layout is unknown", altered_layout_is_unknown);
    run("corrupted and unsupported recognition", corrupted_and_unsupported_recognition);
    run("safe URL policy and curl arguments", safe_url_policy_and_curl_arguments);
    run("download failure is reported", download_failure_is_reported);
    run("corrupted download is inspection only", corrupted_download_is_inspection_only);
    run("incorrect source hash rejection", incorrect_source_hash_rejected);
    run("corrupted input rejection", corrupted_input_rejected);
    run("incorrect component boundary rejection", incorrect_component_boundary_rejected);
    run("expected component CRC rejection", expected_component_crc_rejected);
    run("correct payload extraction", correct_payload_extraction);
    run("manifest validation", manifest_validation);
    run("deterministic output", deterministic_output);
    run("portable package builder behaviour", portable_package_builder_behaviour);
    run("optional real profile artifacts", optional_real_profile_artifacts);
    run("corrupted internal payload rejection", corrupted_internal_payload_rejected);
    run("protected-region preservation", protected_region_preservation);
    run("device-head mismatch rejection", device_head_mismatch_rejected);
    run("unauthorised live installation rejection", live_installation_rejected);
    printf("%d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}