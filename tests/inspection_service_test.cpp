#include "inspection_service.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <limits>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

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

template <typename T, typename = void>
struct has_install_allowed : std::false_type {};
template <typename T>
struct has_install_allowed<T, std::void_t<decltype(&T::install_allowed)>> : std::true_type {};

static_assert(!has_install_allowed<inspection::Result>::value,
              "inspection result must not grant installation authority");
static_assert(inspection::MAX_INPUT_SIZE == 16u * 1024u * 1024u,
              "inspection input bound is part of the safety contract");
static_assert(sizeof(inspection::Diagnostic) <= 112,
              "inspection diagnostic must remain a small fixed-capacity record");
static_assert(sizeof(inspection::ComponentRecord) <= 40,
              "inspection component record must remain compact");
static_assert(std::is_standard_layout<inspection::ComponentRecord>::value,
              "inspection component record must remain a pointer-free value record");
static_assert(std::is_trivially_copyable<inspection::ComponentRecord>::value,
              "inspection component record must remain safely value-copyable");

struct MemoryStream : fw::Stream {
    explicit MemoryStream(std::vector<uint8_t> bytes) : data(std::move(bytes)) {
        size = static_cast<uint32_t>(data.size());
    }
    bool read_at(uint32_t offset, uint8_t *buffer, size_t length) override {
        ++reads;
        if (length > maximum_read) maximum_read = length;
        if (fail_after != SIZE_MAX && reads > fail_after) return false;
        if (offset > data.size() || length > data.size() - offset) return false;
        if (length) memcpy(buffer, data.data() + offset, length);
        return true;
    }
    std::vector<uint8_t> data;
    size_t reads = 0;
    size_t fail_after = SIZE_MAX;
    size_t maximum_read = 0;
};

struct SparseStream : fw::Stream {
    explicit SparseStream(uint32_t length) { size = length; }
    bool read_at(uint32_t offset, uint8_t *buffer, size_t length) override {
        if (offset > size || length > static_cast<size_t>(size - offset)) return false;
        memset(buffer, 0xA5, length);
        return true;
    }
};

struct TestComponent {
    std::string name;
    uint16_t type;
    uint16_t index;
    std::vector<uint8_t> data;
};

void put16(std::vector<uint8_t> &bytes, size_t offset, uint16_t value) {
    bytes[offset] = static_cast<uint8_t>(value);
    bytes[offset + 1] = static_cast<uint8_t>(value >> 8);
}

void put32(std::vector<uint8_t> &bytes, size_t offset, uint32_t value) {
    for (size_t i = 0; i < 4; ++i) bytes[offset + i] = static_cast<uint8_t>(value >> (i * 8));
}

std::vector<uint8_t> deweave(const std::vector<uint8_t> &physical) {
    std::vector<uint8_t> logical(physical.size() - 20);
    for (size_t i = 0; i < 20; ++i)
        memcpy(logical.data() + i * 0x2F, physical.data() + i * 0x30, 0x2F);
    memcpy(logical.data() + 20 * 0x2F, physical.data() + 20 * 0x30,
           logical.size() - 20 * 0x2F);
    return logical;
}

void reweave(const std::vector<uint8_t> &logical, std::vector<uint8_t> *physical) {
    for (size_t i = 0; i < 20; ++i)
        memcpy(physical->data() + i * 0x30, logical.data() + i * 0x2F, 0x2F);
    memcpy(physical->data() + 20 * 0x30, logical.data() + 20 * 0x2F,
           logical.size() - 20 * 0x2F);
}

void set_first_component_range(std::vector<uint8_t> *physical, uint32_t offset, uint32_t size) {
    std::vector<uint8_t> logical = deweave(*physical);
    std::vector<uint8_t> entry(logical.begin() + 0x40, logical.begin() + 0x90);
    fw::enc(entry.data(), entry.size(), 0xFFFF);
    put32(entry, 8, offset);
    put32(entry, 12, size);
    fw::enc(entry.data(), entry.size(), 0xFFFF);
    memcpy(logical.data() + 0x40, entry.data(), entry.size());
    std::vector<uint8_t> header(logical.begin(), logical.begin() + 0x40);
    fw::enc(header.data(), header.size(), 0xFFFF);
    put16(header, 2, fw::crc16_update(0, logical.data() + 0x40, 0x50));
    put16(header, 0, fw::crc16_update(0, header.data() + 2, header.size() - 2));
    fw::enc(header.data(), header.size(), 0xFFFF);
    memcpy(logical.data(), header.data(), header.size());
    reweave(logical, physical);
}

std::vector<uint8_t> make_fwsc(const std::vector<TestComponent> &components,
                               const char *identity = "TEST_INSPECT") {
    const size_t table_end = 0x40 + components.size() * 0x50;
    size_t logical_size = table_end;
    for (const TestComponent &component : components) logical_size += component.data.size();
    if (logical_size < 0x1000) logical_size = 0x1000;
    std::vector<uint8_t> logical(logical_size, 0xFF);
    std::vector<uint8_t> encrypted_table(components.size() * 0x50, 0);
    size_t data_offset = table_end;
    for (size_t i = 0; i < components.size(); ++i) {
        const TestComponent &component = components[i];
        std::vector<uint8_t> entry(0x50, 0);
        put16(entry, 0, component.type);
        put16(entry, 2, component.index);
        put16(entry, 4, fw::crc16_update(0, component.data.data(), component.data.size()));
        put32(entry, 8, static_cast<uint32_t>(data_offset));
        put32(entry, 12, static_cast<uint32_t>(component.data.size()));
        const size_t name_length = component.name.size() < 16 ? component.name.size() : 16;
        memcpy(entry.data() + 0x40, component.name.data(), name_length);
        fw::enc(entry.data(), entry.size(), 0xFFFF);
        memcpy(encrypted_table.data() + i * 0x50, entry.data(), entry.size());
        memcpy(logical.data() + data_offset, component.data.data(), component.data.size());
        data_offset += component.data.size();
    }
    memcpy(logical.data() + 0x40, encrypted_table.data(), encrypted_table.size());
    std::vector<uint8_t> header(0x40, 0);
    put16(header, 2, fw::crc16_update(0, encrypted_table.data(), encrypted_table.size()));
    put32(header, 4, static_cast<uint32_t>(logical.size()));
    put16(header, 8, static_cast<uint16_t>(components.size()));
    put16(header, 0, fw::crc16_update(0, header.data() + 2, header.size() - 2));
    fw::enc(header.data(), header.size(), 0xFFFF);
    memcpy(logical.data(), header.data(), header.size());

    static constexpr size_t WOVEN_BLOCKS = 20;
    static constexpr size_t KEEP = 0x2F;
    static constexpr size_t BLOCK = 0x30;
    std::vector<uint8_t> physical(logical.size() + WOVEN_BLOCKS, 0xFF);
    const size_t identity_length = strlen(identity);
    for (size_t i = 0; i < WOVEN_BLOCKS; ++i) {
        memcpy(physical.data() + i * BLOCK, logical.data() + i * KEEP, KEEP);
        physical[i * BLOCK + KEEP] = i < identity_length
                                         ? static_cast<uint8_t>(identity[i] + i + 1)
                                         : 0x7D;
    }
    memcpy(physical.data() + WOVEN_BLOCKS * BLOCK,
           logical.data() + WOVEN_BLOCKS * KEEP,
           logical.size() - WOVEN_BLOCKS * KEEP);
    return physical;
}

struct ProfileFixture {
    std::vector<uint8_t> flash = std::vector<uint8_t>(0x5000, 0x31);
    std::vector<uint8_t> ota = std::vector<uint8_t>(128, 0x72);
    std::vector<uint8_t> bytes;
    fm1pkg::portable::ComponentExpectation components[2] = {};
    fm1pkg::portable::Profile profile = {};

    ProfileFixture() {
        bytes = make_fwsc({{"flash.bin", 0, 0, flash}, {"ota.bin", 100, 1, ota}});
        const uint32_t flash_offset = 0x40 + 2 * 0x50;
        const uint32_t ota_offset = flash_offset + static_cast<uint32_t>(flash.size());
        components[0] = {"flash.bin", 0, 0, flash_offset, static_cast<uint32_t>(flash.size()),
                         fw::crc16_update(0, flash.data(), flash.size()), false};
        components[1] = {"ota.bin", 100, 1, ota_offset, static_cast<uint32_t>(ota.size()),
                         fw::crc16_update(0, ota.data(), ota.size()), false};
        profile.family_id = "TEST_FAMILY";
        profile.release_id = "1.0";
        profile.source.profile_id = "test.family.1.0";
        profile.source.expected_size = static_cast<uint32_t>(bytes.size());
        profile.source.expected_identity = "TEST_INSPECT";
        profile.source.expected_logical_size = static_cast<uint32_t>(bytes.size() - 20);
        profile.source.expected_woven_blocks = 20;
        profile.source.components = {components, 2};
        profile.source.expected_sha256 = fm1pkg::sha256(bytes.data(), bytes.size());
        profile.offline_packaging_available = true;
    }
};

bool inspect_ok(fw::Stream &stream, inspection::Result *result,
                fm1pkg::portable::RegistryView registry = fm1pkg::portable::profile_registry(),
                const inspection::Options &options = {}) {
    inspection::Workspace workspace;
    const bool ok = inspection::inspect(stream, registry, result, &workspace, options);
    return ok && result &&
           result->installation_authority == inspection::INSTALLATION_AUTHORITY_NONE;
}

bool component_records_equal(const inspection::ComponentRecord &left,
                             const inspection::ComponentRecord &right) {
    return left.logical_offset == right.logical_offset &&
           left.payload_length == right.payload_length &&
           left.declared_index == right.declared_index &&
           left.declared_type == right.declared_type &&
           left.declared_crc16 == right.declared_crc16 &&
           left.calculated_crc16 == right.calculated_crc16 &&
           strcmp(left.name, right.name) == 0 &&
           left.table_ordinal == right.table_ordinal &&
           left.crc_verified == right.crc_verified &&
           left.direct_flash_supported == right.direct_flash_supported;
}

bool component_records_match(const inspection::Result &left,
                             const inspection::Result &right) {
    if (left.component_records_valid != right.component_records_valid ||
        left.component_count != right.component_count) return false;
    for (uint16_t i = 0; i < fw::MAX_COMPONENTS; ++i) {
        if (!component_records_equal(left.components[i], right.components[i])) return false;
    }
    return true;
}

bool content_detection() {
    MemoryStream invalid(std::vector<uint8_t>(123, 0x55));
    inspection::Result result;
    CHECK(inspect_ok(invalid, &result));
    CHECK(result.detection == inspection::DETECTION_UNKNOWN);
    CHECK(result.outcome == inspection::OUTCOME_UNKNOWN);

    MemoryStream raw_full(std::vector<uint8_t>(fw::FLASH_SIZE, 0xFF));
    CHECK(inspect_ok(raw_full, &result));
    CHECK(result.detection == inspection::DETECTION_RAW_FLASH_IMAGE);

    MemoryStream raw_aligned(std::vector<uint8_t>(0x8000, 0xA5));
    CHECK(inspect_ok(raw_aligned, &result));
    CHECK(result.detection == inspection::DETECTION_RAW_BINARY);

    MemoryStream package({'F', 'M', '1', 'P', 'K', 'G', '\r', '\n', 1, 0});
    CHECK(inspect_ok(package, &result));
    CHECK(result.detection == inspection::DETECTION_FM1PKG);
    CHECK(result.outcome == inspection::OUTCOME_UNSUPPORTED);
    CHECK(result.status == inspection::STATUS_CANDIDATE_ONLY);

    MemoryStream partial({'F', 'M', '1'});
    CHECK(inspect_ok(partial, &result));
    CHECK(result.detection == inspection::DETECTION_UNKNOWN);
    CHECK(result.error == inspection::ERROR_TRUNCATED_SIGNATURE);

    MemoryStream empty({});
    CHECK(inspect_ok(empty, &result));
    CHECK(result.error == inspection::ERROR_EMPTY_FILE);
    return true;
}

bool fwsc_detection_ignores_filename() {
    MemoryStream stream(make_fwsc({{"mystery.dat", 77, 0, std::vector<uint8_t>(31, 4)}}));
    inspection::Result result;
    CHECK(inspect_ok(stream, &result, {nullptr, 0}));
    CHECK(result.detection == inspection::DETECTION_FWSC);
    CHECK(result.structure == inspection::STRUCTURE_VALID);
    CHECK(result.outcome == inspection::OUTCOME_UNKNOWN);
    CHECK(result.component_count == 1);
    CHECK(result.component_records_valid);
    CHECK(result.components[0].table_ordinal == 0);
    CHECK(strcmp(result.components[0].name, "mystery.dat") == 0);
    CHECK(result.components[0].declared_type == 77);
    CHECK(result.components[0].declared_index == 0);
    CHECK(result.components[0].payload_length == 31);
    CHECK(result.components[0].declared_crc16 == result.components[0].calculated_crc16);
    CHECK(result.components[0].crc_verified);
    CHECK(result.diagnostic.category == inspection::DIAGNOSTIC_UNKNOWN_RELEASE);
    CHECK(!result.diagnostic.has_component_ordinal);
    return true;
}

bool verified_component_records_are_owned_and_ordered() {
    const std::vector<uint8_t> first_data(7, 0x11);
    const std::vector<uint8_t> second_data(19, 0x22);
    inspection::Result result;
    {
        MemoryStream stream(make_fwsc({{"first.bin", 7, 9, first_data},
                                       {"second-name-lon", 102, 4, second_data}}));
        CHECK(inspect_ok(stream, &result, {nullptr, 0}));
    }

    CHECK(result.component_records_valid);
    CHECK(result.component_count == 2);
    const uint32_t first_offset = 0x40 + 2 * 0x50;
    const inspection::ComponentRecord &first = result.components[0];
    CHECK(first.table_ordinal == 0);
    CHECK(strcmp(first.name, "first.bin") == 0);
    CHECK(first.declared_type == 7);
    CHECK(first.declared_index == 9);
    CHECK(first.logical_offset == first_offset);
    CHECK(first.payload_length == first_data.size());
    CHECK(first.declared_crc16 == fw::crc16_update(0, first_data.data(), first_data.size()));
    CHECK(first.calculated_crc16 == first.declared_crc16);
    CHECK(first.crc_verified);
    CHECK(!first.direct_flash_supported);

    const inspection::ComponentRecord &second = result.components[1];
    CHECK(second.table_ordinal == 1);
    CHECK(strcmp(second.name, "second-name-lon") == 0);
    CHECK(second.declared_type == 102);
    CHECK(second.declared_index == 4);
    CHECK(second.logical_offset == first_offset + first_data.size());
    CHECK(second.payload_length == second_data.size());
    CHECK(second.declared_crc16 == fw::crc16_update(0, second_data.data(), second_data.size()));
    CHECK(second.calculated_crc16 == second.declared_crc16);
    CHECK(second.crc_verified);
    CHECK(!second.direct_flash_supported);
    CHECK(result.outcome == inspection::OUTCOME_UNKNOWN);
    CHECK(result.status == inspection::STATUS_COMPLETE);
    CHECK(result.error == inspection::ERROR_NONE);
    CHECK(result.diagnostic.category == inspection::DIAGNOSTIC_OPAQUE_COMPONENTS);
    CHECK(result.diagnostic.component_ordinal == 1);
    CHECK(result.diagnostic.declared_component_type == 102);
    CHECK(result.diagnostic.affected_component_count == 1);
    CHECK(result.installation_authority == inspection::INSTALLATION_AUTHORITY_NONE);
    return true;
}

bool component_record_capacity_is_exact() {
    std::vector<TestComponent> components;
    components.reserve(fw::MAX_COMPONENTS);
    for (uint16_t i = 0; i < fw::MAX_COMPONENTS; ++i) {
        components.push_back({"part.bin", 77, static_cast<uint16_t>(100 + i),
                              std::vector<uint8_t>(1, static_cast<uint8_t>(i))});
    }
    MemoryStream stream(make_fwsc(components));
    inspection::Result result;
    CHECK(inspect_ok(stream, &result, {nullptr, 0}));
    CHECK(result.component_records_valid);
    CHECK(result.component_count == fw::MAX_COMPONENTS);
    for (uint16_t i = 0; i < fw::MAX_COMPONENTS; ++i) {
        CHECK(result.components[i].table_ordinal == i);
        CHECK(result.components[i].declared_index == 100 + i);
        CHECK(result.components[i].payload_length == 1);
        CHECK(result.components[i].crc_verified);
    }
    return true;
}

bool recognition_levels() {
    ProfileFixture fixture;
    inspection::Result result;
    MemoryStream exact(fixture.bytes);
    CHECK(inspect_ok(exact, &result, {&fixture.profile, 1}));
    CHECK(result.outcome == inspection::OUTCOME_EXACT_REGISTERED_RELEASE);
    CHECK(strcmp(result.profile_id, "test.family.1.0") == 0);
    CHECK(strcmp(result.release_id, "1.0") == 0);
    CHECK(result.installation_authority == inspection::INSTALLATION_AUTHORITY_NONE);
    CHECK(result.component_records_valid);
    CHECK(result.component_count == 2);
    CHECK(strcmp(result.components[0].name, "flash.bin") == 0);
    CHECK(strcmp(result.components[1].name, "ota.bin") == 0);
    CHECK(result.components[0].direct_flash_supported);
    CHECK(!result.components[1].direct_flash_supported);
    CHECK(result.diagnostic.category == inspection::DIAGNOSTIC_OPAQUE_COMPONENTS);

    fm1pkg::portable::Profile layout = fixture.profile;
    layout.source.expected_sha256.bytes[0] ^= 1;
    MemoryStream same_layout(fixture.bytes);
    CHECK(inspect_ok(same_layout, &result, {&layout, 1}));
    CHECK(result.outcome == inspection::OUTCOME_LAYOUT_CANDIDATE);
    CHECK(result.profile_id[0] == 0 && result.release_id[0] == 0);
    CHECK(result.component_records_valid && result.component_count == 2);

    fm1pkg::portable::Profile architecture = layout;
    architecture.source.expected_identity = "SHARED_IDENTITY";
    MemoryStream shared(fixture.bytes);
    CHECK(inspect_ok(shared, &result, {&architecture, 1}));
    CHECK(result.outcome == inspection::OUTCOME_SHARED_ARCHITECTURE);
    CHECK(result.family_id[0] == 0);
    CHECK(result.component_records_valid && result.component_count == 2);

    fm1pkg::portable::ComponentExpectation wrong_components[2] = {
        fixture.components[0], fixture.components[1]};
    wrong_components[1].name = "different.bin";
    fm1pkg::portable::Profile wrong = layout;
    wrong.source.components = {wrong_components, 2};
    MemoryStream unknown(fixture.bytes);
    CHECK(inspect_ok(unknown, &result, {&wrong, 1}));
    CHECK(result.outcome == inspection::OUTCOME_UNKNOWN);
    CHECK(result.component_records_valid && result.component_count == 2);

    ProfileFixture changed_fixture;
    changed_fixture.flash[0] ^= 1;
    changed_fixture.bytes = make_fwsc({{"flash.bin", 0, 0, changed_fixture.flash},
                                       {"ota.bin", 100, 1, changed_fixture.ota}});
    MemoryStream same_size_different_content(changed_fixture.bytes);
    CHECK(changed_fixture.bytes.size() == fixture.bytes.size());
    CHECK(inspect_ok(same_size_different_content, &result, {&fixture.profile, 1}));
    CHECK(result.outcome == inspection::OUTCOME_SHARED_ARCHITECTURE);
    CHECK(result.component_records_valid && result.component_count == 2);

    MemoryStream shared_identity(make_fwsc({{"flash.bin", 0, 0, fixture.flash},
                                             {"ota.bin", 100, 1, fixture.ota}},
                                            "FM-1_015"));
    CHECK(inspect_ok(shared_identity, &result));
    CHECK(result.outcome != inspection::OUTCOME_EXACT_REGISTERED_RELEASE);
    CHECK(result.profile_id[0] == 0);
    CHECK(result.component_records_valid && result.component_count == 2);

    fm1pkg::portable::Profile conflicts[2] = {fixture.profile, fixture.profile};
    conflicts[1].family_id = "OTHER_TEST_FAMILY";
    conflicts[1].source.profile_id = "other.test.1.0";
    MemoryStream conflicting(fixture.bytes);
    CHECK(inspect_ok(conflicting, &result, {conflicts, 2}));
    CHECK(result.outcome == inspection::OUTCOME_UNKNOWN);
    CHECK(result.error == inspection::ERROR_CONFLICTING_EVIDENCE);
    CHECK(result.component_records_valid && result.component_count == 2);
    return true;
}

bool malformed_corrupted_and_opaque() {
    auto corrupted = make_fwsc({{"flash.bin", 0, 0, std::vector<uint8_t>(0x5000, 0x44)}});
    corrupted.back() ^= 1;
    MemoryStream bad_crc(std::move(corrupted));
    inspection::Result result;
    CHECK(inspect_ok(bad_crc, &result, {nullptr, 0}));
    CHECK(result.detection == inspection::DETECTION_FWSC);
    CHECK(result.outcome == inspection::OUTCOME_CORRUPTED);
    CHECK(result.integrity == inspection::INTEGRITY_FAILED);
    CHECK(result.diagnostic.category == inspection::DIAGNOSTIC_INTEGRITY_FAILURE);
    CHECK(!result.diagnostic.has_declared_component_type);
    CHECK(!result.component_records_valid);
    CHECK(result.component_count == 0);

    auto truncated = make_fwsc({{"flash.bin", 0, 0, std::vector<uint8_t>(0x5000, 0x44)}});
    truncated.resize(1000);
    MemoryStream malformed(std::move(truncated));
    CHECK(inspect_ok(malformed, &result, {nullptr, 0}));
    CHECK(result.outcome == inspection::OUTCOME_MALFORMED);
    CHECK(result.diagnostic.category == inspection::DIAGNOSTIC_MALFORMED_STRUCTURE);
    CHECK(!result.diagnostic.has_declared_component_type);
    CHECK(!result.component_records_valid);
    CHECK(result.component_count == 0);

    MemoryStream extended(make_fwsc({{"extra.bin", 101, 0, std::vector<uint8_t>(64, 1)}}));
    CHECK(inspect_ok(extended, &result, {nullptr, 0}));
    CHECK(result.outcome == inspection::OUTCOME_UNKNOWN);
    CHECK(result.status == inspection::STATUS_COMPLETE);
    CHECK(result.structure == inspection::STRUCTURE_VALID);
    CHECK(result.integrity == inspection::INTEGRITY_VERIFIED);
    CHECK(result.error == inspection::ERROR_NONE);
    CHECK(result.diagnostic.category == inspection::DIAGNOSTIC_OPAQUE_COMPONENTS);
    CHECK(result.diagnostic.has_component_ordinal);
    CHECK(result.diagnostic.component_ordinal == 0);
    CHECK(result.diagnostic.has_declared_component_type);
    CHECK(result.diagnostic.declared_component_type == 101);
    CHECK(result.diagnostic.affected_component_count == 1);
    CHECK(strstr(result.diagnostic.detail, "opaque component") != nullptr);
    CHECK(result.component_records_valid);
    CHECK(result.component_count == 1);
    CHECK(result.components[0].declared_type == 101);
    CHECK(result.components[0].crc_verified);
    CHECK(!result.components[0].direct_flash_supported);
    CHECK(result.installation_authority == inspection::INSTALLATION_AUTHORITY_NONE);
    return true;
}

bool opaque_component_diagnostics() {
    inspection::Result result;

    MemoryStream type102(make_fwsc({{"ordinary.bin", 77, 0, std::vector<uint8_t>(8, 1)},
                                    {"limited.bin", 102, 1, std::vector<uint8_t>(8, 2)}}));
    CHECK(inspect_ok(type102, &result, {nullptr, 0}));
    CHECK(result.outcome == inspection::OUTCOME_UNKNOWN);
    CHECK(result.status == inspection::STATUS_COMPLETE);
    CHECK(result.structure == inspection::STRUCTURE_VALID);
    CHECK(result.integrity == inspection::INTEGRITY_VERIFIED);
    CHECK(result.diagnostic.component_ordinal == 1);
    CHECK(result.diagnostic.declared_component_type == 102);
    CHECK(result.diagnostic.affected_component_count == 1);
    CHECK(result.diagnostic.category == inspection::DIAGNOSTIC_OPAQUE_COMPONENTS);
    CHECK(result.component_records_valid);
    CHECK(result.components[1].declared_type == 102);

    MemoryStream multiple(make_fwsc({{"first.bin", 101, 0, std::vector<uint8_t>(8, 3)},
                                     {"middle.bin", 77, 1, std::vector<uint8_t>(8, 4)},
                                     {"last.bin", 102, 2, std::vector<uint8_t>(8, 5)}}));
    CHECK(inspect_ok(multiple, &result, {nullptr, 0}));
    CHECK(result.diagnostic.component_ordinal == 0);
    CHECK(result.diagnostic.declared_component_type == 101);
    CHECK(result.diagnostic.affected_component_count == 2);
    CHECK(strstr(result.diagnostic.detail, "2 opaque components") != nullptr);
    CHECK(result.component_records_valid);
    CHECK(result.component_count == 3);

    auto bad_crc_bytes = make_fwsc({{"limited.bin", 101, 0, std::vector<uint8_t>(64, 6)}});
    bad_crc_bytes[3 * 0x30 + 3] ^= 1;
    MemoryStream bad_crc(std::move(bad_crc_bytes));
    CHECK(inspect_ok(bad_crc, &result, {nullptr, 0}));
    CHECK(result.outcome == inspection::OUTCOME_CORRUPTED);
    CHECK(result.diagnostic.category == inspection::DIAGNOSTIC_INTEGRITY_FAILURE);
    CHECK(!result.diagnostic.has_component_ordinal);
    CHECK(!result.diagnostic.has_declared_component_type);
    CHECK(result.diagnostic.affected_component_count == 0);
    CHECK(!result.component_records_valid);
    CHECK(result.component_count == 0);

    auto malformed_bytes = make_fwsc({{"limited.bin", 102, 0, std::vector<uint8_t>(64, 7)}});
    malformed_bytes.resize(1000);
    MemoryStream malformed(std::move(malformed_bytes));
    CHECK(inspect_ok(malformed, &result, {nullptr, 0}));
    CHECK(result.outcome == inspection::OUTCOME_MALFORMED);
    CHECK(result.diagnostic.category == inspection::DIAGNOSTIC_MALFORMED_STRUCTURE);
    CHECK(!result.diagnostic.has_declared_component_type);
    CHECK(!result.component_records_valid);
    CHECK(result.component_count == 0);
    return true;
}

bool typed_fwsc_error_classification() {
    inspection::Result result;
    auto table_crc_bytes = make_fwsc({{"part.bin", 77, 0, std::vector<uint8_t>(32, 1)}});
    std::vector<uint8_t> logical = deweave(table_crc_bytes);
    logical[0x40 + 8] ^= 1;
    reweave(logical, &table_crc_bytes);
    MemoryStream table_crc(std::move(table_crc_bytes));
    CHECK(inspect_ok(table_crc, &result, {nullptr, 0}));
    CHECK(result.outcome == inspection::OUTCOME_CORRUPTED);
    CHECK(result.integrity == inspection::INTEGRITY_FAILED);
    CHECK(result.error == inspection::ERROR_INTEGRITY_FAILED);
    CHECK(result.installation_authority == inspection::INSTALLATION_AUTHORITY_NONE);
    CHECK(!result.component_records_valid);
    CHECK(result.component_count == 0);

    auto range_bytes = make_fwsc({{"part.bin", 77, 0, std::vector<uint8_t>(32, 1)}});
    set_first_component_range(&range_bytes, UINT32_MAX - 15u, 32u);
    MemoryStream range(std::move(range_bytes));
    CHECK(inspect_ok(range, &result, {nullptr, 0}));
    CHECK(result.outcome == inspection::OUTCOME_MALFORMED);
    CHECK(result.integrity == inspection::INTEGRITY_NOT_AVAILABLE);
    CHECK(result.error == inspection::ERROR_MALFORMED_HEADER);
    CHECK(result.installation_authority == inspection::INSTALLATION_AUTHORITY_NONE);
    CHECK(!result.component_records_valid);
    CHECK(result.component_count == 0);
    return true;
}

struct CancelState {
    unsigned polls = 0;
    unsigned cancel_at = 0;
};

bool cancel_at(void *context) {
    CancelState &state = *static_cast<CancelState *>(context);
    ++state.polls;
    return state.cancel_at && state.polls >= state.cancel_at;
}

struct SizeState {
    uint32_t size = 0;
    unsigned probes = 0;
    unsigned change_at = 0;
};

bool probe_size(void *context, uint32_t *size) {
    SizeState &state = *static_cast<SizeState *>(context);
    ++state.probes;
    if (state.change_at && state.probes >= state.change_at) ++state.size;
    *size = state.size;
    return true;
}

inspection::ErrorCategory short_read_error(void *) { return inspection::ERROR_SHORT_READ; }
inspection::ErrorCategory seek_error(void *) { return inspection::ERROR_SEEK_FAILED; }
void mark_closed(void *context) { *static_cast<bool *>(context) = true; }

struct StageState {
    inspection::Stage seen[8] = {};
    uint8_t count = 0;
};

void record_stage(void *context, inspection::Stage stage) {
    StageState &state = *static_cast<StageState *>(context);
    if (state.count < sizeof(state.seen) / sizeof(state.seen[0])) state.seen[state.count++] = stage;
}

bool streaming_failures_and_cancellation() {
    ProfileFixture fixture;
    inspection::Result result;
    inspection::Options options;
    result.diagnostic.category = inspection::DIAGNOSTIC_OPAQUE_COMPONENTS;
    result.diagnostic.has_component_ordinal = true;
    result.diagnostic.component_ordinal = 7;
    result.diagnostic.has_declared_component_type = true;
    result.diagnostic.declared_component_type = 101;
    result.diagnostic.affected_component_count = 1;
    CancelState cancel{0, 1};
    options.cancel = cancel_at;
    options.cancel_context = &cancel;
    bool closed = false;
    options.close = mark_closed;
    options.close_context = &closed;
    MemoryStream before(fixture.bytes);
    CHECK(inspect_ok(before, &result, {&fixture.profile, 1}, options));
    CHECK(result.outcome == inspection::OUTCOME_CANCELLED);
    CHECK(result.cancelled);
    CHECK(result.diagnostic.category == inspection::DIAGNOSTIC_CANCELLED_INSPECTION);
    CHECK(!result.diagnostic.has_component_ordinal);
    CHECK(!result.diagnostic.has_declared_component_type);
    CHECK(result.profile_id[0] == 0);
    CHECK(!result.component_records_valid);
    CHECK(result.component_count == 0);
    CHECK(closed);

    cancel = {0, 8};
    closed = false;
    MemoryStream during(fixture.bytes);
    CHECK(inspect_ok(during, &result, {&fixture.profile, 1}, options));
    CHECK(result.outcome == inspection::OUTCOME_CANCELLED);
    CHECK(result.integrity != inspection::INTEGRITY_FAILED);
    CHECK(!result.component_records_valid);
    CHECK(result.component_count == 0);
    CHECK(closed);

    MemoryStream short_read(fixture.bytes);
    short_read.fail_after = 2;
    options = inspection::Options{};
    options.error_probe = short_read_error;
    CHECK(inspect_ok(short_read, &result, {&fixture.profile, 1}, options));
    CHECK(result.error == inspection::ERROR_SHORT_READ);
    CHECK(result.outcome == inspection::OUTCOME_UNKNOWN);
    CHECK(result.diagnostic.category == inspection::DIAGNOSTIC_IO_FAILURE);
    CHECK(!result.component_records_valid);
    CHECK(result.component_count == 0);

    MemoryStream failed_seek(fixture.bytes);
    failed_seek.fail_after = 1;
    options = inspection::Options{};
    options.error_probe = seek_error;
    CHECK(inspect_ok(failed_seek, &result, {&fixture.profile, 1}, options));
    CHECK(result.error == inspection::ERROR_SEEK_FAILED);
    CHECK(result.outcome == inspection::OUTCOME_UNKNOWN);
    CHECK(!result.component_records_valid);
    CHECK(result.component_count == 0);

    SizeState changing{static_cast<uint32_t>(fixture.bytes.size()), 0, 4};
    options = inspection::Options{};
    options.size_probe = probe_size;
    options.size_probe_context = &changing;
    MemoryStream changed(fixture.bytes);
    CHECK(inspect_ok(changed, &result, {&fixture.profile, 1}, options));
    CHECK(result.error == inspection::ERROR_FILE_SIZE_CHANGED);
    CHECK(result.file_size == fixture.bytes.size() + 1u);
    CHECK(result.profile_id[0] == 0);
    CHECK(!result.component_records_valid);
    CHECK(result.component_count == 0);
    return true;
}

bool bounds_repeatability_and_registry() {
    inspection::Result result;
    SparseStream boundary(inspection::MAX_INPUT_SIZE);
    CHECK(inspect_ok(boundary, &result, {nullptr, 0}));
    CHECK(result.error != inspection::ERROR_FILE_TOO_LARGE);
    SparseStream oversized(inspection::MAX_INPUT_SIZE + 1u);
    CHECK(inspect_ok(oversized, &result, {nullptr, 0}));
    CHECK(result.error == inspection::ERROR_FILE_TOO_LARGE);

    SparseStream invalid_options(16);
    inspection::Workspace invalid_workspace;
    inspection::Options invalid;
    invalid.maximum_size = inspection::MAX_INPUT_SIZE + 1u;
    bool invalid_closed = false;
    invalid.close = mark_closed;
    invalid.close_context = &invalid_closed;
    CHECK(!inspection::inspect(invalid_options, &result, &invalid_workspace, invalid));
    CHECK(result.error == inspection::ERROR_INVALID_ARGUMENT);
    CHECK(invalid_closed);

    ProfileFixture fixture;
    MemoryStream source(fixture.bytes);
    inspection::Workspace workspace;
    inspection::Result first, second;
    CHECK(inspection::inspect(source, {&fixture.profile, 1}, &first, &workspace));
    source.reads = 0;
    source.maximum_read = 0;
    CHECK(inspection::inspect(source, {&fixture.profile, 1}, &second, &workspace));
    CHECK(first.detection == second.detection);
    CHECK(first.status == second.status);
    CHECK(first.outcome == second.outcome);
    CHECK(first.structure == second.structure);
    CHECK(first.integrity == second.integrity);
    CHECK(first.confidence == second.confidence);
    CHECK(first.error == second.error);
    CHECK(first.file_size == second.file_size);
    CHECK(first.component_count == second.component_count);
    CHECK(component_records_match(first, second));
    CHECK(strcmp(first.family_id, second.family_id) == 0);
    CHECK(strcmp(first.profile_id, second.profile_id) == 0);
    CHECK(strcmp(first.release_id, second.release_id) == 0);
    CHECK(strcmp(first.format_identity, second.format_identity) == 0);
    CHECK(strcmp(first.detail, second.detail) == 0);
    CHECK(memcmp(&first.diagnostic, &second.diagnostic, sizeof(first.diagnostic)) == 0);
    CHECK(source.maximum_read <= fm1pkg::STREAM_BUFFER_SIZE);

    const fm1pkg::portable::RegistryView registry = fm1pkg::portable::profile_registry();
    CHECK(registry.count == 3);
    CHECK(strcmp(registry.profiles[0].source.profile_id, "sloop.felucca.2.8.5") == 0);
    CHECK(strcmp(registry.profiles[1].source.profile_id, "transitfm1.0.1.4") == 0);
    CHECK(strcmp(registry.profiles[2].source.profile_id, "felucca.1.8.2") == 0);
    return true;
}

bool repeated_inspections_clear_component_diagnostics() {
    inspection::Result result;
    inspection::Workspace workspace;
    MemoryStream limited(make_fwsc({{"limited.bin", 101, 0, std::vector<uint8_t>(32, 1)}}));
    CHECK(inspection::inspect(limited, {nullptr, 0}, &result, &workspace));
    CHECK(result.outcome == inspection::OUTCOME_UNKNOWN);
    CHECK(result.status == inspection::STATUS_COMPLETE);
    CHECK(result.error == inspection::ERROR_NONE);
    CHECK(result.diagnostic.category == inspection::DIAGNOSTIC_OPAQUE_COMPONENTS);
    CHECK(result.diagnostic.has_declared_component_type);
    CHECK(result.component_records_valid);
    CHECK(result.component_count == 1);

    MemoryStream ordinary(make_fwsc({{"ordinary.bin", 77, 0, std::vector<uint8_t>(32, 2)}}));
    CHECK(inspection::inspect(ordinary, {nullptr, 0}, &result, &workspace));
    CHECK(result.outcome == inspection::OUTCOME_UNKNOWN);
    CHECK(result.diagnostic.category == inspection::DIAGNOSTIC_UNKNOWN_RELEASE);
    CHECK(!result.diagnostic.has_component_ordinal);
    CHECK(!result.diagnostic.has_declared_component_type);
    CHECK(result.diagnostic.affected_component_count == 0);
    CHECK(result.component_records_valid);
    CHECK(result.component_count == 1);
    CHECK(strcmp(result.components[0].name, "ordinary.bin") == 0);
    CHECK(result.components[0].declared_type == 77);
    CHECK(result.components[1].name[0] == 0);
    CHECK(result.installation_authority == inspection::INSTALLATION_AUTHORITY_NONE);

    MemoryStream raw(std::vector<uint8_t>(0x8000, 0xA5));
    CHECK(inspection::inspect(raw, {nullptr, 0}, &result, &workspace));
    CHECK(!result.component_records_valid);
    CHECK(result.component_count == 0);
    CHECK(result.components[0].name[0] == 0);
    return true;
}

bool truthful_stage_notifications() {
    inspection::Result result;
    inspection::Options options;
    StageState raw_stages;
    options.stage = record_stage;
    options.stage_context = &raw_stages;
    MemoryStream raw(std::vector<uint8_t>(0x8000, 0xA5));
    CHECK(inspect_ok(raw, &result, {nullptr, 0}, options));
    CHECK(raw_stages.count >= 4);
    CHECK(raw_stages.seen[0] == inspection::STAGE_PREPARING);
    CHECK(raw_stages.seen[1] == inspection::STAGE_DETECTING_FORMAT);
    CHECK(raw_stages.seen[raw_stages.count - 2] == inspection::STAGE_CLASSIFYING_RAW);
    CHECK(raw_stages.seen[raw_stages.count - 1] == inspection::STAGE_FINALISING);

    StageState fwsc_stages;
    options.stage_context = &fwsc_stages;
    MemoryStream fwsc(make_fwsc({{"part.bin", 77, 0, std::vector<uint8_t>(64, 1)}}));
    CHECK(inspect_ok(fwsc, &result, {nullptr, 0}, options));
    bool saw_fwsc = false;
    for (uint8_t i = 0; i < fwsc_stages.count; ++i) {
        if (fwsc_stages.seen[i] == inspection::STAGE_INSPECTING_FWSC) saw_fwsc = true;
    }
    CHECK(saw_fwsc);
    CHECK(strcmp(inspection::stage_name(inspection::STAGE_INSPECTING_FWSC),
                 "Validating FWSC and recognition") == 0);
    return true;
}

void run(const char *name, bool (*test)()) {
    if (test()) {
        ++passed;
        printf("PASS %s\n", name);
    } else {
        ++failed;
        printf("FAIL %s\n", name);
    }
}

}  // namespace

int main() {
    run("content detection", content_detection);
    run("FWSC detection ignores filename", fwsc_detection_ignores_filename);
    run("verified component records are owned and ordered", verified_component_records_are_owned_and_ordered);
    run("component record capacity is exact", component_record_capacity_is_exact);
    run("recognition levels", recognition_levels);
    run("malformed corrupted and opaque", malformed_corrupted_and_opaque);
    run("opaque component diagnostics", opaque_component_diagnostics);
    run("typed FWSC error classification", typed_fwsc_error_classification);
    run("streaming failures and cancellation", streaming_failures_and_cancellation);
    run("bounds repeatability and registry", bounds_repeatability_and_registry);
    run("repeated inspections clear component diagnostics", repeated_inspections_clear_component_diagnostics);
    run("truthful stage notifications", truthful_stage_notifications);
    printf("sizeof(ComponentRecord)=%zu sizeof(Result)=%zu sizeof(Workspace)=%zu\n",
           sizeof(inspection::ComponentRecord), sizeof(inspection::Result),
           sizeof(inspection::Workspace));
    printf("%d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}