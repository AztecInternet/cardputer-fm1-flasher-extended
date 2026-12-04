// Streaming parser and validator for M-VAVE .fwsc packages and .bin images.
// Designed for low-RAM embedded use (ESP32-S3 without PSRAM) and host unit tests.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace fw {

static constexpr uint32_t SECTOR = 0x1000;
static constexpr uint32_t BOOT_AREA = 0x4000;
static constexpr uint32_t FLASH_SIZE = 0x100000;
static constexpr uint16_t MAX_COMPONENTS = 32;
static constexpr uint8_t MAX_STRUCTURAL_OBSERVATIONS = 8;

struct Stream {
    uint32_t size = 0;
    virtual bool read_at(uint32_t offset, uint8_t *buf, size_t len) = 0;
    // Streams that can be closed/reopened should return a monotonic revision so
    // prepared metadata cannot be reused for a different underlying source.
    virtual uint32_t source_revision() const { return 0; }
    virtual ~Stream() = default;
};

enum FileKind {
    KIND_UNKNOWN = 0,
    KIND_FWSC,       // M-VAVE / community .fwsc package (has flash.bin)
    KIND_BIN_FULL,   // 1 MiB full flash dump / backup
    KIND_BIN_APP,    // App-only binary starting at 0x04000
};

struct PackageInfo {
    FileKind kind = KIND_UNKNOWN;
    char identity[64] = {};   // e.g. "FM-1_016"
    char model[48] = {};      // e.g. "FM-1" (identity before last '_')
    uint32_t ufw_woven_blocks = 0;  // number of 48-byte woven blocks at start of .fwsc
    uint32_t flash_off = 0;   // offset of flash.bin inside UFW stream (0 for .bin)
    uint32_t flash_len = 0;   // length of flash.bin (or .bin file size)
    uint16_t flash_crc = 0;   // expected CRC16 of flash.bin
};

// One entry in the encrypted UFW file table inside an .fwsc package.
// logical_offset is an offset in the de-woven UFW stream, not a flash address.
// package_offset is the physical offset of the first byte in the .fwsc file;
// package_contiguous is false when woven identity bytes interrupt the data.
struct ComponentInfo {
    char name[17] = {};
    uint16_t type = 0;
    uint16_t index = 0;
    uint16_t declared_crc = 0;
    uint16_t calculated_crc = 0;
    uint32_t logical_offset = 0;
    uint32_t package_offset = 0;
    uint32_t size = 0;
    bool package_contiguous = false;
    bool crc_valid = false;
    bool recognized_by_flasher = false;  // exactly type-0 flash.bin today
    bool destination_known = false;      // UFW entries do not declare one
    uint32_t destination = 0;
};

enum ParserIssueClass : uint8_t {
    PARSER_ISSUE_NONE = 0,
    PARSER_ISSUE_MALFORMED_STRUCTURE,
    PARSER_ISSUE_INTEGRITY_FAILURE,
    PARSER_ISSUE_IO_FAILURE,
};

enum ParserIssueCode : uint8_t {
    PARSER_ERROR_NONE = 0,
    PARSER_ERROR_FILE_TOO_SMALL,
    PARSER_ERROR_WOVEN_HEADER,
    PARSER_ERROR_LOGICAL_SIZE,
    PARSER_ERROR_HEADER_READ,
    PARSER_ERROR_HEADER_CRC,
    PARSER_ERROR_DECLARED_SIZE,
    PARSER_ERROR_COMPONENT_COUNT,
    PARSER_ERROR_COMPONENT_TABLE_TRUNCATED,
    PARSER_ERROR_COMPONENT_TABLE_READ,
    PARSER_ERROR_COMPONENT_TABLE_CRC,
    PARSER_ERROR_COMPONENT_RANGE,
    PARSER_ERROR_COMPONENT_READ,
    PARSER_ERROR_COMPONENT_CRC,
};

struct ParserIssue {
    ParserIssueClass issue_class = PARSER_ISSUE_NONE;
    ParserIssueCode code = PARSER_ERROR_NONE;
    bool has_component_ordinal = false;
    uint16_t component_ordinal = 0;
};

enum StructuralObservationCode : uint8_t {
    OBSERVATION_NONE = 0,
    OBSERVATION_COMPONENT_INTERSECTS_METADATA,
    OBSERVATION_COMPONENT_RANGES_OVERLAP,
    OBSERVATION_DUPLICATE_COMPONENT_INDEX,
    OBSERVATION_ZERO_LENGTH_COMPONENT,
    OBSERVATION_UNREFERENCED_GAP,
    OBSERVATION_TRAILING_UNREFERENCED_BYTES,
    OBSERVATION_UNINTERPRETED_HEADER_BYTES_NONZERO,
};

enum StructuralObservationSeverity : uint8_t {
    OBSERVATION_INFORMATIONAL = 0,
};

struct StructuralObservation {
    StructuralObservationCode code = OBSERVATION_NONE;
    StructuralObservationSeverity severity = OBSERVATION_INFORMATIONAL;
    bool has_component_ordinal = false;
    bool has_related_component_ordinal = false;
    uint16_t component_ordinal = 0;
    uint16_t related_component_ordinal = 0;
    uint32_t logical_offset = 0;
    uint32_t length = 0;
};

struct PackageContents {
    char identity[64] = {};
    char model[48] = {};
    uint32_t logical_size = 0;       // actual de-woven UFW stream size
    uint32_t declared_size = 0;      // validated UFW header field; never treated as a flash address
    uint32_t ufw_woven_blocks = 0;
    uint16_t component_count = 0;
    uint8_t observation_count = 0;
    bool observations_truncated = false;
    StructuralObservation observations[MAX_STRUCTURAL_OBSERVATIONS] = {};
    ComponentInfo components[MAX_COMPONENTS] = {};
};

uint16_t crc16_update(uint16_t crc, const uint8_t *d, size_t n);
void enc(uint8_t *d, size_t n, uint16_t key);

// Parses and CRC-verifies a .fwsc package or .bin image from `stream`.
// `filename` is used as a hint for extension (.fwsc vs .bin).
bool inspect(Stream &stream, const char *filename, PackageInfo *out, char *err, size_t errlen);

// Enumerates and CRC-checks every UFW file-table entry in an .fwsc package.
// This is read-only and does not require an FM-1. It does not infer destination
// flash addresses from component names. Unlike inspect(), flash.bin is not
// required, so package-analysis tools can describe otherwise valid containers.
bool inspect_components(Stream &stream, PackageContents *out, char *err, size_t errlen,
                        ParserIssue *issue = nullptr);

const char *parser_issue_name(ParserIssueCode code);
const char *structural_observation_name(StructuralObservationCode code);

// Content-only probe for the woven FWSC prefix. This deliberately does not
// validate the package: malformed and CRC-damaged FWSC files still need to be
// recognisable as FWSC candidates by read-only inspection tools.
bool looks_like_fwsc(Stream &stream);

// Extracts the woven package identity without parsing the UFW header/table.
// Useful for reporting malformed packages when their outer identity is intact.
bool read_fwsc_identity(Stream &stream, char *identity, size_t identity_len,
                        uint32_t *woven_blocks, char *err, size_t errlen);

// Reads a bounded range from the logical, de-woven UFW stream. `logical_size`
// is normally PackageContents::logical_size. This exposes no destination or
// installation semantics; it exists so container components can be inspected
// through streaming subrange views without copying them into RAM.
bool read_ufw_bytes(Stream &stream, uint32_t woven_blocks, uint32_t logical_size,
                    uint32_t offset, uint8_t *buf, size_t len);

// Reads `len` bytes from the logical flash image inside `pkg` at `flash_addr`
// (where `flash_addr` is 0..pkg.flash_len for FWSC/BIN_FULL, or 0x04000..0x04000+flash_len for BIN_APP).
bool read_flash_bytes(Stream &stream, const PackageInfo &pkg, uint32_t flash_addr, uint8_t *buf, size_t len);

// Verifies that the app area (starting at 0x04000) in `pkg` decrypts with `chip_key`
// and all attr==0x82 files (app.bin, cfg_tool.bin, etc.) pass their CRC16 checks.
bool verify_app_area(Stream &stream, const PackageInfo &pkg, uint16_t chip_key, char *err, size_t errlen);

// Checks whether `pkg.model` is compatible with FM-1 or SMK-37.
bool model_matches(const PackageInfo &pkg, bool is_fm1, bool is_smk37);

}  // namespace fw
