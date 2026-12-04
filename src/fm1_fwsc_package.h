// Reference-compatible, bounded FWSC package preparation for request-driven
// FM-1 OTA. This module validates and serves logical package bytes; it does not
// assign flash destinations, connect to USB, or grant hardware execution.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "fm1pkg_io.h"
#include "fw_file.h"

namespace fm1_fwsc_package {

static constexpr uint32_t MIN_PHYSICAL_SIZE = 1024;
static constexpr uint32_t MAX_PHYSICAL_SIZE = 2097152;
static constexpr uint8_t MAX_COMPONENTS = 12;
static constexpr uint32_t MAX_LOGICAL_READ = 512;

enum PackageClass : uint8_t {
    PACKAGE_CLASS_UNSUPPORTED = 0,
    PACKAGE_CLASS_OPEN,
    PACKAGE_CLASS_STOCK,
    PACKAGE_CLASS_COMMUNITY,
};

enum Stage : uint8_t {
    STAGE_START = 0,
    STAGE_HEADER,
    STAGE_TABLE,
    STAGE_COMPONENTS,
    STAGE_PHYSICAL_HASH,
    STAGE_COMPLETE,
};

using CancelCallback = bool (*)(void *context);
using YieldCallback = void (*)(void *context);
using CheckpointCallback = void (*)(void *context, Stage stage, uint32_t processed,
                                    uint32_t total);

struct Options {
    CancelCallback cancel = nullptr;
    void *cancel_context = nullptr;
    YieldCallback yield = nullptr;
    void *yield_context = nullptr;
    CheckpointCallback checkpoint = nullptr;
    void *checkpoint_context = nullptr;
};

struct Component {
    char name[17] = {};
    uint16_t type = 0;
    uint16_t index = 0;
    uint16_t declared_crc = 0;
    uint16_t calculated_crc = 0;
    uint32_t logical_offset = 0;
    uint32_t size = 0;
    uint32_t stored_size = 0;
    uint32_t encrypted_size = 0;
    bool crc_verified = false;
    bool opaque = false;
    bool trimmed_padding = false;
};

struct Workspace {
    fm1pkg::StreamWorkspace stream;
    uint8_t prefix[20 * 48] = {};
    uint8_t table[MAX_COMPONENTS * 80] = {};
};

struct Package {
    fw::Stream *source = nullptr;
    uint32_t source_revision = 0;
    uint32_t physical_size = 0;
    uint32_t logical_size = 0;
    uint32_t application_offset = 0;
    uint32_t application_size = 0;
    uint32_t loader_offset = 0;
    uint32_t loader_size = 0;
    uint8_t component_count = 0;
    PackageClass package_class = PACKAGE_CLASS_UNSUPPORTED;
    char product[64] = {};
    fm1pkg::Digest physical_sha256;
    fm1pkg::Digest loader_sha256;
    Component components[MAX_COMPONENTS] = {};

    // The source must remain open and be the same stream object prepared here.
    // Reads are bounded to the complete logical image requested by the device.
    bool read(uint32_t offset, uint8_t *out, size_t length) const;
};

bool prepare(fw::Stream &source, Package *out, Workspace *workspace,
             const Options &options, char *error, size_t error_length);

PackageClass classify_identity(const char *identity);
const char *package_class_name(PackageClass package_class);
const char *stage_name(Stage stage);

}  // namespace fm1_fwsc_package