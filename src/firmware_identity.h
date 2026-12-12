#pragma once

#include <stddef.h>
#include <stdint.h>

#include "backup_metadata.h"
#include "ota_capability.h"

namespace firmware_identity {

static constexpr size_t RAW_IDENTITY_SIZE = 28;
static constexpr size_t SOURCE_SIZE = 56;
static constexpr size_t LIMITATION_SIZE = 112;
static constexpr size_t MAX_RECORDS = 32;

struct Observation {
    char raw_identity[RAW_IDENTITY_SIZE] = {};
    bool identity_valid = false;
    bool build_hash_valid = false;
    uint8_t build_hash[ota_capability::BUILD_HASH_SIZE] = {};
    bool rescue_bootloader_verified = false;
};

class SessionEvidence {
public:
    void clear() { observation_ = Observation{}; }
    void retain(const Observation &observation) { observation_ = observation; }
    Observation observation() const { return observation_; }

private:
    Observation observation_;
};

struct Description {
    backup_metadata::Identity identity;
    char source[SOURCE_SIZE] = {};
    char limitation[LIMITATION_SIZE] = {};
};

struct LearnedRecord {
    char raw_identity[RAW_IDENTITY_SIZE] = {};
    bool build_hash_valid = false;
    uint8_t build_hash[ota_capability::BUILD_HASH_SIZE] = {};
    char name[backup_metadata::NAME_SIZE] = {};
    char version[backup_metadata::VERSION_SIZE] = {};
    bool version_known = false;
};

enum Status : uint8_t {
    STATUS_UNKNOWN = 0,
    STATUS_RECOGNISED,
    STATUS_AMBIGUOUS,
};

Status resolve(const Observation &observation, const LearnedRecord *records,
               size_t record_count, Description *description);
bool make_record(const Observation &observation, const backup_metadata::Identity &identity,
                 LearnedRecord *record);
bool same_description(const LearnedRecord &a, const LearnedRecord &b);

}  // namespace firmware_identity