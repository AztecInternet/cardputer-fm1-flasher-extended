// Bounded, read-only firmware recognition and evidence reporting.
//
// Recognition describes claims. It does not grant installation authority,
// choose flash destinations, communicate with hardware or write any bytes.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "artifact.h"

namespace recognition {

static constexpr uint8_t MAX_REGISTRY_ENTRIES = 24;
static constexpr uint8_t MAX_COMPONENT_PREDICATES = 4;
static constexpr uint8_t MAX_CANDIDATES = 8;
static constexpr uint8_t MAX_EVIDENCE = 24;
static constexpr uint8_t MAX_CONFLICTS = 8;
static constexpr uint8_t MAX_WARNINGS = 8;
static constexpr uint8_t MAX_ROLE_CLAIMS = 16;
static constexpr uint8_t NO_CANDIDATE = 0xFF;

enum Family : uint8_t {
    FAMILY_UNKNOWN = 0,
    FAMILY_OFFICIAL_MVAVE,
    FAMILY_FELUCCA,
    FAMILY_JIANT,
    FAMILY_SKIFF,
    FAMILY_SLOOP,
    FAMILY_BAUD_GIRL_FM1_VA,
    FAMILY_SMK37_SNOOP37,
    FAMILY_OTHER_DERIVATIVE,
};

enum ArtifactRole : uint8_t {
    ROLE_UNKNOWN = 0,
    ROLE_FIRMWARE_PACKAGE,
    ROLE_APPLICATION_IMAGE,
    ROLE_OTA_LOADER,
    ROLE_FULL_FLASH_IMAGE,
    ROLE_DEVICE_BACKUP,
    ROLE_CONFIGURATION_DATA,
    ROLE_CALIBRATION_DATA,
    ROLE_UNKNOWN_COMPONENT,
};

enum EvidenceLevel : uint8_t {
    E0_WEAK_HINT = 0,
    E1_STRUCTURAL,
    E2_FIRMWARE_MARKER,
    E3_EXACT_HASH,
    E4_AUTHENTICATED_METADATA,
};

enum Confidence : uint8_t {
    CONFIDENCE_NONE = 0,
    CONFIDENCE_WEAK,
    CONFIDENCE_STRUCTURAL,
    CONFIDENCE_LIMITED,
    CONFIDENCE_STRONG,
    CONFIDENCE_AUTHENTICATED,
};

enum Status : uint8_t {
    STATUS_UNKNOWN = 0,
    STATUS_RECOGNISED_LIMITED,
    STATUS_RECOGNISED_STRONG,
    STATUS_AMBIGUOUS,
    STATUS_CORRUPTED,
    STATUS_MALFORMED,
    STATUS_UNSUPPORTED,
    STATUS_INCOMPATIBLE,
};

enum EvidenceKind : uint8_t {
    EVIDENCE_FILENAME = 0,
    EVIDENCE_CATALOG_LABEL,
    EVIDENCE_USER_DESCRIPTION,
    EVIDENCE_ARTIFACT_FORMAT,
    EVIDENCE_STRUCTURE_VALID,
    EVIDENCE_INTEGRITY_VERIFIED,
    EVIDENCE_PACKAGE_IDENTITY,
    EVIDENCE_COMPONENT_MARKER,
    EVIDENCE_EXACT_HASH,
    EVIDENCE_AUTHENTICATED_METADATA,
};

enum ConflictKind : uint8_t {
    CONFLICT_FAMILY = 0,
    CONFLICT_VARIANT,
    CONFLICT_VERSION,
    CONFLICT_HARDWARE_TARGET,
};

enum WarningCode : uint8_t {
    WARNING_REGISTRY_TRUNCATED = 0,
    WARNING_CANDIDATE_LIMIT,
    WARNING_EVIDENCE_LIMIT,
    WARNING_CONFLICT_LIMIT,
    WARNING_ROLE_LIMIT,
    WARNING_OTA_ROLE_UNVERIFIED,
    WARNING_RAW_IMAGE_NOT_BACKUP,
    WARNING_UNRECOGNISED_VALID_PACKAGE,
};

enum TextMatch : uint8_t {
    MATCH_NONE = 0,
    MATCH_EXACT,
    MATCH_PREFIX,
    MATCH_CONTAINS,
};

struct Hints {
    const char *filename = nullptr;
    const char *catalog_label = nullptr;
    const char *user_description = nullptr;
};

struct ComponentPredicate {
    char name[17] = {};
    TextMatch name_match = MATCH_NONE;
    uint16_t type = 0;
    bool require_type = false;
};

// Registry rules are caller-owned values copied into Registry. E0 rules may
// use weak external hints. E2 rules must contain a repository/trust-source
// backed package identity or component marker. E3/E4 rules are deliberately
// rejected until exact-hash/authentication verifiers are implemented.
struct Rule {
    Family family = FAMILY_UNKNOWN;
    char variant[32] = {};
    char version[24] = {};
    char hardware_target[32] = {};
    ArtifactRole role = ROLE_UNKNOWN;
    EvidenceLevel level = E0_WEAK_HINT;

    artifact::Format required_format = artifact::FORMAT_UNKNOWN;
    char identity[64] = {};
    TextMatch identity_match = MATCH_NONE;
    char filename[64] = {};
    TextMatch filename_match = MATCH_NONE;
    char catalog_label[64] = {};
    TextMatch catalog_label_match = MATCH_NONE;
    char user_description[64] = {};
    TextMatch user_description_match = MATCH_NONE;
    uint8_t component_count = 0;
    ComponentPredicate components[MAX_COMPONENT_PREDICATES] = {};
};

struct Registry {
    uint8_t count = 0;
    Rule entries[MAX_REGISTRY_ENTRIES] = {};
};

struct Candidate {
    Family family = FAMILY_UNKNOWN;
    char variant[32] = {};
    char version[24] = {};
    char hardware_target[32] = {};
    ArtifactRole role = ROLE_UNKNOWN;
    EvidenceLevel highest_evidence = E0_WEAK_HINT;
    uint8_t evidence_count = 0;
};

struct Evidence {
    EvidenceLevel level = E0_WEAK_HINT;
    EvidenceKind kind = EVIDENCE_FILENAME;
    uint8_t candidate = NO_CANDIDATE;
    uint16_t node = artifact::NO_NODE;
    char text[96] = {};
};

struct Conflict {
    ConflictKind kind = CONFLICT_FAMILY;
    uint8_t first_candidate = NO_CANDIDATE;
    uint8_t second_candidate = NO_CANDIDATE;
    char text[96] = {};
};

struct Warning {
    WarningCode code = WARNING_UNRECOGNISED_VALID_PACKAGE;
    uint16_t node = artifact::NO_NODE;
    char text[96] = {};
};

struct RoleClaim {
    uint16_t node = artifact::NO_NODE;
    ArtifactRole role = ROLE_UNKNOWN;
    EvidenceLevel evidence = E0_WEAK_HINT;
    bool ambiguous = false;
    char text[80] = {};
};

struct Identity {
    bool known = false;
    Family family = FAMILY_UNKNOWN;
    char variant[32] = {};
    char version[24] = {};
    char hardware_target[32] = {};
};

struct Report {
    Status status = STATUS_UNKNOWN;
    Confidence confidence = CONFIDENCE_NONE;
    Identity identity = {};
    uint8_t candidate_count = 0;
    uint8_t evidence_count = 0;
    uint8_t conflict_count = 0;
    uint8_t warning_count = 0;
    uint8_t role_count = 0;
    Candidate candidates[MAX_CANDIDATES] = {};
    Evidence evidence[MAX_EVIDENCE] = {};
    Conflict conflicts[MAX_CONFLICTS] = {};
    Warning warnings[MAX_WARNINGS] = {};
    RoleClaim roles[MAX_ROLE_CLAIMS] = {};
};

void clear_registry(Registry *registry);
bool add_rule(Registry *registry, const Rule &rule, char *err, size_t errlen);

// The production registry intentionally starts without firmware signatures:
// the repository currently contains no verified real-family marker registry.
// Family enum values provide stable expansion points for future trusted rules.
const Registry &production_registry();

bool recognise(const artifact::Report &artifact_report, const Registry &registry,
               const Hints &hints, Report *out, char *err, size_t errlen);
bool recognise(const artifact::Report &artifact_report, const Hints &hints,
               Report *out, char *err, size_t errlen);

const char *family_name(Family family);
const char *role_name(ArtifactRole role);
const char *evidence_level_name(EvidenceLevel level);
const char *confidence_name(Confidence confidence);
const char *status_name(Status status);

}  // namespace recognition