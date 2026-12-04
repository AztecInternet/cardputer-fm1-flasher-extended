#include "fm1pkg_writer_source.h"

#include <stdio.h>
#include <string.h>

namespace fm1pkg {
namespace portable {
namespace {

void set_error(char *error, size_t error_length, const char *text) {
    if (error && error_length > 0) snprintf(error, error_length, "%s", text);
}

bool same_digest(const Digest &left, const Digest &right) {
    return memcmp(left.bytes, right.bytes, sizeof(left.bytes)) == 0;
}

bool same_text(const char *left, const char *right) {
    return left && right && strcmp(left, right) == 0;
}

bool range_valid(uint32_t start, uint32_t length, uint32_t limit) {
    return length != 0 && start <= limit && length <= limit - start;
}

bool ranges_overlap(uint32_t left_start, uint32_t left_length,
                    uint32_t right_start, uint32_t right_length) {
    return left_start < right_start + right_length &&
           right_start < left_start + left_length;
}

const PayloadRule *find_payload(const Profile &profile, const char *payload_id) {
    if (!payload_id) return nullptr;
    for (const PayloadRule &payload : profile.payload_rules) {
        if (same_text(payload.payload_id, payload_id)) return &payload;
    }
    return nullptr;
}

bool validate_payloads(const Profile &profile, const fw::PackageContents &contents,
                       char *error, size_t error_length) {
    if (profile.payload_rules.empty() || !profile.payload_rules.data ||
        profile.payload_rules.size() > fw::MAX_COMPONENTS) {
        set_error(error, error_length, "profile has no bounded payload rules");
        return false;
    }
    for (size_t i = 0; i < profile.payload_rules.size(); ++i) {
        const PayloadRule &payload = profile.payload_rules[i];
        if (!payload.payload_id || !payload.role || payload.length == 0 ||
            payload.component_index >= contents.component_count) {
            set_error(error, error_length, "profile contains malformed payload metadata");
            return false;
        }
        const fw::ComponentInfo &component = contents.components[payload.component_index];
        if (payload.source_offset > component.size ||
            payload.length > component.size - payload.source_offset) {
            set_error(error, error_length, "profile payload exceeds its inspected component");
            return false;
        }
        for (size_t earlier = 0; earlier < i; ++earlier) {
            if (same_text(profile.payload_rules[earlier].payload_id, payload.payload_id)) {
                set_error(error, error_length, "profile contains duplicate payload ids");
                return false;
            }
        }
    }
    return true;
}

bool validate_regions(const Profile &profile, uint32_t write_start, uint32_t write_length,
                      char *error, size_t error_length) {
    if (profile.installation_map.empty() || !profile.installation_map.data) {
        set_error(error, error_length, "profile has no installation region map");
        return false;
    }
    bool covered_by_candidate = false;
    for (const Region &region : profile.installation_map) {
        if (!region.id || !region.policy ||
            !range_valid(region.start, region.length, profile.flash_geometry)) {
            set_error(error, error_length, "profile contains malformed installation regions");
            return false;
        }
        if (strcmp(region.policy, "candidate_write") == 0) {
            const uint32_t relative = write_start >= region.start
                                          ? write_start - region.start
                                          : UINT32_MAX;
            if (relative <= region.length && write_length <= region.length - relative) {
                covered_by_candidate = true;
            }
        } else if (strcmp(region.policy, "protected") != 0 &&
                   strcmp(region.policy, "preserve") != 0 &&
                   strcmp(region.policy, "preserve_pending_resolution") != 0) {
            set_error(error, error_length, "profile contains an unsupported region policy");
            return false;
        } else if (ranges_overlap(write_start, write_length, region.start, region.length)) {
            set_error(error, error_length, "application write overlaps a protected or preserved region");
            return false;
        }
    }
    if (!covered_by_candidate) {
        set_error(error, error_length, "application write is not contained in a candidate-write region");
        return false;
    }
    return true;
}

}  // namespace

bool validate_application_writer_mapping(const Profile &profile,
                                         const fw::PackageContents &contents,
                                         ApplicationWriterMapping *mapping,
                                         char *error, size_t error_length) {
    if (!mapping) {
        set_error(error, error_length, "no application mapping destination");
        return false;
    }
    if (error && error_length > 0) error[0] = 0;
    *mapping = ApplicationWriterMapping{};
    if (!same_text(profile.target_model, "M-VAVE_FM-1") ||
        profile.flash_geometry != fw::FLASH_SIZE ||
        !profile.source.profile_id || !profile.source.expected_identity ||
        profile.source.components.empty() || !profile.source.components.data ||
        profile.source.components.size() > fw::MAX_COMPONENTS ||
        contents.component_count == 0 || contents.component_count > fw::MAX_COMPONENTS ||
        profile.operations.empty() || !profile.operations.data || profile.operations.size() > 64 ||
        !structure_matches(profile.source, contents)) {
        set_error(error, error_length, "profile is not a supported original FM-1 mapping");
        return false;
    }
    if (!validate_payloads(profile, contents, error, error_length)) return false;

    const Operation *write = nullptr;
    const PayloadRule *write_payload = nullptr;
    for (size_t i = 0; i < profile.operations.size(); ++i) {
        const Operation &operation = profile.operations[i];
        if (!operation.id || !operation.type) {
            set_error(error, error_length, "profile contains malformed operation metadata");
            return false;
        }
        for (size_t earlier = 0; earlier < i; ++earlier) {
            if (same_text(profile.operations[earlier].id, operation.id)) {
                set_error(error, error_length, "profile contains duplicate operation ids");
                return false;
            }
        }
        if (strcmp(operation.type, "compare_equal") == 0) {
            const PayloadRule *payload = find_payload(profile, operation.payload_id);
            if (!payload || payload->writable || operation.destination_length != payload->length ||
                !range_valid(operation.destination_start, operation.destination_length,
                             profile.flash_geometry)) {
                set_error(error, error_length, "profile contains an invalid comparison operation");
                return false;
            }
        } else if (strcmp(operation.type, "write") == 0) {
            const PayloadRule *payload = find_payload(profile, operation.payload_id);
            if (write || !payload || !payload->writable || operation.source_length == 0 ||
                operation.source_length != operation.destination_length ||
                operation.source_start > payload->length ||
                operation.source_length > payload->length - operation.source_start ||
                !range_valid(operation.destination_start, operation.destination_length,
                             profile.flash_geometry)) {
                set_error(error, error_length, "profile must contain one valid bounded write operation");
                return false;
            }
            write = &operation;
            write_payload = payload;
        } else if (strcmp(operation.type, "verify_readback") == 0) {
            const Operation *target = nullptr;
            for (size_t earlier = 0; earlier < i; ++earlier) {
                if (same_text(profile.operations[earlier].id, operation.target_operation)) {
                    target = &profile.operations[earlier];
                    break;
                }
            }
            if (!target || strcmp(target->type, "write") != 0 || !operation.method) {
                set_error(error, error_length, "profile contains an invalid readback operation");
                return false;
            }
        } else {
            set_error(error, error_length, "profile contains an unsupported operation");
            return false;
        }
    }
    if (!write || !write_payload ||
        write->destination_start < writer::BOOT_AREA ||
        write->destination_start % writer::SECTOR != 0 ||
        write->destination_length % writer::SECTOR != 0 ||
        write->destination_start > writer::END ||
        write->destination_length > writer::END - write->destination_start ||
        !validate_regions(profile, write->destination_start, write->destination_length,
                          error, error_length)) {
        if (error && error_length > 0 && error[0] == 0)
            set_error(error, error_length, "write operation is incompatible with writer sector bounds");
        return false;
    }

    const fw::ComponentInfo &component = contents.components[write_payload->component_index];
    mapping->payload = write_payload;
    mapping->operation = write;
    mapping->component_index = write_payload->component_index;
    mapping->component_offset = component.logical_offset;
    mapping->component_size = component.size;
    mapping->source_offset = write_payload->source_offset + write->source_start;
    mapping->destination_start = write->destination_start;
    mapping->length = write->destination_length;
    return true;
}

bool WriterSourceAdapter::read_sector(void *context, uint32_t address,
                                      uint8_t out[writer::SECTOR],
                                      char *error, size_t error_length) {
    WriterSourceAdapter *adapter = static_cast<WriterSourceAdapter *>(context);
    if (!adapter || !adapter->prepared_ || !adapter->stream_ || !out) {
        set_error(error, error_length, "writer source adapter is not prepared");
        return false;
    }
    if (adapter->stream_->size != adapter->source_size_) {
        set_error(error, error_length, "firmware source size changed after adapter preparation");
        return false;
    }
    if (address % writer::SECTOR != 0 ||
        address < adapter->mapping_.destination_start ||
        address > adapter->mapping_.destination_start + adapter->mapping_.length - writer::SECTOR) {
        set_error(error, error_length, "requested sector is outside the bounded application write");
        return false;
    }
    const uint32_t relative = address - adapter->mapping_.destination_start;
    const uint32_t component_range = adapter->mapping_.source_offset + relative;
    if (component_range > adapter->mapping_.component_size ||
        writer::SECTOR > adapter->mapping_.component_size - component_range ||
        adapter->mapping_.component_offset > UINT32_MAX - component_range ||
        !fw::read_ufw_bytes(*adapter->stream_, adapter->woven_blocks_, adapter->logical_size_,
                            adapter->mapping_.component_offset + component_range,
                            out, writer::SECTOR)) {
        set_error(error, error_length, "failed to read bounded application sector");
        return false;
    }
    return true;
}

bool prepare_writer_source_adapter(fw::Stream &source,
                                   const RecognitionReport &recognition,
                                   WriterSourceAdapter *adapter,
                                   StreamWorkspace *workspace,
                                   char *error, size_t error_length) {
    if (!adapter || !workspace) {
        set_error(error, error_length, "no writer source adapter or workspace");
        return false;
    }
    if (error && error_length > 0) error[0] = 0;
    adapter->prepared_ = false;
    adapter->stream_ = nullptr;
    adapter->source_ = writer::Source{};
    adapter->mapping_ = ApplicationWriterMapping{};

    if (recognition.level != RECOGNITION_EXACT_MATCH ||
        recognition.inspection != INSPECTION_VALID_FWSC ||
        !recognition.selected_profile || !recognition.selected_profile->source.profile_id) {
        set_error(error, error_length, "firmware is not an exactly recognised registered profile");
        return false;
    }
    const Profile *registered = find_profile(recognition.selected_profile->source.profile_id);
    if (!registered || registered != recognition.selected_profile) {
        set_error(error, error_length, "recognition profile is not the immutable registry entry");
        return false;
    }
    if (recognition.source_size != source.size ||
        !source_identity_matches(registered->source, source.size, recognition.sha256) ||
        !structure_matches(registered->source, recognition.contents)) {
        set_error(error, error_length, "recognition report does not match the registered source metadata");
        return false;
    }
    Digest current_digest;
    if (!hash_stream(source, &current_digest, workspace, error, error_length)) return false;
    if (!same_digest(current_digest, recognition.sha256) ||
        !same_digest(current_digest, registered->source.expected_sha256)) {
        set_error(error, error_length, "firmware source changed after exact recognition");
        return false;
    }
    if (!validate_application_writer_mapping(*registered, recognition.contents,
                                             &adapter->mapping_, error, error_length)) return false;

    adapter->stream_ = &source;
    adapter->source_size_ = source.size;
    adapter->woven_blocks_ = recognition.contents.ufw_woven_blocks;
    adapter->logical_size_ = recognition.contents.logical_size;
    adapter->source_ = {
        registered->source.profile_id,
        adapter->mapping_.destination_start,
        adapter->mapping_.destination_start + adapter->mapping_.length,
        0,
        0,
        WriterSourceAdapter::read_sector,
        adapter,
    };
    adapter->prepared_ = true;
    return true;
}

}  // namespace portable
}  // namespace fm1pkg