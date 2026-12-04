#include "fm1_fwsc_package.h"

#include <stdio.h>
#include <string.h>

namespace fm1_fwsc_package {
namespace {

static constexpr uint32_t ROWS = 20;
static constexpr uint32_t ROW_DATA = 47;
static constexpr uint32_t ROW_SIZE = 48;
static constexpr uint32_t HEADER_SIZE = 64;
static constexpr uint32_t ENTRY_SIZE = 80;
static constexpr uint32_t MIN_APPLICATION = 16384;
static constexpr uint32_t MAX_APPLICATION = 1044480;
static constexpr uint32_t MAX_LOADER = 32768;
static constexpr uint8_t STOCK_SHA256[32] = {
    0xdb, 0x16, 0x42, 0xb2, 0xb6, 0xfa, 0x5c, 0x2c,
    0xcb, 0x11, 0xff, 0xd1, 0x38, 0x78, 0x06, 0x8b,
    0xb2, 0x86, 0x01, 0x67, 0x8d, 0x36, 0x44, 0x04,
    0x9f, 0x99, 0xdc, 0x40, 0xe7, 0xed, 0xb8, 0x0a,
};

uint16_t little16(const uint8_t *bytes) {
    return (uint16_t)bytes[0] | ((uint16_t)bytes[1] << 8);
}

uint32_t little32(const uint8_t *bytes) {
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8) |
           ((uint32_t)bytes[2] << 16) | ((uint32_t)bytes[3] << 24);
}

void set_error(char *error, size_t error_length, const char *text) {
    if (error && error_length) snprintf(error, error_length, "%s", text ? text : "");
}

void checkpoint(const Options &options, Stage stage, uint32_t processed, uint32_t total) {
    if (options.checkpoint) options.checkpoint(options.checkpoint_context, stage, processed, total);
}

bool cooperate(const Options &options, char *error, size_t error_length) {
    if (options.cancel && options.cancel(options.cancel_context)) {
        set_error(error, error_length, "package preparation cancelled");
        return false;
    }
    if (options.yield) options.yield(options.yield_context);
    return true;
}

bool decimal_suffix(const char *text) {
    if (!text || !text[0]) return false;
    for (size_t i = 0; text[i]; ++i) {
        if (text[i] < '0' || text[i] > '9') return false;
    }
    return true;
}

bool open_identity(const char *identity) {
    if (!identity) return false;
    if (strcmp(identity, "FM1_OFFICIAL_OPEN") == 0) return true;
    static constexpr char COMMUNITY[] = "FM1_COMMUNITY_";
    if (strncmp(identity, COMMUNITY, sizeof COMMUNITY - 1) == 0)
        return decimal_suffix(identity + sizeof COMMUNITY - 1);
    static constexpr char RELEASE[] = "FM-1_8";
    if (strncmp(identity, RELEASE, sizeof RELEASE - 1) != 0) return false;
    const char *suffix = identity + sizeof RELEASE - 1;
    return strlen(suffix) == 6 && decimal_suffix(suffix);
}

bool read_logical(fw::Stream &source, uint32_t logical_size, uint32_t offset,
                  uint8_t *out, size_t length) {
    return fw::read_ufw_bytes(source, ROWS, logical_size, offset, out, length);
}

void copy_name(char out[17], const uint8_t *bytes) {
    size_t length = 0;
    while (length < 16 && bytes[length]) {
        out[length] = (char)bytes[length];
        ++length;
    }
    out[length] = 0;
}

bool hash_physical(fw::Stream &source, Package *out, Workspace *workspace,
                   const Options &options, char *error, size_t error_length) {
    fm1pkg::Sha256Context hash;
    fm1pkg::sha256_init(&hash);
    uint32_t offset = 0;
    checkpoint(options, STAGE_PHYSICAL_HASH, 0, source.size);
    while (offset < source.size) {
        const uint32_t remaining = source.size - offset;
        const size_t take = remaining < fm1pkg::STREAM_BUFFER_SIZE
                                ? remaining : fm1pkg::STREAM_BUFFER_SIZE;
        if (!source.read_at(offset, workspace->stream.buffer, take)) {
            set_error(error, error_length, "source read failed while calculating package SHA-256");
            return false;
        }
        if (!fm1pkg::sha256_update(&hash, workspace->stream.buffer, take)) {
            set_error(error, error_length, "package SHA-256 overflow");
            return false;
        }
        offset += (uint32_t)take;
        checkpoint(options, STAGE_PHYSICAL_HASH, offset, source.size);
        if (!cooperate(options, error, error_length)) return false;
    }
    if (!fm1pkg::sha256_finish(&hash, &out->physical_sha256)) {
        set_error(error, error_length, "package SHA-256 could not be completed");
        return false;
    }
    return true;
}

}  // namespace

PackageClass classify_identity(const char *identity) {
    if (!identity) return PACKAGE_CLASS_UNSUPPORTED;
    if (strcmp(identity, "FM-1_015") == 0) return PACKAGE_CLASS_STOCK;
    if (open_identity(identity)) return PACKAGE_CLASS_OPEN;
    static constexpr char COMMUNITY[] = "FM-1_";
    if (strncmp(identity, COMMUNITY, sizeof COMMUNITY - 1) == 0 &&
        decimal_suffix(identity + sizeof COMMUNITY - 1)) return PACKAGE_CLASS_COMMUNITY;
    return PACKAGE_CLASS_UNSUPPORTED;
}

bool Package::read(uint32_t offset, uint8_t *out, size_t length) const {
    if (!source || source->size != physical_size || source->source_revision() != source_revision ||
        (length && !out) ||
        length > MAX_LOGICAL_READ || offset > logical_size ||
        length > (size_t)(logical_size - offset)) return false;
    return read_logical(*source, logical_size, offset, out, length);
}

bool prepare(fw::Stream &source, Package *out, Workspace *workspace,
             const Options &options, char *error, size_t error_length) {
    if (out) *out = Package{};
    if (error && error_length) error[0] = 0;
    if (!out || !workspace) {
        set_error(error, error_length, "invalid package destination or workspace");
        return false;
    }
    checkpoint(options, STAGE_START, 0, source.size);
    const uint32_t source_revision = source.source_revision();
    if (source.size < MIN_PHYSICAL_SIZE || source.size > MAX_PHYSICAL_SIZE || source.size < ROWS) {
        set_error(error, error_length, "invalid FWSC package length");
        return false;
    }
    if (!cooperate(options, error, error_length)) return false;

    if (!source.read_at(0, workspace->prefix, sizeof workspace->prefix)) {
        set_error(error, error_length, "short read in FWSC woven prefix");
        return false;
    }
    size_t product_length = 0;
    bool ended = false;
    for (uint32_t i = 0; i < ROWS; ++i) {
        const uint8_t marker = workspace->prefix[i * ROW_SIZE + ROW_DATA];
        if (marker == 125) {
            ended = true;
            continue;
        }
        const uint8_t decoded = (uint8_t)(marker - i - 1);
        if (ended || decoded < 32 || decoded > 126 || product_length + 1 >= sizeof out->product) {
            set_error(error, error_length, "invalid FWSC package identity");
            return false;
        }
        out->product[product_length++] = (char)decoded;
    }
    out->product[product_length] = 0;
    const PackageClass identity_class = classify_identity(out->product);
    if (identity_class == PACKAGE_CLASS_UNSUPPORTED) {
        set_error(error, error_length, "unsupported FWSC package identity class");
        return false;
    }
    // FM-1_015 is not sufficient by itself to distinguish the pinned stock
    // package from a community release using the same syntactically valid
    // FM-1_<digits> identity. Only the exact pinned physical digest promotes
    // it to stock; until then apply the reference community padding rule.
    out->package_class = identity_class == PACKAGE_CLASS_STOCK
                             ? PACKAGE_CLASS_COMMUNITY : identity_class;
    out->physical_size = source.size;
    out->logical_size = source.size - ROWS;

    checkpoint(options, STAGE_HEADER, 0, out->logical_size);
    uint8_t header[HEADER_SIZE];
    if (!read_logical(source, out->logical_size, 0, header, sizeof header)) {
        set_error(error, error_length, "could not read UFW header");
        return false;
    }
    fw::enc(header, sizeof header, 0xFFFF);
    const uint16_t count = little16(header + 8);
    if (little16(header) != fw::crc16_update(0, header + 2, sizeof header - 2) ||
        little32(header + 4) != out->logical_size) {
        set_error(error, error_length, "package header check failed");
        return false;
    }
    if (memcmp(header + 16, "AC791N", 6) != 0 || header[22] != 0 ||
        count == 0 || count > MAX_COMPONENTS) {
        set_error(error, error_length, "bad chip type or entry count");
        return false;
    }
    if (!cooperate(options, error, error_length)) return false;

    const uint32_t table_size = (uint32_t)count * ENTRY_SIZE;
    checkpoint(options, STAGE_TABLE, 0, table_size);
    if (table_size > out->logical_size - HEADER_SIZE ||
        !read_logical(source, out->logical_size, HEADER_SIZE, workspace->table, table_size)) {
        set_error(error, error_length, "could not read complete UFW entry table");
        return false;
    }
    if (fw::crc16_update(0, workspace->table, table_size) != little16(header + 2)) {
        set_error(error, error_length, "entry table check failed");
        return false;
    }
    if (!cooperate(options, error, error_length)) return false;

    uint8_t application_count = 0;
    uint8_t loader_count = 0;
    fm1pkg::Sha256Context loader_hash;
    fm1pkg::sha256_init(&loader_hash);
    const uint32_t metadata_end = HEADER_SIZE + table_size;
    checkpoint(options, STAGE_COMPONENTS, 0, count);
    for (uint16_t i = 0; i < count; ++i) {
        uint8_t entry[ENTRY_SIZE];
        memcpy(entry, workspace->table + (uint32_t)i * ENTRY_SIZE, sizeof entry);
        fw::enc(entry, sizeof entry, 0xFFFF);
        Component &component = out->components[i];
        component.type = little16(entry);
        component.index = little16(entry + 2);
        component.declared_crc = little16(entry + 4);
        component.logical_offset = little32(entry + 8);
        component.size = little32(entry + 12);
        component.stored_size = little32(entry + 16);
        component.encrypted_size = little32(entry + 24);
        copy_name(component.name, entry + 64);
        component.opaque = component.type != 0 && component.type != 100;

        const uint32_t offset = component.logical_offset;
        const uint32_t size = component.size;
        const uint32_t stored = component.stored_size;
        const uint32_t encrypted = component.encrypted_size;
        if (offset < metadata_end || offset > out->logical_size || size > out->logical_size - offset) {
            set_error(error, error_length, "entry out of bounds");
            return false;
        }
        bool stored_fits = stored <= out->logical_size - offset;
        if (!stored_fits && out->package_class == PACKAGE_CLASS_COMMUNITY && stored >= size)
            stored_fits = stored - size < 32;
        component.trimmed_padding = stored > out->logical_size - offset && stored_fits;
        if (stored < size || !stored_fits || (encrypted != 0 && encrypted != stored)) {
            set_error(error, error_length, "invalid stored length");
            return false;
        }
        for (uint16_t j = 0; j < i; ++j) {
            const Component &previous = out->components[j];
            const uint64_t end = (uint64_t)offset + stored;
            const uint64_t previous_end = (uint64_t)previous.logical_offset + previous.stored_size;
            if (stored && previous.stored_size && offset < previous_end &&
                previous.logical_offset < end) {
                set_error(error, error_length, "entries overlap");
                return false;
            }
        }
        if (encrypted && (component.type == 0 || component.type == 100)) {
            set_error(error, error_length, "flash or loader entry is encrypted");
            return false;
        }

        if (!encrypted) {
            uint16_t crc = 0;
            uint32_t done = 0;
            while (done < size) {
                const uint32_t remaining = size - done;
                const size_t take = remaining < fm1pkg::STREAM_BUFFER_SIZE
                                        ? remaining : fm1pkg::STREAM_BUFFER_SIZE;
                if (!read_logical(source, out->logical_size, offset + done,
                                  workspace->stream.buffer, take)) {
                    set_error(error, error_length, "could not read UFW component");
                    return false;
                }
                crc = fw::crc16_update(crc, workspace->stream.buffer, take);
                if (component.type == 100 &&
                    !fm1pkg::sha256_update(&loader_hash, workspace->stream.buffer, take)) {
                    set_error(error, error_length, "loader SHA-256 overflow");
                    return false;
                }
                done += (uint32_t)take;
                checkpoint(options, STAGE_COMPONENTS, done, size);
                if (!cooperate(options, error, error_length)) return false;
            }
            component.calculated_crc = crc;
            component.crc_verified = crc == component.declared_crc;
            if (!component.crc_verified) {
                set_error(error, error_length, "entry CRC failed");
                return false;
            }
        }

        if (component.type == 0) {
            ++application_count;
            out->application_offset = offset;
            out->application_size = size;
        } else if (component.type == 100) {
            ++loader_count;
            out->loader_offset = offset;
            out->loader_size = size;
        }
    }
    out->component_count = (uint8_t)count;
    if (application_count != 1 || out->application_size < MIN_APPLICATION ||
        out->application_size > MAX_APPLICATION || out->application_size % fw::SECTOR != 0) {
        set_error(error, error_length, "invalid flash image");
        return false;
    }
    if (loader_count != 1 || out->loader_size == 0 || out->loader_size >= MAX_LOADER) {
        set_error(error, error_length, "missing or invalid loader");
        return false;
    }
    if (!fm1pkg::sha256_finish(&loader_hash, &out->loader_sha256)) {
        set_error(error, error_length, "loader SHA-256 could not be completed");
        return false;
    }
    if (!hash_physical(source, out, workspace, options, error, error_length)) return false;
    if (source.size != out->physical_size || source.source_revision() != source_revision) {
        set_error(error, error_length, "package source changed during preparation");
        return false;
    }
    if (identity_class == PACKAGE_CLASS_STOCK &&
        memcmp(out->physical_sha256.bytes, STOCK_SHA256, sizeof STOCK_SHA256) == 0)
        out->package_class = PACKAGE_CLASS_STOCK;
    out->source = &source;
    out->source_revision = source_revision;
    checkpoint(options, STAGE_COMPLETE, out->physical_size, out->physical_size);
    return true;
}

const char *package_class_name(PackageClass package_class) {
    switch (package_class) {
        case PACKAGE_CLASS_OPEN: return "OPEN";
        case PACKAGE_CLASS_STOCK: return "STOCK";
        case PACKAGE_CLASS_COMMUNITY: return "COMMUNITY";
        default: return "UNSUPPORTED";
    }
}

const char *stage_name(Stage stage) {
    switch (stage) {
        case STAGE_START: return "start";
        case STAGE_HEADER: return "header";
        case STAGE_TABLE: return "table";
        case STAGE_COMPONENTS: return "components";
        case STAGE_PHYSICAL_HASH: return "package hash";
        case STAGE_COMPLETE: return "complete";
        default: return "unknown";
    }
}

}  // namespace fm1_fwsc_package