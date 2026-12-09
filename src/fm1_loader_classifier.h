// Diagnostic-only loader observations. No installation or write authority.
// Header/marker criteria: Felucca 1.8.2 BSP 5942e68, ChoralRoot 0.43 8068090,
// JamesOS v1.0 967e2f8 (build 3536). These are not target compatibility rules.
#pragma once
#include "fm1_fwsc_package.h"
#include <string.h>

namespace fm1_loader_classifier {

enum Kind : uint8_t {
    UNAVAILABLE = 0,
    INVALID_STRUCTURE,
    FELUCCA_MARKER,
    OFFICIAL_EXACT,
    OFFICIAL_SIGNATURE_ONLY,
    OTHER_CUSTOM,
};

struct Evidence {
    Kind kind = UNAVAILABLE;
    bool flash_head_known = false;
    bool header_checks_pass = false;
    bool body_crc_pass = false;
    bool felucca_marker = false;
    bool official_signature = false;
    bool official_exact = false;
    uint16_t flash_head_crc16 = 0;
    fm1pkg::Digest flash_head_sha256;
};

inline const char *kind_name(Kind kind) {
    switch (kind) {
        case INVALID_STRUCTURE: return "Loader structure checks failed";
        case FELUCCA_MARKER: return "Felucca marker criteria";
        case OFFICIAL_EXACT: return "Known official loader SHA-256";
        case OFFICIAL_SIGNATURE_ONLY: return "Official header signature only";
        case OTHER_CUSTOM: return "Other custom loader";
        default: return "Unavailable";
    }
}

namespace detail {
inline uint16_t le16(const uint8_t *p) {
    return uint16_t(p[0]) | (uint16_t(p[1]) << 8);
}
inline uint32_t le32(const uint8_t *p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) |
           (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}
inline bool known_official(const fm1pkg::Digest &hash) {
    // Same reference fingerprint as derive_loader() in official_legacy_ota.cpp.
    static constexpr uint8_t digest[32] = {
        0xef,0x1f,0x2d,0xb8,0x9b,0x01,0x1f,0xa5,0x3e,0x71,0xdf,0x36,0x3f,0x01,0x22,0xde,
        0x0e,0xa8,0x96,0x61,0x8c,0x53,0xfb,0x53,0xe8,0xda,0x67,0x63,0x22,0x00,0x45,0x41,
    };
    return memcmp(hash.bytes, digest, sizeof digest) == 0;
}
inline bool current(const fm1_fwsc_package::Package &p) {
    return p.source && p.source->size == p.physical_size &&
           p.source->source_revision() == p.source_revision;
}
inline bool range(const fm1_fwsc_package::Package &p, uint32_t at, uint32_t n) {
    return at <= p.logical_size && n <= p.logical_size - at;
}
}  // namespace detail

// Input must be a successfully prepared Package with its original open stream.
// All reads use the existing logical mapping. No decompression or flash access.
// Invalid headers are observations, not grounds for changing legacy selection.
inline Evidence classify(const fm1_fwsc_package::Package &p) {
    if (!detail::current(p) || p.application_size < fw::BOOT_AREA ||
        !detail::range(p, p.application_offset, p.application_size) ||
        !p.loader_size || p.loader_size >= 32768u ||
        !detail::range(p, p.loader_offset, p.loader_size)) return {};
    Evidence result;
    uint8_t b[512];
    fm1pkg::Sha256Context hash;
    fm1pkg::sha256_init(&hash);
    for (uint32_t at = 0; at < fw::BOOT_AREA; at += sizeof b) {
        if (!p.read(p.application_offset + at, b, sizeof b) ||
            !fm1pkg::sha256_update(&hash, b, sizeof b)) return {};
        result.flash_head_crc16 = fw::crc16_update(result.flash_head_crc16, b, sizeof b);
    }
    if (!fm1pkg::sha256_finish(&hash, &result.flash_head_sha256)) return {};
    result.flash_head_known = true;

    // The outer JLFS header is 32 bytes; the inner header is another 32.
    // Upstream uses a 0x5000-byte staging area, reserving 0x200 bytes.
    const size_t first = p.loader_size < sizeof b ? p.loader_size : sizeof b;
    if (!p.read(p.loader_offset, b, first)) return {};
    uint16_t body_expected = 0;
    if (first >= 64u) {
        const uint32_t body_length = detail::le32(b + 8);
        body_expected = detail::le16(b + 2);
        result.header_checks_pass =
            fw::crc16_update(0, b + 2, 30) == detail::le16(b) &&
            detail::le32(b + 4) == 0x20u && b[12] == 0x41u &&
            body_length == p.loader_size - 32u && body_length <= 0x4e00u &&
            fw::crc16_update(0, b + 34, 30) == detail::le16(b + 32) &&
            detail::le32(b + 40) == 0x01c0a800u;
        if (result.header_checks_pass) {
            result.official_signature = detail::le16(b) == 0xebaa &&
                body_expected == 0x5881 && body_length == 0x4de1;
            // Upstream compares 16 marker bytes, excluding the terminating NUL.
            static constexpr char marker[] = "FELUCCA-LOADER-1";
            static_assert(sizeof marker - 1 == 16, "upstream marker width");
            for (size_t i = 0x48; i + sizeof marker - 1 <= first &&
                 i + sizeof marker - 1 <= 0x48 + 64; ++i) {
                if (memcmp(b + i, marker, sizeof marker - 1) == 0 &&
                    detail::le32(b + 36) <= 0x14000u) {
                    result.felucca_marker = true;
                    break;
                }
            }
        }
    }
    // Recheck the bytes actually observed against the parser's loader digest;
    // also verify the embedded body CRC (distinct from UFW component CRC).
    fm1pkg::sha256_init(&hash);
    uint16_t body_crc = 0;
    for (uint32_t at = 0; at < p.loader_size;) {
        const size_t n = p.loader_size - at < sizeof b ? p.loader_size - at : sizeof b;
        if (at && !p.read(p.loader_offset + at, b, n)) return {};
        if (!fm1pkg::sha256_update(&hash, b, n)) return {};
        const size_t skip = at == 0 ? (n < 32u ? n : 32u) : 0u;
        body_crc = fw::crc16_update(body_crc, b + skip, n - skip);
        at += static_cast<uint32_t>(n);
    }
    fm1pkg::Digest actual;
    if (!fm1pkg::sha256_finish(&hash, &actual) ||
        memcmp(actual.bytes, p.loader_sha256.bytes, sizeof actual.bytes) ||
        !detail::current(p)) return {};
    result.body_crc_pass = first >= 64u && body_crc == body_expected;
    if (!result.header_checks_pass || !result.body_crc_pass) {
        result.kind = INVALID_STRUCTURE;
        result.felucca_marker = false;
        result.official_signature = false;
        return result;
    }
    result.official_exact = result.official_signature && detail::known_official(actual);
    result.kind = result.official_exact ? OFFICIAL_EXACT :
        result.official_signature ? OFFICIAL_SIGNATURE_ONLY :
        result.felucca_marker ? FELUCCA_MARKER : OTHER_CUSTOM;
    return result;
}

}  // namespace fm1_loader_classifier
