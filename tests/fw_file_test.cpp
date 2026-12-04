#include "fw_file.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>
#include <limits>

namespace {

struct MemoryStream : fw::Stream {
    std::vector<uint8_t> data;

    explicit MemoryStream(std::vector<uint8_t> bytes) : data(std::move(bytes)) { size = (uint32_t)data.size(); }

    bool read_at(uint32_t offset, uint8_t *buf, size_t len) override {
        if (offset > data.size() || len > data.size() - offset) return false;
        memcpy(buf, data.data() + offset, len);
        return true;
    }
};

struct RevisionStream : MemoryStream {
    explicit RevisionStream(std::vector<uint8_t> bytes) : MemoryStream(std::move(bytes)) {}
    uint32_t source_revision() const override { return revision; }
    uint32_t revision = 1;
};

struct TestComponent {
    std::string name;
    uint16_t type;
    uint16_t index;
    std::vector<uint8_t> data;
};

static int passed;
static int failed;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                                      \
            return false;                                                                                              \
        }                                                                                                              \
    } while (0)

void put16(std::vector<uint8_t> &b, size_t at, uint16_t value) {
    b[at] = (uint8_t)value;
    b[at + 1] = (uint8_t)(value >> 8);
}

void put32(std::vector<uint8_t> &b, size_t at, uint32_t value) {
    b[at] = (uint8_t)value;
    b[at + 1] = (uint8_t)(value >> 8);
    b[at + 2] = (uint8_t)(value >> 16);
    b[at + 3] = (uint8_t)(value >> 24);
}

std::vector<uint8_t> make_fwsc(const std::vector<TestComponent> &components, const char *identity = "FM-1_999") {
    const size_t table_end = 0x40 + components.size() * 0x50;
    size_t logical_size = table_end;
    for (const auto &component : components) logical_size += component.data.size();
    if (logical_size < 0x1000) logical_size = 0x1000;
    std::vector<uint8_t> logical(logical_size, 0xFF);

    size_t data_at = table_end;
    std::vector<uint8_t> encrypted_list(components.size() * 0x50);
    for (size_t i = 0; i < components.size(); i++) {
        const auto &component = components[i];
        std::vector<uint8_t> entry(0x50, 0);
        put16(entry, 0, component.type);
        put16(entry, 2, component.index);
        put16(entry, 4, fw::crc16_update(0, component.data.data(), component.data.size()));
        put32(entry, 8, (uint32_t)data_at);
        put32(entry, 12, (uint32_t)component.data.size());
        memcpy(entry.data() + 0x40, component.name.data(), component.name.size() < 16 ? component.name.size() : 16);
        fw::enc(entry.data(), entry.size(), 0xFFFF);
        memcpy(encrypted_list.data() + i * 0x50, entry.data(), entry.size());
        memcpy(logical.data() + data_at, component.data.data(), component.data.size());
        data_at += component.data.size();
    }
    memcpy(logical.data() + 0x40, encrypted_list.data(), encrypted_list.size());

    std::vector<uint8_t> head(0x40, 0);
    put16(head, 2, fw::crc16_update(0, encrypted_list.data(), encrypted_list.size()));
    put32(head, 4, (uint32_t)logical.size());
    put16(head, 8, (uint16_t)components.size());
    put16(head, 0, fw::crc16_update(0, head.data() + 2, head.size() - 2));
    fw::enc(head.data(), head.size(), 0xFFFF);
    memcpy(logical.data(), head.data(), head.size());

    constexpr size_t woven_blocks = 20;
    constexpr size_t keep = 0x2F;
    constexpr size_t block = 0x30;
    std::vector<uint8_t> physical(logical.size() + woven_blocks, 0xFF);
    size_t id_len = strlen(identity);
    for (size_t i = 0; i < woven_blocks; i++) {
        memcpy(physical.data() + i * block, logical.data() + i * keep, keep);
        physical[i * block + keep] = i < id_len ? (uint8_t)(identity[i] + i + 1) : 0x7D;
    }
    memcpy(physical.data() + woven_blocks * block, logical.data() + woven_blocks * keep,
           logical.size() - woven_blocks * keep);
    return physical;
}

std::vector<uint8_t> flash_data() {
    std::vector<uint8_t> data(0x5000);
    for (size_t i = 0; i < data.size(); i++) data[i] = (uint8_t)(i * 13 + 7);
    return data;
}

std::vector<uint8_t> deweave(const std::vector<uint8_t> &physical) {
    std::vector<uint8_t> logical(physical.size() - 20);
    for (size_t i = 0; i < 20; ++i) memcpy(logical.data() + i * 0x2F, physical.data() + i * 0x30, 0x2F);
    memcpy(logical.data() + 20 * 0x2F, physical.data() + 20 * 0x30, logical.size() - 20 * 0x2F);
    return logical;
}

void reweave(const std::vector<uint8_t> &logical, std::vector<uint8_t> *physical) {
    for (size_t i = 0; i < 20; ++i) memcpy(physical->data() + i * 0x30, logical.data() + i * 0x2F, 0x2F);
    memcpy(physical->data() + 20 * 0x30, logical.data() + 20 * 0x2F, logical.size() - 20 * 0x2F);
}

void repair_table_and_header(std::vector<uint8_t> *logical, uint16_t count) {
    std::vector<uint8_t> head(logical->begin(), logical->begin() + 0x40);
    fw::enc(head.data(), head.size(), 0xFFFF);
    put16(head, 2, fw::crc16_update(0, logical->data() + 0x40, (size_t)count * 0x50));
    put16(head, 0, fw::crc16_update(0, head.data() + 2, head.size() - 2));
    fw::enc(head.data(), head.size(), 0xFFFF);
    memcpy(logical->data(), head.data(), head.size());
}

void set_component_range(std::vector<uint8_t> *physical, uint16_t ordinal,
                         uint32_t offset, uint32_t size) {
    std::vector<uint8_t> logical = deweave(*physical);
    std::vector<uint8_t> head(logical.begin(), logical.begin() + 0x40);
    fw::enc(head.data(), head.size(), 0xFFFF);
    const uint16_t count = (uint16_t)(head[8] | ((uint16_t)head[9] << 8));
    const size_t entry_at = 0x40 + (size_t)ordinal * 0x50;
    std::vector<uint8_t> entry(logical.begin() + entry_at, logical.begin() + entry_at + 0x50);
    fw::enc(entry.data(), entry.size(), 0xFFFF);
    const uint32_t old_offset = (uint32_t)entry[8] | ((uint32_t)entry[9] << 8) |
                                ((uint32_t)entry[10] << 16) | ((uint32_t)entry[11] << 24);
    const uint32_t old_size = (uint32_t)entry[12] | ((uint32_t)entry[13] << 8) |
                              ((uint32_t)entry[14] << 16) | ((uint32_t)entry[15] << 24);
    if (size != 0 && size <= old_size && old_offset <= logical.size() &&
        size <= logical.size() - old_offset && offset <= logical.size() && size <= logical.size() - offset)
        memmove(logical.data() + offset, logical.data() + old_offset, size);
    put32(entry, 8, offset);
    put32(entry, 12, size);
    if (offset <= logical.size() && size <= logical.size() - offset)
        put16(entry, 4, fw::crc16_update(0, logical.data() + offset, size));
    fw::enc(entry.data(), entry.size(), 0xFFFF);
    memcpy(logical.data() + entry_at, entry.data(), entry.size());
    repair_table_and_header(&logical, count);
    reweave(logical, physical);
}

void set_uninterpreted_header_byte(std::vector<uint8_t> *physical, size_t offset, uint8_t value) {
    std::vector<uint8_t> logical = deweave(*physical);
    std::vector<uint8_t> head(logical.begin(), logical.begin() + 0x40);
    fw::enc(head.data(), head.size(), 0xFFFF);
    head[offset] = value;
    put16(head, 0, fw::crc16_update(0, head.data() + 2, head.size() - 2));
    fw::enc(head.data(), head.size(), 0xFFFF);
    memcpy(logical.data(), head.data(), head.size());
    reweave(logical, physical);
}

bool has_observation(const fw::PackageContents &contents, fw::StructuralObservationCode code) {
    for (uint8_t i = 0; i < contents.observation_count; ++i) {
        if (contents.observations[i].code == code) return true;
    }
    return false;
}

bool observations_equal(const fw::StructuralObservation &left,
                        const fw::StructuralObservation &right) {
    return left.code == right.code && left.severity == right.severity &&
           left.has_component_ordinal == right.has_component_ordinal &&
           left.has_related_component_ordinal == right.has_related_component_ordinal &&
           left.component_ordinal == right.component_ordinal &&
           left.related_component_ordinal == right.related_component_ordinal &&
           left.logical_offset == right.logical_offset && left.length == right.length;
}

bool components_equal(const fw::ComponentInfo &left, const fw::ComponentInfo &right) {
    return strcmp(left.name, right.name) == 0 && left.type == right.type &&
           left.index == right.index && left.declared_crc == right.declared_crc &&
           left.calculated_crc == right.calculated_crc &&
           left.logical_offset == right.logical_offset &&
           left.package_offset == right.package_offset && left.size == right.size &&
           left.package_contiguous == right.package_contiguous &&
           left.crc_valid == right.crc_valid &&
           left.recognized_by_flasher == right.recognized_by_flasher &&
           left.destination_known == right.destination_known &&
           left.destination == right.destination;
}

bool contents_equal(const fw::PackageContents &left, const fw::PackageContents &right) {
    if (strcmp(left.identity, right.identity) != 0 || strcmp(left.model, right.model) != 0 ||
        left.logical_size != right.logical_size || left.declared_size != right.declared_size ||
        left.ufw_woven_blocks != right.ufw_woven_blocks ||
        left.component_count != right.component_count ||
        left.observation_count != right.observation_count ||
        left.observations_truncated != right.observations_truncated)
        return false;
    for (uint8_t i = 0; i < fw::MAX_STRUCTURAL_OBSERVATIONS; ++i) {
        if (!observations_equal(left.observations[i], right.observations[i])) return false;
    }
    for (uint16_t i = 0; i < fw::MAX_COMPONENTS; ++i) {
        if (!components_equal(left.components[i], right.components[i])) return false;
    }
    return true;
}

bool inspect_ok(MemoryStream &stream, fw::PackageContents *contents) {
    char err[128] = {};
    bool ok = fw::inspect_components(stream, contents, err, sizeof(err));
    if (!ok) fprintf(stderr, "inspect_components: %s\n", err);
    return ok;
}

bool valid_single_component() {
    MemoryStream stream(make_fwsc({{"flash.bin", 0, 3, flash_data()}}));
    fw::PackageContents contents;
    CHECK(inspect_ok(stream, &contents));
    CHECK(contents.component_count == 1);
    CHECK(strcmp(contents.identity, "FM-1_999") == 0);
    CHECK(strcmp(contents.components[0].name, "flash.bin") == 0);
    CHECK(contents.components[0].type == 0);
    CHECK(contents.components[0].index == 3);
    CHECK(contents.components[0].recognized_by_flasher);
    CHECK(contents.components[0].crc_valid);
    CHECK(!contents.components[0].destination_known);
    CHECK(contents.declared_size == contents.logical_size);
    CHECK(contents.components[0].logical_offset + contents.components[0].size == contents.logical_size);
    CHECK(!has_observation(contents, fw::OBSERVATION_TRAILING_UNREFERENCED_BYTES));
    return true;
}

bool valid_multipart_package() {
    std::vector<uint8_t> ota(777, 0xA5);
    MemoryStream stream(make_fwsc({{"flash.bin", 0, 0, flash_data()}, {"ota.bin", 1, 1, ota}}));
    fw::PackageContents contents;
    CHECK(inspect_ok(stream, &contents));
    CHECK(contents.component_count == 2);
    CHECK(strcmp(contents.components[1].name, "ota.bin") == 0);
    CHECK(contents.components[1].size == ota.size());
    CHECK(contents.components[1].crc_valid);
    CHECK(!contents.components[1].recognized_by_flasher);
    return true;
}

bool unknown_component() {
    std::vector<uint8_t> unknown(19, 0x42);
    MemoryStream stream(make_fwsc({{"mystery.dat", 0xCAFE, 9, unknown}}));
    fw::PackageContents contents;
    CHECK(inspect_ok(stream, &contents));
    CHECK(contents.component_count == 1);
    CHECK(contents.components[0].type == 0xCAFE);
    CHECK(contents.components[0].crc_valid);
    CHECK(!contents.components[0].recognized_by_flasher);
    CHECK(!contents.components[0].destination_known);
    return true;
}

bool unknown_component_types_101_and_102() {
    MemoryStream stream(make_fwsc({{"type101.bin", 101, 0, std::vector<uint8_t>(11, 1)},
                                   {"type102.bin", 102, 1, std::vector<uint8_t>(13, 2)}}));
    fw::PackageContents contents;
    CHECK(inspect_ok(stream, &contents));
    CHECK(contents.components[0].type == 101);
    CHECK(contents.components[1].type == 102);
    CHECK(contents.components[0].crc_valid && contents.components[1].crc_valid);
    return true;
}

bool truncated_header() {
    MemoryStream stream(std::vector<uint8_t>(63, 0));
    fw::PackageContents contents;
    char err[128] = {};
    CHECK(!fw::inspect_components(stream, &contents, err, sizeof(err)));
    return true;
}

bool truncated_component_data() {
    auto bytes = make_fwsc({{"flash.bin", 0, 0, flash_data()}});
    bytes.resize(bytes.size() - 100);
    MemoryStream stream(std::move(bytes));
    fw::PackageContents contents;
    char err[128] = {};
    CHECK(!fw::inspect_components(stream, &contents, err, sizeof(err)));
    return true;
}

bool invalid_offset() {
    auto bytes = make_fwsc({{"flash.bin", 0, 0, flash_data()}});
    MemoryStream stream(std::move(bytes));
    // Decrypt, corrupt and re-encrypt the first logical table entry, then repair list/header CRCs.
    std::vector<uint8_t> logical(stream.size - 20);
    for (size_t i = 0; i < 20; i++) memcpy(logical.data() + i * 0x2F, stream.data.data() + i * 0x30, 0x2F);
    memcpy(logical.data() + 20 * 0x2F, stream.data.data() + 20 * 0x30, logical.size() - 20 * 0x2F);
    std::vector<uint8_t> entry(logical.begin() + 0x40, logical.begin() + 0x90);
    fw::enc(entry.data(), entry.size(), 0xFFFF);
    put32(entry, 8, 0xFFFFFFF0u);
    put32(entry, 12, 0x40u);
    fw::enc(entry.data(), entry.size(), 0xFFFF);
    memcpy(logical.data() + 0x40, entry.data(), entry.size());
    std::vector<uint8_t> head(logical.begin(), logical.begin() + 0x40);
    fw::enc(head.data(), head.size(), 0xFFFF);
    put16(head, 2, fw::crc16_update(0, logical.data() + 0x40, 0x50));
    put16(head, 0, fw::crc16_update(0, head.data() + 2, head.size() - 2));
    fw::enc(head.data(), head.size(), 0xFFFF);
    memcpy(logical.data(), head.data(), head.size());
    for (size_t i = 0; i < 20; i++) memcpy(stream.data.data() + i * 0x30, logical.data() + i * 0x2F, 0x2F);
    memcpy(stream.data.data() + 20 * 0x30, logical.data() + 20 * 0x2F, logical.size() - 20 * 0x2F);

    fw::PackageContents contents;
    char err[128] = {};
    CHECK(!fw::inspect_components(stream, &contents, err, sizeof(err)));
    return true;
}

bool malformed_count_overflow() {
    auto bytes = make_fwsc({{"flash.bin", 0, 0, flash_data()}});
    MemoryStream stream(std::move(bytes));
    std::vector<uint8_t> head(0x40);
    for (size_t i = 0; i < 0x40; i++) {
        size_t block = i / 0x2F, in_block = i % 0x2F;
        head[i] = stream.data[block * 0x30 + in_block];
    }
    fw::enc(head.data(), head.size(), 0xFFFF);
    put16(head, 8, 0xFFFF);
    put16(head, 0, fw::crc16_update(0, head.data() + 2, head.size() - 2));
    fw::enc(head.data(), head.size(), 0xFFFF);
    for (size_t i = 0; i < 0x40; i++) {
        size_t block = i / 0x2F, in_block = i % 0x2F;
        stream.data[block * 0x30 + in_block] = head[i];
    }
    fw::PackageContents contents;
    char err[128] = {};
    CHECK(!fw::inspect_components(stream, &contents, err, sizeof(err)));
    return true;
}

bool invalid_declared_size() {
    auto bytes = make_fwsc({{"flash.bin", 0, 0, flash_data()}});
    MemoryStream stream(std::move(bytes));
    std::vector<uint8_t> head(0x40);
    for (size_t i = 0; i < head.size(); i++) {
        size_t block = i / 0x2F, in_block = i % 0x2F;
        head[i] = stream.data[block * 0x30 + in_block];
    }
    fw::enc(head.data(), head.size(), 0xFFFF);
    put32(head, 4, stream.size + 0x1000);
    put16(head, 0, fw::crc16_update(0, head.data() + 2, head.size() - 2));
    fw::enc(head.data(), head.size(), 0xFFFF);
    for (size_t i = 0; i < head.size(); i++) {
        size_t block = i / 0x2F, in_block = i % 0x2F;
        stream.data[block * 0x30 + in_block] = head[i];
    }
    fw::PackageContents contents;
    char err[128] = {};
    CHECK(!fw::inspect_components(stream, &contents, err, sizeof(err)));
    return true;
}

bool component_crc_mismatch() {
    auto bytes = make_fwsc({{"flash.bin", 0, 0, flash_data()}});
    bytes.back() ^= 1;
    MemoryStream stream(std::move(bytes));
    fw::PackageContents contents;
    char err[128] = {};
    CHECK(!fw::inspect_components(stream, &contents, err, sizeof(err)));
    return true;
}

bool typed_parser_errors_and_crc_precedence() {
    auto bytes = make_fwsc({{"flash.bin", 0, 0, flash_data()}});
    std::vector<uint8_t> logical = deweave(bytes);
    logical[0x40 + 8] ^= 1;
    reweave(logical, &bytes);
    MemoryStream bad_table_crc(std::move(bytes));
    fw::PackageContents contents;
    fw::ParserIssue issue;
    char err[128] = {};
    CHECK(!fw::inspect_components(bad_table_crc, &contents, err, sizeof(err), &issue));
    CHECK(issue.issue_class == fw::PARSER_ISSUE_INTEGRITY_FAILURE);
    CHECK(issue.code == fw::PARSER_ERROR_COMPONENT_TABLE_CRC);

    auto range_bytes = make_fwsc({{"flash.bin", 0, 0, flash_data()}});
    set_component_range(&range_bytes, 0, std::numeric_limits<uint32_t>::max() - 15u, 32u);
    MemoryStream bad_range(std::move(range_bytes));
    CHECK(!fw::inspect_components(bad_range, &contents, err, sizeof(err), &issue));
    CHECK(issue.issue_class == fw::PARSER_ISSUE_MALFORMED_STRUCTURE);
    CHECK(issue.code == fw::PARSER_ERROR_COMPONENT_RANGE);
    CHECK(issue.has_component_ordinal && issue.component_ordinal == 0);

    auto length_bytes = make_fwsc({{"flash.bin", 0, 0, flash_data()}});
    const uint32_t logical_size = (uint32_t)length_bytes.size() - 20u;
    set_component_range(&length_bytes, 0, logical_size - 8u, 16u);
    MemoryStream bad_length(std::move(length_bytes));
    CHECK(!fw::inspect_components(bad_length, &contents, err, sizeof(err), &issue));
    CHECK(issue.issue_class == fw::PARSER_ISSUE_MALFORMED_STRUCTURE);
    CHECK(issue.code == fw::PARSER_ERROR_COMPONENT_RANGE);
    return true;
}

bool structural_observations_are_informational() {
    std::vector<uint8_t> same(16, 0x5A);
    auto bytes = make_fwsc({{"first.bin", 7, 4, same}, {"second.bin", 8, 4, same},
                            {"empty.bin", 9, 9, {}}});
    std::vector<uint8_t> logical = deweave(bytes);
    const uint32_t first_offset = 0x40 + 3 * 0x50;
    (void)logical;
    set_component_range(&bytes, 1, first_offset, (uint32_t)same.size());
    set_uninterpreted_header_byte(&bytes, 10, 0xA5);
    MemoryStream stream(std::move(bytes));
    fw::PackageContents contents;
    CHECK(inspect_ok(stream, &contents));
    CHECK(contents.component_count == 3);
    CHECK(has_observation(contents, fw::OBSERVATION_COMPONENT_RANGES_OVERLAP));
    CHECK(has_observation(contents, fw::OBSERVATION_DUPLICATE_COMPONENT_INDEX));
    CHECK(has_observation(contents, fw::OBSERVATION_ZERO_LENGTH_COMPONENT));
    CHECK(has_observation(contents, fw::OBSERVATION_TRAILING_UNREFERENCED_BYTES));
    CHECK(has_observation(contents, fw::OBSERVATION_UNINTERPRETED_HEADER_BYTES_NONZERO));
    for (uint8_t i = 0; i < contents.observation_count; ++i)
        CHECK(contents.observations[i].severity == fw::OBSERVATION_INFORMATIONAL);
    return true;
}

bool metadata_overlap_gap_and_alignment_are_not_rejected() {
    auto bytes = make_fwsc({{"metadata.bin", 7, 0, {}},
                            {"odd.bin", 8, 1, std::vector<uint8_t>(7, 0x31)}});
    const uint32_t metadata_end = 0x40 + 2 * 0x50;
    const uint32_t odd_offset = metadata_end + 3;
    set_component_range(&bytes, 0, 0x11, 0);
    set_component_range(&bytes, 1, odd_offset, 7);
    MemoryStream stream(std::move(bytes));
    fw::PackageContents contents;
    CHECK(inspect_ok(stream, &contents));
    CHECK(contents.components[0].logical_offset == 0x11);
    CHECK(contents.components[1].logical_offset == odd_offset);
    CHECK(has_observation(contents, fw::OBSERVATION_COMPONENT_INTERSECTS_METADATA));
    CHECK(has_observation(contents, fw::OBSERVATION_UNREFERENCED_GAP));
    CHECK(has_observation(contents, fw::OBSERVATION_TRAILING_UNREFERENCED_BYTES));
    return true;
}

bool observation_capacity_repeatability_and_reset() {
    std::vector<TestComponent> components;
    for (uint16_t i = 0; i < fw::MAX_COMPONENTS; ++i)
        components.push_back({"empty.bin", 77, 0, {}});
    MemoryStream noisy(make_fwsc(components));
    fw::PackageContents first, second;
    CHECK(inspect_ok(noisy, &first));
    CHECK(first.observation_count == fw::MAX_STRUCTURAL_OBSERVATIONS);
    CHECK(first.observations_truncated);
    MemoryStream repeated(make_fwsc(components));
    CHECK(inspect_ok(repeated, &second));
    CHECK(contents_equal(first, second));

    MemoryStream ordinary(make_fwsc({{"part.bin", 77, 1, std::vector<uint8_t>(0x1000 - 0x90, 3)}}));
    CHECK(inspect_ok(ordinary, &second));
    CHECK(!second.observations_truncated);
    CHECK(second.observation_count == 0);
    return true;
}

bool empty_package() {
    MemoryStream stream({});
    fw::PackageContents contents;
    char err[128] = {};
    CHECK(!fw::inspect_components(stream, &contents, err, sizeof(err)));
    return true;
}

bool existing_flash_extraction_preserved() {
    auto flash = flash_data();
    MemoryStream stream(make_fwsc({{"flash.bin", 0, 0, flash}, {"extra.bin", 7, 1, std::vector<uint8_t>(33, 4)}}));
    fw::PackageInfo package;
    char err[128] = {};
    CHECK(fw::inspect(stream, "synthetic.fwsc", &package, err, sizeof(err)));
    CHECK(package.kind == fw::KIND_FWSC);
    CHECK(package.flash_len == flash.size());
    uint8_t buf[64];
    CHECK(fw::read_flash_bytes(stream, package, 0x1234, buf, sizeof(buf)));
    CHECK(memcmp(buf, flash.data() + 0x1234, sizeof(buf)) == 0);
    return true;
}

bool stream_revision_is_available_to_prepared_sources() {
    RevisionStream stream(make_fwsc({{"flash.bin", 0, 0, flash_data()}}));
    CHECK(stream.source_revision() == 1);
    ++stream.revision;
    CHECK(stream.source_revision() == 2);
    return true;
}

void run(const char *name, bool (*test)()) {
    if (test()) {
        passed++;
        printf("PASS %s\n", name);
    } else {
        failed++;
        printf("FAIL %s\n", name);
    }
}

}  // namespace

int main() {
    run("valid single-component package", valid_single_component);
    run("valid multipart package", valid_multipart_package);
    run("unknown component", unknown_component);
    run("unknown component types 101 and 102", unknown_component_types_101_and_102);
    run("truncated header", truncated_header);
    run("truncated component data", truncated_component_data);
    run("invalid offset", invalid_offset);
    run("malformed count/overflow", malformed_count_overflow);
    run("invalid declared size", invalid_declared_size);
    run("component CRC mismatch", component_crc_mismatch);
    run("typed parser errors and CRC precedence", typed_parser_errors_and_crc_precedence);
    run("structural observations are informational", structural_observations_are_informational);
    run("metadata overlap gap and alignment are not rejected", metadata_overlap_gap_and_alignment_are_not_rejected);
    run("observation capacity repeatability and reset", observation_capacity_repeatability_and_reset);
    run("empty package", empty_package);
    run("existing flash.bin extraction", existing_flash_extraction_preserved);
    run("stream revision available", stream_revision_is_available_to_prepared_sources);
    printf("%d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}