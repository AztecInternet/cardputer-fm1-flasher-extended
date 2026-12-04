#include "artifact.h"

#include <stdio.h>
#include <string.h>

namespace artifact {

SubrangeSource::SubrangeSource(fw::Stream &parent, uint32_t offset, uint32_t length)
    : parent_(parent), parent_offset_(offset), valid_(offset <= parent.size && length <= parent.size - offset) {
    size = valid_ ? length : 0;
}

bool SubrangeSource::read_at(uint32_t offset, uint8_t *buf, size_t len) {
    if (!valid_ || offset > size || len > (size_t)(size - offset)) return false;
    return parent_.read_at(parent_offset_ + offset, buf, len);
}

namespace {

class UfwSource : public fw::Stream {
public:
    UfwSource(fw::Stream &physical, uint32_t woven_blocks, uint32_t logical_size)
        : physical_(physical), woven_blocks_(woven_blocks) {
        size = logical_size;
    }

    bool read_at(uint32_t offset, uint8_t *buf, size_t len) override {
        return fw::read_ufw_bytes(physical_, woven_blocks_, size, offset, buf, len);
    }

private:
    fw::Stream &physical_;
    uint32_t woven_blocks_;
};

static void set_text(char *dst, size_t dst_len, const char *src) {
    snprintf(dst, dst_len, "%s", src ? src : "");
}

static uint16_t add_node(Report &report, uint16_t parent, uint8_t depth) {
    if (report.node_count >= MAX_NODES) return NO_NODE;
    uint16_t index = report.node_count++;
    Node &node = report.nodes[index];
    node = Node{};
    node.parent = parent;
    node.depth = depth;
    if (parent != NO_NODE) {
        Node &p = report.nodes[parent];
        if (p.first_child == NO_NODE) {
            p.first_child = index;
        } else {
            uint16_t child = p.first_child;
            while (report.nodes[child].next_sibling != NO_NODE) child = report.nodes[child].next_sibling;
            report.nodes[child].next_sibling = index;
        }
        p.child_count++;
    }
    return index;
}

static void add_warning(Report &report, uint16_t node, WarningCode code, const char *text) {
    uint16_t index = report.warning_count;
    if (index >= MAX_WARNINGS) {
        // Capacity warnings describe omitted report data and must not be hidden
        // by earlier low-priority "unknown raw bytes" warnings.
        if (code != WARNING_NESTING_LIMIT && code != WARNING_NODE_LIMIT) return;
        index = MAX_WARNINGS - 1;
    } else {
        report.warning_count++;
    }
    Warning &warning = report.warnings[index];
    warning.code = code;
    warning.node = node;
    set_text(warning.text, sizeof(warning.text), text);
}

static void classify_raw(fw::Stream &source, Report &report, uint16_t node_index) {
    Node &node = report.nodes[node_index];
    node.size = source.size;
    node.structure = STRUCTURE_NOT_APPLICABLE;
    node.integrity = INTEGRITY_NOT_AVAILABLE;
    node.format = classify_unstructured_size(source.size);
    if (node.format == FORMAT_RAW_FLASH_IMAGE) {
        add_warning(report, node_index, WARNING_UNVERIFIED_FULL_IMAGE,
                    "1 MiB raw image; provenance and backup status are not verified");
    } else if (node.format == FORMAT_RAW_BINARY) {
        add_warning(report, node_index, WARNING_UNVERIFIED_ALIGNED_BINARY,
                    "sector-aligned raw data; no flash role or destination is inferred");
    } else {
        add_warning(report, node_index, WARNING_UNKNOWN_FORMAT,
                    "content does not match a supported structured artifact");
    }
}

static void inspect_node(fw::Stream &source, Report &report, uint16_t node_index) {
    Node &node = report.nodes[node_index];
    node.size = source.size;

    if (!fw::looks_like_fwsc(source)) {
        classify_raw(source, report, node_index);
        return;
    }

    node.format = FORMAT_FWSC;
    uint32_t probed_woven_blocks = 0;
    char identity_error[96] = {};
    fw::read_fwsc_identity(source, node.identity, sizeof(node.identity), &probed_woven_blocks,
                           identity_error, sizeof(identity_error));
    fw::PackageContents contents;
    fw::ParserIssue parse_issue;
    char parse_error[128] = {};
    if (!fw::inspect_components(source, &contents, parse_error, sizeof(parse_error), &parse_issue)) {
        node.structure = STRUCTURE_MALFORMED;
        node.integrity = parse_issue.issue_class == fw::PARSER_ISSUE_INTEGRITY_FAILURE
                             ? INTEGRITY_FAILED : INTEGRITY_NOT_AVAILABLE;
        set_text(node.error, sizeof(node.error), parse_error);
        return;
    }

    node.structure = STRUCTURE_VALID;
    node.integrity = INTEGRITY_VERIFIED;
    set_text(node.identity, sizeof(node.identity), contents.identity);
    if (node.depth >= MAX_NESTING_DEPTH) {
        add_warning(report, node_index, WARNING_NESTING_LIMIT,
                    "nested artifact depth limit reached; components were not expanded");
        return;
    }

    UfwSource logical(source, contents.ufw_woven_blocks, contents.logical_size);
    for (uint16_t i = 0; i < contents.component_count; i++) {
        const fw::ComponentInfo &component = contents.components[i];
        uint16_t child_index = add_node(report, node_index, (uint8_t)(node.depth + 1));
        if (child_index == NO_NODE) {
            add_warning(report, node_index, WARNING_NODE_LIMIT,
                        "artifact node limit reached; remaining components were not expanded");
            return;
        }
        Node &child = report.nodes[child_index];
        set_text(child.name, sizeof(child.name), component.name);
        child.component_type = component.type;
        child.component_index = component.index;
        child.logical_offset = component.logical_offset;
        child.package_offset = component.package_offset;
        child.package_contiguous = component.package_contiguous;
        child.declared_crc = component.declared_crc;
        child.calculated_crc = component.calculated_crc;

        SubrangeSource component_source(logical, component.logical_offset, component.size);
        if (!component_source.valid()) {
            child.format = FORMAT_UNKNOWN;
            child.structure = STRUCTURE_MALFORMED;
            set_text(child.error, sizeof(child.error), "component range is outside logical UFW data");
            continue;
        }
        inspect_node(component_source, report, child_index);
        // For an otherwise unstructured/raw child, the enclosing FWSC table's
        // declared CRC is still an available and verified integrity result.
        if (child.integrity == INTEGRITY_NOT_AVAILABLE) child.integrity = INTEGRITY_VERIFIED;
    }
}

}  // namespace

bool inspect(fw::Stream &source, Report *out, char *err, size_t errlen) {
    if (!out) {
        if (err && errlen) snprintf(err, errlen, "No artifact report destination");
        return false;
    }
    *out = Report{};
    uint16_t root = add_node(*out, NO_NODE, 0);
    if (root == NO_NODE) {
        if (err && errlen) snprintf(err, errlen, "Cannot create artifact root");
        return false;
    }
    out->root = root;
    inspect_node(source, *out, root);
    if (err && errlen) err[0] = 0;
    return true;
}

Format classify_unstructured_size(uint32_t size) {
    if (size == fw::FLASH_SIZE) return FORMAT_RAW_FLASH_IMAGE;
    if (size > 0 && size % fw::SECTOR == 0) return FORMAT_RAW_BINARY;
    return FORMAT_UNKNOWN_BINARY;
}

const char *format_name(Format format) {
    switch (format) {
        case FORMAT_FWSC: return "FWSC/UFW package";
        case FORMAT_RAW_FLASH_IMAGE: return "raw 1 MiB flash image";
        case FORMAT_RAW_BINARY: return "raw sector-aligned binary";
        case FORMAT_UNKNOWN_BINARY: return "unknown binary data";
        default: return "unknown";
    }
}

const char *structure_name(StructureStatus status) {
    switch (status) {
        case STRUCTURE_VALID: return "valid";
        case STRUCTURE_MALFORMED: return "malformed";
        default: return "not applicable";
    }
}

const char *integrity_name(IntegrityStatus status) {
    switch (status) {
        case INTEGRITY_VERIFIED: return "verified";
        case INTEGRITY_FAILED: return "failed";
        default: return "not available";
    }
}

}  // namespace artifact