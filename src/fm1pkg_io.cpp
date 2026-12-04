#include "fm1pkg_io.h"

#include <stdio.h>
#include <string.h>

namespace fm1pkg {
namespace {

uint32_t rotr(uint32_t value, unsigned bits) {
    return (value >> bits) | (value << (32 - bits));
}

void sha256_block(Sha256Context &state, const uint8_t block[64]) {
    static const uint32_t K[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
    };
    uint32_t w[64];
    for (size_t i = 0; i < 16; i++) {
        w[i] = ((uint32_t)block[i * 4] << 24) | ((uint32_t)block[i * 4 + 1] << 16) |
               ((uint32_t)block[i * 4 + 2] << 8) | block[i * 4 + 3];
    }
    for (size_t i = 16; i < 64; i++) {
        uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = state.h[0], b = state.h[1], c = state.h[2], d = state.h[3];
    uint32_t e = state.h[4], f = state.h[5], g = state.h[6], h = state.h[7];
    for (size_t i = 0; i < 64; i++) {
        uint32_t s1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
        uint32_t ch = (e & f) ^ (~e & g);
        uint32_t t1 = h + s1 + ch + K[i] + w[i];
        uint32_t s0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = s0 + maj;
        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }
    state.h[0] += a;
    state.h[1] += b;
    state.h[2] += c;
    state.h[3] += d;
    state.h[4] += e;
    state.h[5] += f;
    state.h[6] += g;
    state.h[7] += h;
}

void update_context(Sha256Context &state, const uint8_t *data, size_t length) {
    state.total += length;
    while (length > 0) {
        size_t available = sizeof(state.block) - state.used;
        size_t take = length < available ? length : available;
        memcpy(state.block + state.used, data, take);
        state.used += take;
        data += take;
        length -= take;
        if (state.used == sizeof(state.block)) {
            sha256_block(state, state.block);
            state.used = 0;
        }
    }
}

Digest finish_context(Sha256Context state) {
    uint64_t bits = state.total * 8;
    state.block[state.used++] = 0x80;
    if (state.used > 56) {
        memset(state.block + state.used, 0, 64 - state.used);
        sha256_block(state, state.block);
        state.used = 0;
    }
    memset(state.block + state.used, 0, 56 - state.used);
    for (size_t i = 0; i < 8; i++) state.block[63 - i] = (uint8_t)(bits >> (i * 8));
    sha256_block(state, state.block);
    Digest digest;
    for (size_t i = 0; i < 8; i++) {
        digest.bytes[i * 4] = (uint8_t)(state.h[i] >> 24);
        digest.bytes[i * 4 + 1] = (uint8_t)(state.h[i] >> 16);
        digest.bytes[i * 4 + 2] = (uint8_t)(state.h[i] >> 8);
        digest.bytes[i * 4 + 3] = (uint8_t)state.h[i];
    }
    return digest;
}

void set_error(char *error, size_t error_length, const char *text) {
    if (error && error_length > 0) snprintf(error, error_length, "%s", text);
}

bool valid_ufw_layout(const fw::Stream &source, uint32_t woven_blocks,
                      uint32_t logical_size) {
    static constexpr uint32_t FWSC_BLOCK = 0x30;
    static constexpr uint32_t FWSC_KEEP = 0x2F;
    if (woven_blocks > UINT32_MAX / FWSC_BLOCK || woven_blocks > UINT32_MAX / FWSC_KEEP) return false;
    return woven_blocks <= source.size && logical_size == source.size - woven_blocks;
}

}  // namespace

Digest sha256(const uint8_t *data, size_t length) {
    Sha256Context state;
    sha256_init(&state);
    update_context(state, data, length);
    return finish_context(state);
}

void sha256_init(Sha256Context *context) {
    if (!context) return;
    static const uint32_t INITIAL[8] = {
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
        0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19,
    };
    memcpy(context->h, INITIAL, sizeof(INITIAL));
    context->total = 0;
    memset(context->block, 0, sizeof(context->block));
    context->used = 0;
}

bool sha256_update(Sha256Context *context, const uint8_t *data, size_t length) {
    if (!context || (!data && length != 0) || context->total > UINT64_MAX - length) return false;
    update_context(*context, data, length);
    return true;
}

bool sha256_finish(Sha256Context *context, Digest *out) {
    if (!context || !out || context->total > UINT64_MAX / 8) return false;
    *out = finish_context(*context);
    return true;
}

bool hash_stream(fw::Stream &stream, Digest *out, StreamWorkspace *workspace,
                 char *error, size_t error_length) {
    if (!out || !workspace) {
        set_error(error, error_length, "invalid SHA-256 destination or workspace");
        return false;
    }
    Sha256Context state;
    sha256_init(&state);
    uint32_t offset = 0;
    while (offset < stream.size) {
        size_t remaining = stream.size - offset;
        size_t take = remaining < STREAM_BUFFER_SIZE ? remaining : STREAM_BUFFER_SIZE;
        if (!stream.read_at(offset, workspace->buffer, take)) {
            set_error(error, error_length, "source read failed while calculating SHA-256");
            return false;
        }
        update_context(state, workspace->buffer, take);
        offset += (uint32_t)take;
    }
    *out = finish_context(state);
    return true;
}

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
                                 size_t error_length) {
    if (!digest || !workspace) {
        set_error(error, error_length, "invalid range digest destination or workspace");
        return false;
    }
    if (!valid_ufw_layout(source, woven_blocks, logical_size)) {
        set_error(error, error_length, "invalid logical UFW layout");
        return false;
    }
    if (component_offset > logical_size || component_size > logical_size - component_offset) {
        set_error(error, error_length, "component range is outside the logical UFW stream");
        return false;
    }
    if (range_offset > component_size || range_length > component_size - range_offset) {
        set_error(error, error_length, "requested range is outside the source component");
        return false;
    }
    if (component_offset > UINT32_MAX - range_offset) {
        set_error(error, error_length, "logical UFW range offset overflow");
        return false;
    }

    uint32_t logical_offset = component_offset + range_offset;
    uint32_t done = 0;
    Sha256Context state;
    sha256_init(&state);
    while (done < range_length) {
        uint32_t remaining = range_length - done;
        size_t take = remaining < STREAM_BUFFER_SIZE ? remaining : STREAM_BUFFER_SIZE;
        if (logical_offset > UINT32_MAX - done ||
            !fw::read_ufw_bytes(source, woven_blocks, logical_size,
                                logical_offset + done, workspace->buffer, take)) {
            set_error(error, error_length, "short read while processing logical UFW range");
            return false;
        }
        update_context(state, workspace->buffer, take);
        if (writer) {
            uint64_t before = writer->position();
            if (before > UINT64_MAX - take || !writer->write(workspace->buffer, take)) {
                set_error(error, error_length, "write failed while processing logical UFW range");
                return false;
            }
            if (writer->position() != before + take) {
                set_error(error, error_length, "short write while processing logical UFW range");
                return false;
            }
        }
        done += (uint32_t)take;
    }
    *digest = finish_context(state);
    return true;
}

}  // namespace fm1pkg