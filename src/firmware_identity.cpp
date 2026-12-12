#include "firmware_identity.h"

#include <stdio.h>
#include <string.h>

namespace firmware_identity {
namespace {

void copy_text(char *out, size_t capacity, const char *text) {
    if (out && capacity) snprintf(out, capacity, "%s", text ? text : "");
}

bool valid_identity(const char *value) {
    if (!value || !value[0] || !memchr(value, 0, RAW_IDENTITY_SIZE)) return false;
    for (const char *p = value; *p; ++p)
        if ((uint8_t)*p < 0x20 || (uint8_t)*p > 0x7e) return false;
    return true;
}

bool usable_record(const LearnedRecord &record) {
    return valid_identity(record.raw_identity) && record.name[0] &&
           memchr(record.name, 0, sizeof record.name) &&
           (!record.version_known || (record.version[0] &&
                                      memchr(record.version, 0, sizeof record.version)));
}

bool matches_build(const Observation &observation, const LearnedRecord &record) {
    return observation.build_hash_valid && record.build_hash_valid &&
           memcmp(observation.build_hash, record.build_hash,
                  sizeof observation.build_hash) == 0;
}

bool matches_identity(const Observation &observation, const LearnedRecord &record) {
    return observation.identity_valid &&
           strcmp(observation.raw_identity, record.raw_identity) == 0;
}

Status select_matches(const Observation &observation, const LearnedRecord *records,
                      size_t count, bool by_build, Description *description) {
    const LearnedRecord *selected = nullptr;
    for (size_t i = 0; records && i < count && i < MAX_RECORDS; ++i) {
        if (!usable_record(records[i])) continue;
        const bool match = by_build ? matches_build(observation, records[i])
                                    : matches_identity(observation, records[i]);
        if (!match) continue;
        if (!selected) selected = &records[i];
        else if (!same_description(*selected, records[i])) {
            copy_text(description->limitation, sizeof description->limitation,
                      by_build ? "Conflicting local records share this installed build hash"
                               : "This installed identity is associated with more than one firmware");
            return STATUS_AMBIGUOUS;
        }
    }
    if (!selected) return STATUS_UNKNOWN;
    description->identity.known = true;
    description->identity.version_known = selected->version_known;
    copy_text(description->identity.name, sizeof description->identity.name, selected->name);
    copy_text(description->identity.version, sizeof description->identity.version,
              selected->version_known ? selected->version : "");
    copy_text(description->source, sizeof description->source,
              by_build ? "Verified installation record and installed build hash"
                       : "Verified installation record and installed device identity");
    if (!by_build && !selected->version_known)
        copy_text(description->limitation, sizeof description->limitation,
                  "Firmware family recognised; release version was not established");
    return STATUS_RECOGNISED;
}

}  // namespace

bool same_description(const LearnedRecord &a, const LearnedRecord &b) {
    return strcmp(a.name, b.name) == 0 && a.version_known == b.version_known &&
           (!a.version_known || strcmp(a.version, b.version) == 0);
}

Status resolve(const Observation &observation, const LearnedRecord *records,
               size_t record_count, Description *description) {
    if (!description) return STATUS_UNKNOWN;
    *description = Description{};
    if (observation.rescue_bootloader_verified) {
        description->identity.known = true;
        copy_text(description->identity.name, sizeof description->identity.name,
                  "FM1-Bootloader");
        copy_text(description->source, sizeof description->source,
                  "Verified rescue bootloader identity and read-only loader query");
        copy_text(description->limitation, sizeof description->limitation,
                  "This is a rescued bootloader state, not synthesiser firmware");
        return STATUS_RECOGNISED;
    }
    Status status = select_matches(observation, records, record_count, true, description);
    if (status != STATUS_UNKNOWN) return status;
    status = select_matches(observation, records, record_count, false, description);
    if (status != STATUS_UNKNOWN) return status;
    if (observation.identity_valid &&
        strcmp(observation.raw_identity, "FM-1_9673539") == 0) {
        description->identity.known = true;
        copy_text(description->identity.name, sizeof description->identity.name, "JamesOS");
        copy_text(description->source, sizeof description->source,
                  "Installed device identity (physically verified mapping)");
        copy_text(description->limitation, sizeof description->limitation,
                  "Exact JamesOS release version is unavailable");
        return STATUS_RECOGNISED;
    }
    copy_text(description->limitation, sizeof description->limitation,
              observation.identity_valid
                  ? "No reliable descriptive mapping exists for the observed installed identity"
                  : "Installed firmware identity was unavailable before download mode");
    return STATUS_UNKNOWN;
}

bool make_record(const Observation &observation, const backup_metadata::Identity &identity,
                 LearnedRecord *record) {
    if (record) *record = LearnedRecord{};
    if (!record || !observation.identity_valid || !valid_identity(observation.raw_identity) ||
        !identity.known || !identity.name[0]) return false;
    copy_text(record->raw_identity, sizeof record->raw_identity, observation.raw_identity);
    record->build_hash_valid = observation.build_hash_valid;
    if (record->build_hash_valid)
        memcpy(record->build_hash, observation.build_hash, sizeof record->build_hash);
    copy_text(record->name, sizeof record->name, identity.name);
    record->version_known = identity.version_known && identity.version[0];
    copy_text(record->version, sizeof record->version,
              record->version_known ? identity.version : "");
    return true;
}

}  // namespace firmware_identity