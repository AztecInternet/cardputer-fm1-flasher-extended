#include "artifact.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <limits>
#include <string>
#include <vector>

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

bool inspect_ok(MemoryStream &stream, artifact::Report *report) {
    char err[128] = {};
    bool ok = artifact::inspect(stream, report, err, sizeof(err));
    if (!ok) fprintf(stderr, "artifact::inspect: %s\n", err);
    return ok;
}

void mutate_logical_header(std::vector<uint8_t> &physical, void (*change)(std::vector<uint8_t> &)) {
    std::vector<uint8_t> head(0x40);
    for (size_t i = 0; i < head.size(); i++) {
        size_t block = i / 0x2F, in_block = i % 0x2F;
        head[i] = physical[block * 0x30 + in_block];
    }
    fw::enc(head.data(), head.size(), 0xFFFF);
    change(head);
    put16(head, 0, fw::crc16_update(0, head.data() + 2, head.size() - 2));
    fw::enc(head.data(), head.size(), 0xFFFF);
    for (size_t i = 0; i < head.size(); i++) {
        size_t block = i / 0x2F, in_block = i % 0x2F;
        physical[block * 0x30 + in_block] = head[i];
    }
}

void declare_wrong_size(std::vector<uint8_t> &head) { put32(head, 4, 0x12345678); }
void declare_too_many_components(std::vector<uint8_t> &head) { put16(head, 8, fw::MAX_COMPONENTS + 1); }

bool valid_single_component_fwsc() {
    MemoryStream stream(make_fwsc({{"flash.bin", 0, 0, flash_data()}}));
    artifact::Report report;
    CHECK(inspect_ok(stream, &report));
    CHECK(report.node_count == 2);
    const artifact::Node &root = report.nodes[report.root];
    CHECK(root.format == artifact::FORMAT_FWSC);
    CHECK(root.structure == artifact::STRUCTURE_VALID);
    CHECK(root.integrity == artifact::INTEGRITY_VERIFIED);
    CHECK(strcmp(root.identity, "FM-1_999") == 0);
    const artifact::Node &component = report.nodes[root.first_child];
    CHECK(strcmp(component.name, "flash.bin") == 0);
    CHECK(component.component_type == 0);
    CHECK(component.logical_offset > 0);
    CHECK(component.size == flash_data().size());
    CHECK(component.format == artifact::FORMAT_RAW_BINARY);
    CHECK(component.integrity == artifact::INTEGRITY_VERIFIED);
    return true;
}

bool valid_multipart_fwsc() {
    MemoryStream stream(make_fwsc({{"flash.bin", 0, 0, flash_data()},
                                   {"ota.bin", 100, 1, std::vector<uint8_t>(777, 0xA5)}}));
    artifact::Report report;
    CHECK(inspect_ok(stream, &report));
    const artifact::Node &root = report.nodes[report.root];
    CHECK(root.child_count == 2);
    uint16_t second = report.nodes[root.first_child].next_sibling;
    CHECK(second != artifact::NO_NODE);
    CHECK(strcmp(report.nodes[second].name, "ota.bin") == 0);
    CHECK(report.nodes[second].component_type == 100);
    CHECK(report.nodes[second].format == artifact::FORMAT_UNKNOWN_BINARY);
    return true;
}

bool unknown_valid_fwsc() {
    MemoryStream stream(make_fwsc({{"mystery.dat", 0xCAFE, 9, std::vector<uint8_t>(19, 0x42)}}, "MYSTERY_001"));
    artifact::Report report;
    CHECK(inspect_ok(stream, &report));
    CHECK(report.nodes[0].format == artifact::FORMAT_FWSC);
    CHECK(report.nodes[0].integrity == artifact::INTEGRITY_VERIFIED);
    CHECK(report.nodes[1].component_type == 0xCAFE);
    CHECK(report.nodes[1].format == artifact::FORMAT_UNKNOWN_BINARY);
    return true;
}

bool corrupted_fwsc() {
    auto bytes = make_fwsc({{"flash.bin", 0, 0, flash_data()}});
    // First component starts at logical UFW offset 0x90. It is still in the
    // woven area: physical block 3, byte 3.
    bytes[3 * 0x30 + 3] ^= 1;
    MemoryStream stream(std::move(bytes));
    artifact::Report report;
    CHECK(inspect_ok(stream, &report));
    CHECK(report.nodes[0].format == artifact::FORMAT_FWSC);
    CHECK(report.nodes[0].structure == artifact::STRUCTURE_MALFORMED);
    CHECK(report.nodes[0].integrity == artifact::INTEGRITY_FAILED);
    CHECK(strcmp(report.nodes[0].identity, "FM-1_999") == 0);
    CHECK(strstr(report.nodes[0].error, "CRC mismatch") != nullptr);
    return true;
}

bool truncated_fwsc() {
    auto bytes = make_fwsc({{"flash.bin", 0, 0, flash_data()}});
    bytes.resize(1000);
    MemoryStream stream(std::move(bytes));
    artifact::Report report;
    CHECK(inspect_ok(stream, &report));
    CHECK(report.nodes[0].format == artifact::FORMAT_FWSC);
    CHECK(report.nodes[0].structure == artifact::STRUCTURE_MALFORMED);
    CHECK(report.nodes[0].integrity == artifact::INTEGRITY_NOT_AVAILABLE);
    return true;
}

bool incorrect_declared_size() {
    auto bytes = make_fwsc({{"flash.bin", 0, 0, flash_data()}});
    mutate_logical_header(bytes, declare_wrong_size);
    MemoryStream stream(std::move(bytes));
    artifact::Report report;
    CHECK(inspect_ok(stream, &report));
    CHECK(report.nodes[0].format == artifact::FORMAT_FWSC);
    CHECK(report.nodes[0].structure == artifact::STRUCTURE_MALFORMED);
    CHECK(strstr(report.nodes[0].error, "UFW size") != nullptr);
    return true;
}

bool invalid_component_range() {
    auto bytes = make_fwsc({{"flash.bin", 0, 0, flash_data()}});
    // De-weave, corrupt the first component offset, then repair list/header CRCs.
    std::vector<uint8_t> logical(bytes.size() - 20);
    for (size_t i = 0; i < 20; i++) memcpy(logical.data() + i * 0x2F, bytes.data() + i * 0x30, 0x2F);
    memcpy(logical.data() + 20 * 0x2F, bytes.data() + 20 * 0x30, logical.size() - 20 * 0x2F);
    std::vector<uint8_t> entry(logical.begin() + 0x40, logical.begin() + 0x90);
    fw::enc(entry.data(), entry.size(), 0xFFFF);
    put32(entry, 8, 0xFFFFFFF0u);
    fw::enc(entry.data(), entry.size(), 0xFFFF);
    memcpy(logical.data() + 0x40, entry.data(), entry.size());
    std::vector<uint8_t> head(logical.begin(), logical.begin() + 0x40);
    fw::enc(head.data(), head.size(), 0xFFFF);
    put16(head, 2, fw::crc16_update(0, logical.data() + 0x40, 0x50));
    put16(head, 0, fw::crc16_update(0, head.data() + 2, head.size() - 2));
    fw::enc(head.data(), head.size(), 0xFFFF);
    memcpy(logical.data(), head.data(), head.size());
    for (size_t i = 0; i < 20; i++) memcpy(bytes.data() + i * 0x30, logical.data() + i * 0x2F, 0x2F);
    memcpy(bytes.data() + 20 * 0x30, logical.data() + 20 * 0x2F, logical.size() - 20 * 0x2F);

    MemoryStream stream(std::move(bytes));
    artifact::Report report;
    CHECK(inspect_ok(stream, &report));
    CHECK(report.nodes[0].format == artifact::FORMAT_FWSC);
    CHECK(report.nodes[0].structure == artifact::STRUCTURE_MALFORMED);
    CHECK(strstr(report.nodes[0].error, "outside package") != nullptr);
    return true;
}

bool raw_full_image() {
    MemoryStream stream(std::vector<uint8_t>(fw::FLASH_SIZE, 0xFF));
    artifact::Report report;
    CHECK(inspect_ok(stream, &report));
    CHECK(report.nodes[0].format == artifact::FORMAT_RAW_FLASH_IMAGE);
    CHECK(report.nodes[0].integrity == artifact::INTEGRITY_NOT_AVAILABLE);
    CHECK(report.warning_count == 1);
    CHECK(report.warnings[0].code == artifact::WARNING_UNVERIFIED_FULL_IMAGE);
    return true;
}

bool smaller_raw_binary() {
    MemoryStream stream(std::vector<uint8_t>(0x8000, 0x5A));
    artifact::Report report;
    CHECK(inspect_ok(stream, &report));
    CHECK(report.nodes[0].format == artifact::FORMAT_RAW_BINARY);
    CHECK(report.warnings[0].code == artifact::WARNING_UNVERIFIED_ALIGNED_BINARY);
    return true;
}

bool unknown_binary_content() {
    MemoryStream stream(std::vector<uint8_t>(123, 0x5A));
    artifact::Report report;
    CHECK(inspect_ok(stream, &report));
    CHECK(report.nodes[0].format == artifact::FORMAT_UNKNOWN_BINARY);
    CHECK(report.warnings[0].code == artifact::WARNING_UNKNOWN_FORMAT);
    return true;
}

bool subrange_reads() {
    std::vector<uint8_t> bytes(32);
    for (size_t i = 0; i < bytes.size(); i++) bytes[i] = (uint8_t)i;
    MemoryStream stream(std::move(bytes));
    artifact::SubrangeSource sub(stream, 7, 11);
    CHECK(sub.valid());
    CHECK(sub.size == 11);
    uint8_t out[5] = {};
    CHECK(sub.read_at(3, out, sizeof(out)));
    for (size_t i = 0; i < sizeof(out); i++) CHECK(out[i] == i + 10);
    return true;
}

bool out_of_bounds_reads() {
    MemoryStream stream(std::vector<uint8_t>(32, 0));
    artifact::SubrangeSource sub(stream, 8, 8);
    uint8_t out[2];
    CHECK(!sub.read_at(7, out, 2));
    CHECK(!sub.read_at(9, out, 0));
    artifact::SubrangeSource invalid(stream, 31, 2);
    CHECK(!invalid.valid());
    CHECK(!invalid.read_at(0, out, 1));
    return true;
}

bool integer_overflow_boundaries() {
    MemoryStream stream(std::vector<uint8_t>(32, 0));
    artifact::SubrangeSource a(stream, std::numeric_limits<uint32_t>::max(), 1);
    artifact::SubrangeSource b(stream, 16, std::numeric_limits<uint32_t>::max());
    CHECK(!a.valid());
    CHECK(!b.valid());
    uint8_t byte = 0;
    CHECK(!fw::read_ufw_bytes(stream, std::numeric_limits<uint32_t>::max(), 0, 0, &byte, 1));
    return true;
}

bool nesting_limit() {
    std::vector<uint8_t> nested = make_fwsc({{"leaf.dat", 7, 0, std::vector<uint8_t>(5, 1)}});
    for (int i = 0; i < 6; i++) nested = make_fwsc({{"nested.fwsc", 7, 0, nested}});
    MemoryStream stream(std::move(nested));
    artifact::Report report;
    CHECK(inspect_ok(stream, &report));
    bool saw_limit = false;
    for (uint16_t i = 0; i < report.warning_count; i++) {
        if (report.warnings[i].code == artifact::WARNING_NESTING_LIMIT) saw_limit = true;
    }
    CHECK(saw_limit);
    for (uint16_t i = 0; i < report.node_count; i++) CHECK(report.nodes[i].depth <= artifact::MAX_NESTING_DEPTH);
    return true;
}

bool component_and_node_limits() {
    auto too_many = make_fwsc({{"one", 1, 0, {1}}});
    mutate_logical_header(too_many, declare_too_many_components);
    MemoryStream bad_stream(std::move(too_many));
    artifact::Report bad_report;
    CHECK(inspect_ok(bad_stream, &bad_report));
    CHECK(bad_report.nodes[0].structure == artifact::STRUCTURE_MALFORMED);
    CHECK(strstr(bad_report.nodes[0].error, "component count") != nullptr);

    std::vector<TestComponent> many;
    for (uint16_t i = 0; i < fw::MAX_COMPONENTS; i++) {
        many.push_back({"part.dat", (uint16_t)(100 + i), i, std::vector<uint8_t>(1, (uint8_t)i)});
    }
    auto inner = make_fwsc(many, "INNER_001");
    MemoryStream stream(make_fwsc({{"a.fwsc", 1, 0, inner}, {"b.fwsc", 1, 1, inner}}, "OUTER_001"));
    artifact::Report report;
    CHECK(inspect_ok(stream, &report));
    CHECK(report.node_count == artifact::MAX_NODES);
    bool saw_limit = false;
    for (uint16_t i = 0; i < report.warning_count; i++) {
        if (report.warnings[i].code == artifact::WARNING_NODE_LIMIT) saw_limit = true;
    }
    CHECK(saw_limit);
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
    run("valid single-component FWSC", valid_single_component_fwsc);
    run("valid multipart FWSC", valid_multipart_fwsc);
    run("unknown valid FWSC", unknown_valid_fwsc);
    run("corrupted FWSC", corrupted_fwsc);
    run("truncated FWSC", truncated_fwsc);
    run("incorrect declared size", incorrect_declared_size);
    run("invalid component range", invalid_component_range);
    run("raw 1 MiB image", raw_full_image);
    run("smaller raw binary", smaller_raw_binary);
    run("unknown binary content", unknown_binary_content);
    run("subrange reads", subrange_reads);
    run("out-of-bounds reads", out_of_bounds_reads);
    run("integer overflow boundaries", integer_overflow_boundaries);
    run("nesting limit", nesting_limit);
    run("component and node limits", component_and_node_limits);
    printf("%d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}