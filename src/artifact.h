// Universal read-only artifact inspection.
//
// This module classifies and describes package bytes. It intentionally has no
// installation recipes, flash destinations, transports or write operations.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "fw_file.h"

namespace artifact {

static constexpr uint16_t MAX_NODES = 64;
static constexpr uint16_t MAX_WARNINGS = 16;
static constexpr uint8_t MAX_NESTING_DEPTH = 4;
static constexpr uint16_t NO_NODE = 0xFFFF;

enum Format : uint8_t {
    FORMAT_UNKNOWN = 0,
    FORMAT_FWSC,
    FORMAT_RAW_FLASH_IMAGE,
    FORMAT_RAW_BINARY,
    FORMAT_UNKNOWN_BINARY,
};

enum StructureStatus : uint8_t {
    STRUCTURE_NOT_APPLICABLE = 0,
    STRUCTURE_VALID,
    STRUCTURE_MALFORMED,
};

enum IntegrityStatus : uint8_t {
    INTEGRITY_NOT_AVAILABLE = 0,
    INTEGRITY_VERIFIED,
    INTEGRITY_FAILED,
};

enum WarningCode : uint8_t {
    WARNING_UNKNOWN_FORMAT = 1,
    WARNING_UNVERIFIED_FULL_IMAGE,
    WARNING_UNVERIFIED_ALIGNED_BINARY,
    WARNING_NESTING_LIMIT,
    WARNING_NODE_LIMIT,
};

// A bounded view of another random-access stream. Reads are always relative to
// the view and can never escape [offset, offset + length) in the parent.
class SubrangeSource : public fw::Stream {
public:
    SubrangeSource(fw::Stream &parent, uint32_t offset, uint32_t length);
    bool valid() const { return valid_; }
    bool read_at(uint32_t offset, uint8_t *buf, size_t len) override;

private:
    fw::Stream &parent_;
    uint32_t parent_offset_;
    bool valid_;
};

struct Node {
    Format format = FORMAT_UNKNOWN;
    StructureStatus structure = STRUCTURE_NOT_APPLICABLE;
    IntegrityStatus integrity = INTEGRITY_NOT_AVAILABLE;
    uint32_t size = 0;
    uint16_t parent = NO_NODE;
    uint16_t first_child = NO_NODE;
    uint16_t next_sibling = NO_NODE;
    uint16_t child_count = 0;
    uint8_t depth = 0;

    // Container/component metadata. Offsets are package offsets only and never
    // flash destinations.
    char identity[64] = {};
    char name[17] = {};
    uint16_t component_type = 0;
    uint16_t component_index = 0;
    uint32_t logical_offset = 0;
    uint32_t package_offset = 0;
    bool package_contiguous = false;
    uint16_t declared_crc = 0;
    uint16_t calculated_crc = 0;
    char error[96] = {};
};

struct Warning {
    WarningCode code = WARNING_UNKNOWN_FORMAT;
    uint16_t node = NO_NODE;
    char text[96] = {};
};

struct Report {
    uint16_t root = NO_NODE;
    uint16_t node_count = 0;
    uint16_t warning_count = 0;
    Node nodes[MAX_NODES] = {};
    Warning warnings[MAX_WARNINGS] = {};
};

// Produces a report even for malformed, corrupted and unknown data. False is
// reserved for an invalid API call or failure to create the root report node.
bool inspect(fw::Stream &source, Report *out, char *err, size_t errlen);

// Conservative classification used for non-container top-level bytes. This is
// the same size-based policy used by inspect() after structured-format probes
// fail; it does not infer provenance, purpose or installation authority.
Format classify_unstructured_size(uint32_t size);

const char *format_name(Format format);
const char *structure_name(StructureStatus status);
const char *integrity_name(IntegrityStatus status);

}  // namespace artifact