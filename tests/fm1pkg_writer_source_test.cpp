#include "fm1pkg_writer_source.h"

#include <stdio.h>
#include <string.h>

#include <type_traits>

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
struct has_apply : std::false_type {};
template <typename T>
struct has_apply<T, std::void_t<decltype(&T::apply)>> : std::true_type {};

template <typename T, typename = void>
struct has_install_authority : std::false_type {};
template <typename T>
struct has_install_authority<T, std::void_t<decltype(&T::installation_authority)>> : std::true_type {};

static_assert(!has_apply<fm1pkg::portable::WriterSourceAdapter>::value,
              "the read-only adapter must not execute writer operations");
static_assert(!has_install_authority<fm1pkg::portable::WriterSourceAdapter>::value,
              "the adapter must not grant installation authority");

class FileStream : public fw::Stream {
public:
    ~FileStream() override {
        if (file_) fclose(file_);
    }

    bool open(const char *path) {
        file_ = fopen(path, "rb");
        if (!file_) return false;
        if (fseek(file_, 0, SEEK_END) != 0) return false;
        long length = ftell(file_);
        if (length < 0 || static_cast<unsigned long>(length) > UINT32_MAX) return false;
        size = static_cast<uint32_t>(length);
        return fseek(file_, 0, SEEK_SET) == 0;
    }

    bool read_at(uint32_t offset, uint8_t *buffer, size_t length) override {
        if (!file_ || offset > size || length > size - offset ||
            fseek(file_, static_cast<long>(offset), SEEK_SET) != 0) return false;
        return fread(buffer, 1, length, file_) == length;
    }

private:
    FILE *file_ = nullptr;
};

struct RecognisedFixture {
    FileStream stream;
    fm1pkg::StreamWorkspace workspace;
    fm1pkg::portable::RecognitionReport recognition;

    bool open() {
        if (!stream.open(".pio/firmware-packages/felucca-1.8.2.fwsc")) {
            fprintf(stderr, "Required fixture missing: .pio/firmware-packages/felucca-1.8.2.fwsc\n");
            return false;
        }
        char error[192] = {};
        if (!fm1pkg::portable::recognise_firmware(stream, &recognition, &workspace,
                                                  error, sizeof(error))) {
            fprintf(stderr, "Recognition failed: %s\n", error);
            return false;
        }
        return recognition.level == fm1pkg::portable::RECOGNITION_EXACT_MATCH;
    }
};

bool maps_application_sectors() {
    RecognisedFixture fixture;
    CHECK(fixture.open());
    fm1pkg::portable::WriterSourceAdapter adapter;
    char error[192] = {};
    CHECK(fm1pkg::portable::prepare_writer_source_adapter(
        fixture.stream, fixture.recognition, &adapter, &fixture.workspace,
        error, sizeof(error)));
    const writer::Source *source = adapter.source();
    CHECK(source != nullptr);
    CHECK(strcmp(source->name, "felucca.1.8.2") == 0);
    CHECK(source->lo == 0x4000);
    CHECK(source->hi == 0x93000);
    CHECK(source->keep_lo == source->keep_hi);

    const uint32_t addresses[] = {0x4000, 0x47000, 0x92000};
    for (uint32_t address : addresses) {
        uint8_t actual[writer::SECTOR] = {};
        uint8_t expected[writer::SECTOR] = {};
        CHECK(source->read_sector(source->ctx, address, actual, error, sizeof(error)));
        const fw::ComponentInfo &component = fixture.recognition.contents.components[0];
        CHECK(fw::read_ufw_bytes(fixture.stream,
                                 fixture.recognition.contents.ufw_woven_blocks,
                                 fixture.recognition.contents.logical_size,
                                 component.logical_offset + address,
                                 expected, sizeof(expected)));
        CHECK(memcmp(actual, expected, sizeof(actual)) == 0);
    }
    return true;
}

bool rejects_non_exact_and_unknown_profiles() {
    RecognisedFixture fixture;
    CHECK(fixture.open());
    fm1pkg::portable::WriterSourceAdapter adapter;
    char error[192] = {};

    fm1pkg::portable::RecognitionReport report = fixture.recognition;
    report.level = fm1pkg::portable::RECOGNITION_EXACT_LAYOUT_CANDIDATE;
    CHECK(!fm1pkg::portable::prepare_writer_source_adapter(
        fixture.stream, report, &adapter, &fixture.workspace, error, sizeof(error)));
    CHECK(adapter.source() == nullptr);

    report = fixture.recognition;
    fm1pkg::portable::Profile copied_profile = *report.selected_profile;
    copied_profile.source.profile_id = "unknown.profile";
    report.selected_profile = &copied_profile;
    CHECK(!fm1pkg::portable::prepare_writer_source_adapter(
        fixture.stream, report, &adapter, &fixture.workspace, error, sizeof(error)));
    CHECK(adapter.source() == nullptr);
    return true;
}

bool rejects_malformed_recognition_metadata() {
    RecognisedFixture fixture;
    CHECK(fixture.open());
    fm1pkg::portable::RecognitionReport report = fixture.recognition;
    report.contents.components[0].size--;
    fm1pkg::portable::WriterSourceAdapter adapter;
    char error[192] = {};
    CHECK(!fm1pkg::portable::prepare_writer_source_adapter(
        fixture.stream, report, &adapter, &fixture.workspace, error, sizeof(error)));
    CHECK(adapter.source() == nullptr);
    return true;
}

bool rejects_invalid_bounds_and_unsupported_operations() {
    RecognisedFixture fixture;
    CHECK(fixture.open());
    const fm1pkg::portable::Profile &registered = *fixture.recognition.selected_profile;
    fm1pkg::portable::ApplicationWriterMapping mapping;
    char error[192] = {};

    fm1pkg::portable::Operation operations[3];
    memcpy(operations, registered.operations.data, sizeof(operations));
    fm1pkg::portable::Profile malformed = registered;
    malformed.operations = {operations, 3};

    operations[1].destination_length -= 1;
    CHECK(!fm1pkg::portable::validate_application_writer_mapping(
        malformed, fixture.recognition.contents, &mapping, error, sizeof(error)));

    memcpy(operations, registered.operations.data, sizeof(operations));
    operations[1].type = "erase";
    CHECK(!fm1pkg::portable::validate_application_writer_mapping(
        malformed, fixture.recognition.contents, &mapping, error, sizeof(error)));
    return true;
}

bool rejects_out_of_range_sector_reads() {
    RecognisedFixture fixture;
    CHECK(fixture.open());
    fm1pkg::portable::WriterSourceAdapter adapter;
    char error[192] = {};
    CHECK(fm1pkg::portable::prepare_writer_source_adapter(
        fixture.stream, fixture.recognition, &adapter, &fixture.workspace,
        error, sizeof(error)));
    const writer::Source *source = adapter.source();
    CHECK(source != nullptr);
    uint8_t sector[writer::SECTOR] = {};
    CHECK(!source->read_sector(source->ctx, source->lo - writer::SECTOR,
                               sector, error, sizeof(error)));
    CHECK(!source->read_sector(source->ctx, source->hi,
                               sector, error, sizeof(error)));
    CHECK(!source->read_sector(source->ctx, source->lo + 1,
                               sector, error, sizeof(error)));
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
    run("maps bounded application sectors", maps_application_sectors);
    run("rejects non-exact and unknown profiles", rejects_non_exact_and_unknown_profiles);
    run("rejects malformed recognition metadata", rejects_malformed_recognition_metadata);
    run("rejects invalid bounds and unsupported operations", rejects_invalid_bounds_and_unsupported_operations);
    run("rejects out-of-range sector reads", rejects_out_of_range_sector_reads);
    printf("%d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}