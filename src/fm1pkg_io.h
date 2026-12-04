#pragma once

#include <stddef.h>
#include <stdint.h>

#include "fw_file.h"

namespace fm1pkg {

static constexpr size_t STREAM_BUFFER_SIZE = 2048;

struct Digest {
    uint8_t bytes[32] = {};
};

struct Sha256Context {
    uint32_t h[8];
    uint64_t total;
    uint8_t block[64];
    size_t used;
};

// Minimal sequential destination used by the portable packaging core. Writers
// report failure from write(), while position() lets the core detect partial or
// otherwise incorrectly accounted writes.
class ByteWriter {
public:
    virtual ~ByteWriter() = default;
    virtual bool write(const uint8_t *data, size_t length) = 0;
    virtual uint64_t position() const = 0;
};

// Caller-owned so repeated operations can reuse one bounded buffer and avoid a
// large automatic allocation in nested packaging operations.
struct StreamWorkspace {
    uint8_t buffer[STREAM_BUFFER_SIZE] = {};
};

Digest sha256(const uint8_t *data, size_t length);
void sha256_init(Sha256Context *context);
bool sha256_update(Sha256Context *context, const uint8_t *data, size_t length);
bool sha256_finish(Sha256Context *context, Digest *out);

// Hashes a complete random-access stream using the shared bounded workspace.
bool hash_stream(fw::Stream &stream, Digest *out, StreamWorkspace *workspace,
                 char *error, size_t error_length);

// Reads and hashes a bounded range within one logical UFW component. When
// writer is non-null, the same extracted bytes are also written sequentially.
// The function has no installation or destination-address semantics.
bool process_ufw_component_range(fw::Stream &source,
                                 uint32_t woven_blocks,
                                 uint32_t logical_size,
                                 uint32_t component_offset,
                                 uint32_t component_size,
                                 uint32_t range_offset,
                                 uint32_t range_length,
                                 ByteWriter *writer,
                                 Digest *digest,
                                 StreamWorkspace *workspace,
                                 char *error,
                                 size_t error_length);

}  // namespace fm1pkg