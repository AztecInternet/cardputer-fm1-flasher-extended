#pragma once

#include "fm1pkg_profile_recognition.h"
#include "writer.h"

namespace fm1pkg {
namespace portable {

// Read-only description of the single application write represented by a
// multipart profile. This is mapping metadata only; it grants no installation
// authority and performs no device operation.
struct ApplicationWriterMapping {
    const PayloadRule *payload = nullptr;
    const Operation *operation = nullptr;
    uint16_t component_index = 0;
    uint32_t component_offset = 0;
    uint32_t component_size = 0;
    uint32_t source_offset = 0;
    uint32_t destination_start = 0;
    uint32_t length = 0;
};

// Validates the bounded application mapping declared by a profile against
// already inspected package contents. This function is read-only and does not
// establish profile trust, recognition, preflight success or write authority.
bool validate_application_writer_mapping(const Profile &profile,
                                         const fw::PackageContents &contents,
                                         ApplicationWriterMapping *mapping,
                                         char *error, size_t error_length);

class WriterSourceAdapter {
public:
    WriterSourceAdapter() = default;
    WriterSourceAdapter(const WriterSourceAdapter &) = delete;
    WriterSourceAdapter &operator=(const WriterSourceAdapter &) = delete;

    // Null until prepare_writer_source_adapter() succeeds.
    const writer::Source *source() const { return prepared_ ? &source_ : nullptr; }

private:
    static bool read_sector(void *context, uint32_t address,
                            uint8_t out[writer::SECTOR], char *error, size_t error_length);

    fw::Stream *stream_ = nullptr;
    writer::Source source_ = {};
    uint32_t source_size_ = 0;
    uint32_t woven_blocks_ = 0;
    uint32_t logical_size_ = 0;
    ApplicationWriterMapping mapping_ = {};
    bool prepared_ = false;

    friend bool prepare_writer_source_adapter(fw::Stream &, const RecognitionReport &,
                                              WriterSourceAdapter *, StreamWorkspace *,
                                              char *, size_t);
};

// Produces a read-only writer::Source for an exactly recognised, immutable
// registry profile. The caller must still obtain trusted recipe authority and
// pass independent preflight before any backend may use the returned source.
bool prepare_writer_source_adapter(fw::Stream &source,
                                   const RecognitionReport &recognition,
                                   WriterSourceAdapter *adapter,
                                   StreamWorkspace *workspace,
                                   char *error, size_t error_length);

}  // namespace portable
}  // namespace fm1pkg