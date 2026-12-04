#include "fw_file.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

namespace fw {

static constexpr uint32_t FWSC_BLOCK = 0x30;  // 48 bytes
static constexpr uint32_t FWSC_KEEP = 0x2F;   // 47 bytes payload + 1 woven byte
static constexpr uint32_t MAX_WOVEN_BLOCKS = 256;
static constexpr uint32_t UFW_HEADER_SIZE = 0x40;
static constexpr uint32_t UFW_ENTRY_SIZE = 0x50;

uint16_t crc16_update(uint16_t crc, const uint8_t *d, size_t n) {
    for (size_t i = 0; i < n; i++) {
        crc ^= (uint16_t)d[i] << 8;
        for (int k = 0; k < 8; k++) crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1;
    }
    return crc;
}

void enc(uint8_t *d, size_t n, uint16_t key) {
    for (size_t i = 0; i < n; i++) {
        uint8_t o = d[i] ^ (uint8_t)key;
        key = (uint16_t)((key << 1) ^ ((key & 0x8000) ? 0x1021 : 0));
        d[i] = o;
    }
}

static inline uint16_t u16le(const uint8_t *b, size_t at) {
    return (uint16_t)b[at] | ((uint16_t)b[at + 1] << 8);
}

static inline uint32_t u32le(const uint8_t *b, size_t at) {
    return (uint32_t)b[at] | ((uint32_t)b[at + 1] << 8) | ((uint32_t)b[at + 2] << 16) | ((uint32_t)b[at + 3] << 24);
}

static void copy_cstr(char *dst, size_t dst_len, const uint8_t *src, size_t src_len) {
    size_t n = 0;
    while (n < src_len && n + 1 < dst_len && src[n] != 0) {
        dst[n] = (char)src[n];
        n++;
    }
    dst[n] = 0;
}

static void set_issue(ParserIssue *issue, ParserIssueClass issue_class,
                      ParserIssueCode code, int component_ordinal = -1) {
    if (!issue) return;
    *issue = ParserIssue{};
    issue->issue_class = issue_class;
    issue->code = code;
    if (component_ordinal >= 0) {
        issue->has_component_ordinal = true;
        issue->component_ordinal = (uint16_t)component_ordinal;
    }
}

static void add_observation(PackageContents *out, StructuralObservationCode code,
                            int component_ordinal, int related_component_ordinal,
                            uint32_t logical_offset, uint32_t length) {
    if (out->observation_count >= MAX_STRUCTURAL_OBSERVATIONS) {
        out->observations_truncated = true;
        return;
    }
    StructuralObservation &observation = out->observations[out->observation_count++];
    observation.code = code;
    observation.severity = OBSERVATION_INFORMATIONAL;
    if (component_ordinal >= 0) {
        observation.has_component_ordinal = true;
        observation.component_ordinal = (uint16_t)component_ordinal;
    }
    if (related_component_ordinal >= 0) {
        observation.has_related_component_ordinal = true;
        observation.related_component_ordinal = (uint16_t)related_component_ordinal;
    }
    observation.logical_offset = logical_offset;
    observation.length = length;
}

static bool ranges_overlap(uint32_t left_offset, uint32_t left_size,
                           uint32_t right_offset, uint32_t right_size) {
    if (left_size == 0 || right_size == 0) return false;
    const uint32_t left_end = left_offset + left_size;
    const uint32_t right_end = right_offset + right_size;
    return left_offset < right_end && right_offset < left_end;
}

static void observe_unreferenced_ranges(PackageContents *out, uint32_t metadata_end) {
    uint32_t cursor = metadata_end;
    while (cursor < out->logical_size) {
        uint32_t covering_end = cursor;
        uint32_t next_start = out->logical_size;
        for (uint16_t i = 0; i < out->component_count; ++i) {
            const ComponentInfo &component = out->components[i];
            if (component.size == 0) continue;
            const uint32_t end = component.logical_offset + component.size;
            if (component.logical_offset <= cursor && end > covering_end) covering_end = end;
            if (component.logical_offset > cursor && component.logical_offset < next_start)
                next_start = component.logical_offset;
        }
        if (covering_end > cursor) {
            cursor = covering_end;
            continue;
        }
        if (next_start < out->logical_size) {
            add_observation(out, OBSERVATION_UNREFERENCED_GAP, -1, -1,
                            cursor, next_start - cursor);
            cursor = next_start;
            continue;
        }
        add_observation(out, OBSERVATION_TRAILING_UNREFERENCED_BYTES, -1, -1,
                        cursor, out->logical_size - cursor);
        break;
    }
}

static bool has_ext_ci(const char *name, const char *ext) {
    if (!name) return false;
    size_t nl = strlen(name), el = strlen(ext);
    if (nl < el) return false;
    const char *p = name + nl - el;
    for (size_t i = 0; i < el; i++) {
        if (tolower((unsigned char)p[i]) != tolower((unsigned char)ext[i])) return false;
    }
    return true;
}

static bool read_ufw(Stream &stream, uint32_t woven_blocks, uint32_t ufw_off, uint8_t *buf, size_t len) {
    uint32_t woven_logical = woven_blocks * FWSC_KEEP;
    while (len > 0) {
        if (ufw_off < woven_logical) {
            uint32_t blk = ufw_off / FWSC_KEEP;
            uint32_t in_blk = ufw_off % FWSC_KEEP;
            size_t take = FWSC_KEEP - in_blk;
            if (take > len) take = len;
            if (!stream.read_at(blk * FWSC_BLOCK + in_blk, buf, take)) return false;
            ufw_off += (uint32_t)take;
            buf += take;
            len -= take;
        } else {
            uint32_t phys = woven_blocks * FWSC_BLOCK + (ufw_off - woven_logical);
            return stream.read_at(phys, buf, len);
        }
    }
    return true;
}

bool read_ufw_bytes(Stream &stream, uint32_t woven_blocks, uint32_t logical_size,
                    uint32_t offset, uint8_t *buf, size_t len) {
    if (offset > logical_size || len > (size_t)(logical_size - offset)) return false;
    if (woven_blocks > stream.size || logical_size != stream.size - woven_blocks) return false;
    return read_ufw(stream, woven_blocks, offset, buf, len);
}

bool looks_like_fwsc(Stream &stream) {
    // Probe the fixed 20-block woven identity field. A candidate needs a
    // non-empty printable identity followed by its 0x7D terminator/padding;
    // printable marker bytes alone are too weak and can match uniform raw data.
    // The full parser still enforces the header, table and all CRCs.
    uint32_t blocks = stream.size / FWSC_BLOCK;
    if (blocks < 4) return false;
    if (blocks > 20) blocks = 20;
    bool have_identity = false;
    bool have_terminator = false;
    for (uint32_t n = 0; n < blocks; n++) {
        uint8_t marker = 0;
        if (!stream.read_at(n * FWSC_BLOCK + FWSC_KEEP, &marker, 1)) return false;
        if (marker == 0x7D) {
            have_terminator = true;
            continue;
        }
        if (have_terminator) return false;
        uint8_t decoded = (uint8_t)(marker - (uint8_t)(n + 1));
        if (decoded < 0x20 || decoded > 0x7E) return false;
        have_identity = true;
    }
    return have_identity && have_terminator;
}

static bool find_woven_header(Stream &stream, uint32_t *woven_blocks, char *identity, size_t identity_len,
                              char *err, size_t errlen, ParserIssue *issue = nullptr) {
    uint32_t n = 0;
    uint8_t blk[FWSC_BLOCK];
    bool id_done = false;
    size_t id_len = 0;

    while (n < MAX_WOVEN_BLOCKS) {
        if (stream.size < FWSC_BLOCK || n > stream.size / FWSC_BLOCK - 1) {
            set_issue(issue, PARSER_ISSUE_MALFORMED_STRUCTURE, PARSER_ERROR_WOVEN_HEADER);
            snprintf(err, errlen, "Not a valid .fwsc package");
            return false;
        }
        if (!stream.read_at(n * FWSC_BLOCK, blk, FWSC_BLOCK)) {
            set_issue(issue, PARSER_ISSUE_IO_FAILURE, PARSER_ERROR_WOVEN_HEADER);
            snprintf(err, errlen, "Read error in .fwsc woven header");
            return false;
        }
        uint8_t marker = blk[FWSC_KEEP];
        if (n >= 20 && marker != 0x7D) break;
        if (!id_done) {
            if (marker == 0x7D) {
                id_done = true;
            } else if (id_len + 1 < identity_len) {
                identity[id_len++] = (char)(uint8_t)(marker - (uint8_t)(n + 1));
            }
        }
        n++;
    }
    if (n >= MAX_WOVEN_BLOCKS) {
        set_issue(issue, PARSER_ISSUE_MALFORMED_STRUCTURE, PARSER_ERROR_WOVEN_HEADER);
        snprintf(err, errlen, "Invalid .fwsc woven header");
        return false;
    }
    identity[id_len] = 0;
    *woven_blocks = n;
    return true;
}

bool read_fwsc_identity(Stream &stream, char *identity, size_t identity_len,
                        uint32_t *woven_blocks, char *err, size_t errlen) {
    if (!identity || identity_len == 0 || !woven_blocks) {
        if (err && errlen) snprintf(err, errlen, "Invalid FWSC identity destination");
        return false;
    }
    identity[0] = 0;
    return find_woven_header(stream, woven_blocks, identity, identity_len, err, errlen);
}

static uint32_t physical_offset(uint32_t woven_blocks, uint32_t logical_offset, bool *contiguous, uint32_t len) {
    uint32_t woven_logical = woven_blocks * FWSC_KEEP;
    if (logical_offset >= woven_logical) {
        *contiguous = true;
        return woven_blocks * FWSC_BLOCK + (logical_offset - woven_logical);
    }
    uint32_t block = logical_offset / FWSC_KEEP;
    uint32_t in_block = logical_offset % FWSC_KEEP;
    uint32_t available = woven_logical - logical_offset;
    *contiguous = len <= FWSC_KEEP - in_block || len > available;
    if (len > FWSC_KEEP - in_block && len <= available) *contiguous = false;
    if (len > available) *contiguous = false;
    return block * FWSC_BLOCK + in_block;
}

static void extract_model(const char *identity, char *model, size_t model_len) {
    const char *last_us = strrchr(identity, '_');
    size_t n = last_us ? (size_t)(last_us - identity) : strlen(identity);
    if (n >= model_len) n = model_len - 1;
    memcpy(model, identity, n);
    model[n] = 0;
}

static bool inspect_fwsc(Stream &stream, PackageInfo *out, char *err, size_t errlen) {
    if (stream.size < 0x1000) {
        snprintf(err, errlen, "File too small for .fwsc");
        return false;
    }

    uint32_t n = 0;
    uint8_t blk[FWSC_BLOCK];
    bool id_done = false;
    size_t id_len = 0;

    while (n < MAX_WOVEN_BLOCKS) {
        if ((n + 1) * FWSC_BLOCK > stream.size) {
            snprintf(err, errlen, "Not a valid .fwsc package");
            return false;
        }
        if (!stream.read_at(n * FWSC_BLOCK, blk, FWSC_BLOCK)) {
            snprintf(err, errlen, "SD read error");
            return false;
        }
        uint8_t m = blk[FWSC_KEEP];
        if (n >= 20 && m != 0x7D) break;
        if (!id_done) {
            if (m == 0x7D) {
                id_done = true;
            } else if (id_len + 1 < sizeof(out->identity)) {
                out->identity[id_len++] = (char)(uint8_t)(m - (uint8_t)(n + 1));
            }
        }
        n++;
    }
    if (n >= MAX_WOVEN_BLOCKS) {
        snprintf(err, errlen, "Invalid .fwsc woven header");
        return false;
    }
    out->identity[id_len] = 0;
    extract_model(out->identity, out->model, sizeof(out->model));
    out->ufw_woven_blocks = n;

    uint32_t ufw_size = stream.size - n;  // n bytes dropped (1 per woven block)
    uint8_t head[0x40];
    if (!read_ufw(stream, n, 0, head, sizeof(head))) {
        snprintf(err, errlen, "SD read error reading UFW header");
        return false;
    }
    enc(head, sizeof(head), 0xFFFF);
    if (crc16_update(0, head + 2, 0x3E) != u16le(head, 0)) {
        snprintf(err, errlen, "Bad .fwsc header CRC");
        return false;
    }
    uint16_t list_crc = u16le(head, 2);
    uint16_t count = u16le(head, 8);
    if (count == 0 || count > 32 || 0x40 + (uint32_t)count * 0x50 > ufw_size) {
        snprintf(err, errlen, "Bad .fwsc file table");
        return false;
    }

    uint16_t calc_list_crc = 0;
    bool found_flash = false;
    uint8_t entry[0x50];
    for (uint16_t i = 0; i < count; i++) {
        if (!read_ufw(stream, n, 0x40 + (uint32_t)i * 0x50, entry, sizeof(entry))) {
            snprintf(err, errlen, "SD read error reading file list");
            return false;
        }
        calc_list_crc = crc16_update(calc_list_crc, entry, sizeof(entry));
        enc(entry, sizeof(entry), 0xFFFF);
        uint16_t typ = u16le(entry, 0);
        uint16_t dcrc = u16le(entry, 4);
        uint32_t off = u32le(entry, 8);
        uint32_t sz = u32le(entry, 12);
        char name[17];
        copy_cstr(name, sizeof(name), entry + 0x40, 16);
        if (strcmp(name, "flash.bin") == 0 && typ == 0) {
            if (off > ufw_size || sz > ufw_size - off) {
                snprintf(err, errlen, "flash.bin outside package");
                return false;
            }
            out->flash_off = off;
            out->flash_len = sz;
            out->flash_crc = dcrc;
            found_flash = true;
        }
    }
    if (calc_list_crc != list_crc) {
        snprintf(err, errlen, "Bad .fwsc file list CRC");
        return false;
    }
    if (!found_flash) {
        snprintf(err, errlen, "No flash.bin in .fwsc");
        return false;
    }
    if (out->flash_len <= BOOT_AREA || out->flash_len > FLASH_SIZE || (out->flash_len % SECTOR) != 0) {
        snprintf(err, errlen, "Invalid flash.bin size (%lu)", (unsigned long)out->flash_len);
        return false;
    }

    // Stream-verify flash.bin CRC16
    uint8_t buf[512];
    uint16_t crc = 0;
    uint32_t done = 0;
    while (done < out->flash_len) {
        size_t k = out->flash_len - done < sizeof(buf) ? out->flash_len - done : sizeof(buf);
        if (!read_ufw(stream, n, out->flash_off + done, buf, k)) {
            snprintf(err, errlen, "SD read error verifying flash.bin");
            return false;
        }
        crc = crc16_update(crc, buf, k);
        done += (uint32_t)k;
    }
    if (crc != out->flash_crc) {
        snprintf(err, errlen, "Damaged .fwsc (flash.bin CRC mismatch)");
        return false;
    }
    out->kind = KIND_FWSC;
    return true;
}

bool inspect_components(Stream &stream, PackageContents *out, char *err, size_t errlen,
                        ParserIssue *issue) {
    *out = PackageContents{};
    if (issue) *issue = ParserIssue{};
    if (stream.size < 0x1000) {
        set_issue(issue, PARSER_ISSUE_MALFORMED_STRUCTURE, PARSER_ERROR_FILE_TOO_SMALL);
        snprintf(err, errlen, "File too small for .fwsc");
        return false;
    }

    uint32_t woven_blocks = 0;
    if (!find_woven_header(stream, &woven_blocks, out->identity, sizeof(out->identity), err, errlen, issue)) return false;
    extract_model(out->identity, out->model, sizeof(out->model));
    out->ufw_woven_blocks = woven_blocks;
    if (woven_blocks > stream.size) {
        set_issue(issue, PARSER_ISSUE_MALFORMED_STRUCTURE, PARSER_ERROR_LOGICAL_SIZE);
        snprintf(err, errlen, "Invalid .fwsc logical size");
        return false;
    }
    out->logical_size = stream.size - woven_blocks;

    uint8_t head[0x40];
    if (!read_ufw(stream, woven_blocks, 0, head, sizeof(head))) {
        set_issue(issue, PARSER_ISSUE_IO_FAILURE, PARSER_ERROR_HEADER_READ);
        snprintf(err, errlen, "Read error in UFW header");
        return false;
    }
    enc(head, sizeof(head), 0xFFFF);
    if (crc16_update(0, head + 2, 0x3E) != u16le(head, 0)) {
        set_issue(issue, PARSER_ISSUE_INTEGRITY_FAILURE, PARSER_ERROR_HEADER_CRC);
        snprintf(err, errlen, "Bad .fwsc header CRC");
        return false;
    }

    uint16_t list_crc = u16le(head, 2);
    out->declared_size = u32le(head, 4);
    if (out->declared_size != out->logical_size) {
        set_issue(issue, PARSER_ISSUE_MALFORMED_STRUCTURE, PARSER_ERROR_DECLARED_SIZE);
        snprintf(err, errlen, "UFW size is %lu, package contains %lu", (unsigned long)out->declared_size,
                 (unsigned long)out->logical_size);
        return false;
    }
    uint16_t count = u16le(head, 8);
    if (count == 0 || count > MAX_COMPONENTS) {
        set_issue(issue, PARSER_ISSUE_MALFORMED_STRUCTURE, PARSER_ERROR_COMPONENT_COUNT);
        snprintf(err, errlen, "Bad .fwsc component count (%u)", count);
        return false;
    }
    const uint32_t table_size = (uint32_t)count * UFW_ENTRY_SIZE;
    if (out->logical_size < UFW_HEADER_SIZE || table_size > out->logical_size - UFW_HEADER_SIZE) {
        set_issue(issue, PARSER_ISSUE_MALFORMED_STRUCTURE, PARSER_ERROR_COMPONENT_TABLE_TRUNCATED);
        snprintf(err, errlen, "Truncated .fwsc component table");
        return false;
    }
    const uint32_t metadata_end = UFW_HEADER_SIZE + table_size;

    uint32_t nonzero_header_bytes = 0;
    uint32_t first_nonzero_header_byte = 0;
    for (uint32_t i = 10; i < sizeof(head); ++i) {
        if (head[i] == 0) continue;
        if (nonzero_header_bytes == 0) first_nonzero_header_byte = i;
        ++nonzero_header_bytes;
    }
    if (nonzero_header_bytes != 0) {
        add_observation(out, OBSERVATION_UNINTERPRETED_HEADER_BYTES_NONZERO,
                        -1, -1, first_nonzero_header_byte, nonzero_header_bytes);
    }

    uint16_t calc_list_crc = 0;
    uint8_t entry[0x50];
    for (uint16_t i = 0; i < count; i++) {
        const uint32_t entry_offset = UFW_HEADER_SIZE + (uint32_t)i * sizeof(entry);
        if (!read_ufw(stream, woven_blocks, entry_offset, entry, sizeof(entry))) {
            set_issue(issue, PARSER_ISSUE_IO_FAILURE, PARSER_ERROR_COMPONENT_TABLE_READ, i);
            snprintf(err, errlen, "Read error in .fwsc component table");
            return false;
        }
        calc_list_crc = crc16_update(calc_list_crc, entry, sizeof(entry));
    }
    if (calc_list_crc != list_crc) {
        set_issue(issue, PARSER_ISSUE_INTEGRITY_FAILURE, PARSER_ERROR_COMPONENT_TABLE_CRC);
        snprintf(err, errlen, "Bad .fwsc file list CRC");
        return false;
    }

    for (uint16_t i = 0; i < count; i++) {
        const uint32_t entry_offset = UFW_HEADER_SIZE + (uint32_t)i * sizeof(entry);
        if (!read_ufw(stream, woven_blocks, entry_offset, entry, sizeof(entry))) {
            set_issue(issue, PARSER_ISSUE_IO_FAILURE, PARSER_ERROR_COMPONENT_TABLE_READ, i);
            snprintf(err, errlen, "Read error in .fwsc component table");
            return false;
        }
        enc(entry, sizeof(entry), 0xFFFF);

        ComponentInfo &component = out->components[i];
        component.type = u16le(entry, 0);
        component.index = u16le(entry, 2);
        component.declared_crc = u16le(entry, 4);
        component.logical_offset = u32le(entry, 8);
        component.size = u32le(entry, 12);
        copy_cstr(component.name, sizeof(component.name), entry + 0x40, 16);
        component.recognized_by_flasher = component.type == 0 && strcmp(component.name, "flash.bin") == 0;

        if (component.logical_offset > out->logical_size || component.size > out->logical_size - component.logical_offset) {
            set_issue(issue, PARSER_ISSUE_MALFORMED_STRUCTURE, PARSER_ERROR_COMPONENT_RANGE, i);
            snprintf(err, errlen, "Component %u (%s) outside package", i, component.name[0] ? component.name : "unnamed");
            return false;
        }
        component.package_offset = physical_offset(woven_blocks, component.logical_offset,
                                                   &component.package_contiguous, component.size);

        uint8_t buf[512];
        uint32_t done = 0;
        uint16_t crc = 0;
        while (done < component.size) {
            size_t take = component.size - done < sizeof(buf) ? component.size - done : sizeof(buf);
            if (!read_ufw(stream, woven_blocks, component.logical_offset + done, buf, take)) {
                set_issue(issue, PARSER_ISSUE_IO_FAILURE, PARSER_ERROR_COMPONENT_READ, i);
                snprintf(err, errlen, "Read error in component %u (%s)", i,
                         component.name[0] ? component.name : "unnamed");
                return false;
            }
            crc = crc16_update(crc, buf, take);
            done += (uint32_t)take;
        }
        component.calculated_crc = crc;
        component.crc_valid = crc == component.declared_crc;
        if (!component.crc_valid) {
            set_issue(issue, PARSER_ISSUE_INTEGRITY_FAILURE, PARSER_ERROR_COMPONENT_CRC, i);
            snprintf(err, errlen, "Component %u (%s) CRC mismatch", i,
                     component.name[0] ? component.name : "unnamed");
            return false;
        }
    }
    out->component_count = count;

    for (uint16_t i = 0; i < count; ++i) {
        const ComponentInfo &component = out->components[i];
        if (component.size == 0) {
            add_observation(out, OBSERVATION_ZERO_LENGTH_COMPONENT, i, -1,
                            component.logical_offset, 0);
        }
        if (component.logical_offset < metadata_end) {
            const uint32_t end = component.logical_offset + component.size;
            const uint32_t intersection_end = end < metadata_end ? end : metadata_end;
            add_observation(out, OBSERVATION_COMPONENT_INTERSECTS_METADATA, i, -1,
                            component.logical_offset, intersection_end - component.logical_offset);
        }
        for (uint16_t j = 0; j < i; ++j) {
            const ComponentInfo &other = out->components[j];
            if (component.index == other.index) {
                add_observation(out, OBSERVATION_DUPLICATE_COMPONENT_INDEX, i, j,
                                component.logical_offset, component.size);
            }
            if (ranges_overlap(component.logical_offset, component.size,
                               other.logical_offset, other.size)) {
                const uint32_t start = component.logical_offset > other.logical_offset
                                           ? component.logical_offset : other.logical_offset;
                const uint32_t component_end = component.logical_offset + component.size;
                const uint32_t other_end = other.logical_offset + other.size;
                const uint32_t end = component_end < other_end ? component_end : other_end;
                add_observation(out, OBSERVATION_COMPONENT_RANGES_OVERLAP, i, j,
                                start, end - start);
            }
        }
    }
    observe_unreferenced_ranges(out, metadata_end);
    return true;
}

const char *parser_issue_name(ParserIssueCode code) {
    switch (code) {
        case PARSER_ERROR_FILE_TOO_SMALL: return "file too small";
        case PARSER_ERROR_WOVEN_HEADER: return "invalid woven header";
        case PARSER_ERROR_LOGICAL_SIZE: return "invalid logical size";
        case PARSER_ERROR_HEADER_READ: return "header read failed";
        case PARSER_ERROR_HEADER_CRC: return "header CRC failed";
        case PARSER_ERROR_DECLARED_SIZE: return "declared size mismatch";
        case PARSER_ERROR_COMPONENT_COUNT: return "invalid component count";
        case PARSER_ERROR_COMPONENT_TABLE_TRUNCATED: return "truncated component table";
        case PARSER_ERROR_COMPONENT_TABLE_READ: return "component table read failed";
        case PARSER_ERROR_COMPONENT_TABLE_CRC: return "component table CRC failed";
        case PARSER_ERROR_COMPONENT_RANGE: return "component range outside container";
        case PARSER_ERROR_COMPONENT_READ: return "component read failed";
        case PARSER_ERROR_COMPONENT_CRC: return "component CRC failed";
        default: return "none";
    }
}

const char *structural_observation_name(StructuralObservationCode code) {
    switch (code) {
        case OBSERVATION_COMPONENT_INTERSECTS_METADATA: return "component range intersects header or table";
        case OBSERVATION_COMPONENT_RANGES_OVERLAP: return "component payload ranges overlap";
        case OBSERVATION_DUPLICATE_COMPONENT_INDEX: return "duplicate declared component index";
        case OBSERVATION_ZERO_LENGTH_COMPONENT: return "zero-length component";
        case OBSERVATION_UNREFERENCED_GAP: return "unreferenced gap between metadata or components";
        case OBSERVATION_TRAILING_UNREFERENCED_BYTES: return "trailing bytes are not referenced by a component";
        case OBSERVATION_UNINTERPRETED_HEADER_BYTES_NONZERO: return "uninterpreted header bytes are nonzero";
        default: return "none";
    }
}

bool inspect(Stream &stream, const char *filename, PackageInfo *out, char *err, size_t errlen) {
    *out = PackageInfo{};
    if (has_ext_ci(filename, ".fwsc")) {
        return inspect_fwsc(stream, out, err, errlen);
    }
    if (has_ext_ci(filename, ".bin")) {
        if (stream.size == FLASH_SIZE) {
            out->kind = KIND_BIN_FULL;
            out->flash_len = FLASH_SIZE;
            snprintf(out->identity, sizeof(out->identity), "%s", filename ? filename : "full.bin");
            return true;
        }
        if (stream.size > 0 && stream.size <= FLASH_SIZE - BOOT_AREA && (stream.size % SECTOR) == 0) {
            out->kind = KIND_BIN_APP;
            out->flash_len = stream.size;
            snprintf(out->identity, sizeof(out->identity), "%s", filename ? filename : "app.bin");
            return true;
        }
        snprintf(err, errlen, "Unsupported .bin size (%lu B)", (unsigned long)stream.size);
        return false;
    }
    // Fallback: try .fwsc
    return inspect_fwsc(stream, out, err, errlen);
}

bool read_flash_bytes(Stream &stream, const PackageInfo &pkg, uint32_t flash_addr, uint8_t *buf, size_t len) {
    if (pkg.kind == KIND_FWSC) {
        if (flash_addr > pkg.flash_len || len > pkg.flash_len - flash_addr) return false;
        return read_ufw(stream, pkg.ufw_woven_blocks, pkg.flash_off + flash_addr, buf, len);
    }
    if (pkg.kind == KIND_BIN_FULL) {
        if (flash_addr > pkg.flash_len || len > pkg.flash_len - flash_addr) return false;
        return stream.read_at(flash_addr, buf, len);
    }
    if (pkg.kind == KIND_BIN_APP) {
        if (flash_addr < BOOT_AREA) return false;
        uint32_t rel = flash_addr - BOOT_AREA;
        if (rel > pkg.flash_len || len > pkg.flash_len - rel) return false;
        return stream.read_at(rel, buf, len);
    }
    return false;
}

static bool app_read_stream(Stream &stream, const PackageInfo &pkg, uint32_t off, uint8_t *out, size_t n,
                            uint16_t chip_key) {
    uint32_t a = off - (off % 32);
    uint32_t skip = off % 32;
    size_t written = 0;
    uint8_t blk[32];
    while (written < n) {
        if (!read_flash_bytes(stream, pkg, BOOT_AREA + a, blk, 32)) return false;
        enc(blk, 32, (uint16_t)(chip_key ^ (uint16_t)(a >> 2)));
        size_t start = skip;
        size_t take = 32 - start;
        if (take > n - written) take = n - written;
        memcpy(out + written, blk + start, take);
        written += take;
        skip = 0;
        a += 32;
    }
    return true;
}

bool verify_app_area(Stream &stream, const PackageInfo &pkg, uint16_t chip_key, char *err, size_t errlen) {
    uint32_t files_checked = 0;
    for (uint32_t i = 0; i < 16; i++) {
        uint8_t raw[32];
        if (!app_read_stream(stream, pkg, i * 32, raw, 32, chip_key)) break;
        if (crc16_update(0, raw + 2, 30) != u16le(raw, 0)) break;
        uint16_t data_crc = u16le(raw, 2);
        uint32_t addr = u32le(raw, 4);
        uint32_t len = u32le(raw, 8);
        uint8_t attr = raw[12];
        if (attr == 0x82) {
            uint32_t end_addr = BOOT_AREA + addr + len;
            uint32_t max_end = pkg.kind == KIND_BIN_APP ? BOOT_AREA + pkg.flash_len : pkg.flash_len;
            if (addr > FLASH_SIZE || len > FLASH_SIZE || end_addr > max_end) {
                snprintf(err, errlen, "App file outside image bounds");
                return false;
            }
            uint16_t calc = 0;
            uint8_t buf[256];
            uint32_t done = 0;
            while (done < len) {
                size_t k = len - done < sizeof(buf) ? len - done : sizeof(buf);
                if (!app_read_stream(stream, pkg, addr + done, buf, k, chip_key)) {
                    snprintf(err, errlen, "Failed reading app file");
                    return false;
                }
                calc = crc16_update(calc, buf, k);
                done += (uint32_t)k;
            }
            if (calc != data_crc) {
                snprintf(err, errlen, "App CRC mismatch (wrong chip key 0x%04X?)", chip_key);
                return false;
            }
            files_checked++;
        }
    }
    if (files_checked == 0) {
        snprintf(err, errlen, "No valid app found for key 0x%04X", chip_key);
        return false;
    }
    return true;
}

bool model_matches(const PackageInfo &pkg, bool is_fm1, bool is_smk37) {
    if (pkg.kind != KIND_FWSC) return true;
    if (is_fm1) {
        return strcmp(pkg.model, "FM-1") == 0 || strcmp(pkg.model, "MiniFM") == 0;
    }
    if (is_smk37) {
        return strcmp(pkg.model, "SMK-37 Pro") == 0 || strcmp(pkg.model, "SMK-37 Elite") == 0 ||
               strcmp(pkg.model, "SMK-37+VA") == 0;
    }
    return false;
}

}  // namespace fw
