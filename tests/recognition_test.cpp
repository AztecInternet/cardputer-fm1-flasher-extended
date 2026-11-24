#include "recognition.h"

#include <stdio.h>
#include <string.h>

#include <type_traits>

namespace {

static int passed;
static int failed;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                                      \
            return false;                                                                                              \
        }                                                                                                              \
    } while (0)

template <typename T, typename = void>
struct has_install_allowed : std::false_type {};
template <typename T>
struct has_install_allowed<T, std::void_t<decltype(&T::install_allowed)>> : std::true_type {};

template <typename T, typename = void>
struct has_install_eligible : std::false_type {};
template <typename T>
struct has_install_eligible<T, std::void_t<decltype(&T::install_eligible)>> : std::true_type {};

template <typename T, typename = void>
struct has_flash_destination : std::false_type {};
template <typename T>
struct has_flash_destination<T, std::void_t<decltype(&T::flash_destination)>> : std::true_type {};

static_assert(!has_install_allowed<recognition::Report>::value, "recognition must not grant installation authority");
static_assert(!has_install_eligible<recognition::Report>::value, "recognition must not decide installation eligibility");
static_assert(!has_flash_destination<recognition::Report>::value, "recognition must not expose flash destinations");

artifact::Report make_root(artifact::Format format, artifact::StructureStatus structure,
                           artifact::IntegrityStatus integrity, const char *identity = "") {
    artifact::Report report;
    report.root = 0;
    report.node_count = 1;
    report.nodes[0].format = format;
    report.nodes[0].structure = structure;
    report.nodes[0].integrity = integrity;
    report.nodes[0].size = format == artifact::FORMAT_RAW_FLASH_IMAGE ? fw::FLASH_SIZE : 0x5000;
    snprintf(report.nodes[0].identity, sizeof(report.nodes[0].identity), "%s", identity);
    return report;
}

uint16_t add_component(artifact::Report &report, const char *name, uint16_t type,
                       artifact::Format format = artifact::FORMAT_UNKNOWN_BINARY) {
    uint16_t index = report.node_count++;
    artifact::Node &root = report.nodes[report.root];
    artifact::Node &node = report.nodes[index];
    node.parent = report.root;
    node.depth = 1;
    node.format = format;
    node.integrity = artifact::INTEGRITY_VERIFIED;
    node.component_type = type;
    snprintf(node.name, sizeof(node.name), "%s", name);
    if (root.first_child == artifact::NO_NODE) {
        root.first_child = index;
    } else {
        uint16_t sibling = root.first_child;
        while (report.nodes[sibling].next_sibling != artifact::NO_NODE) sibling = report.nodes[sibling].next_sibling;
        report.nodes[sibling].next_sibling = index;
    }
    root.child_count++;
    return index;
}

recognition::Rule synthetic_marker_rule(recognition::Family family, const char *identity,
                                        const char *version = "", const char *variant = "") {
    recognition::Rule rule;
    rule.family = family;
    rule.level = recognition::E2_FIRMWARE_MARKER;
    rule.required_format = artifact::FORMAT_FWSC;
    rule.identity_match = recognition::MATCH_EXACT;
    snprintf(rule.identity, sizeof(rule.identity), "%s", identity);
    snprintf(rule.version, sizeof(rule.version), "%s", version);
    snprintf(rule.variant, sizeof(rule.variant), "%s", variant);
    return rule;
}

bool add_ok(recognition::Registry &registry, const recognition::Rule &rule) {
    char err[128] = {};
    bool ok = recognition::add_rule(&registry, rule, err, sizeof(err));
    if (!ok) fprintf(stderr, "recognition::add_rule: %s\n", err);
    return ok;
}

bool recognise_ok(const artifact::Report &artifact_report, const recognition::Registry &registry,
                  recognition::Report *report, const recognition::Hints &hints = {}) {
    char err[128] = {};
    bool ok = recognition::recognise(artifact_report, registry, hints, report, err, sizeof(err));
    if (!ok) fprintf(stderr, "recognition::recognise: %s\n", err);
    return ok;
}

bool has_warning(const recognition::Report &report, recognition::WarningCode code) {
    for (uint8_t i = 0; i < report.warning_count; i++) {
        if (report.warnings[i].code == code) return true;
    }
    return false;
}

bool has_conflict(const recognition::Report &report, recognition::ConflictKind kind) {
    for (uint8_t i = 0; i < report.conflict_count; i++) {
        if (report.conflicts[i].kind == kind) return true;
    }
    return false;
}

bool valid_fwsc_no_known_family() {
    artifact::Report artifact_report = make_root(artifact::FORMAT_FWSC, artifact::STRUCTURE_VALID,
                                                  artifact::INTEGRITY_VERIFIED, "UNLISTED_001");
    add_component(artifact_report, "flash.bin", 0, artifact::FORMAT_RAW_BINARY);
    recognition::Report report;
    CHECK(recognise_ok(artifact_report, recognition::production_registry(), &report));
    CHECK(report.status == recognition::STATUS_UNKNOWN);
    CHECK(!report.identity.known);
    CHECK(report.confidence == recognition::CONFIDENCE_STRUCTURAL);
    CHECK(has_warning(report, recognition::WARNING_UNRECOGNISED_VALID_PACKAGE));
    return true;
}

bool unknown_fwsc_identity() {
    artifact::Report artifact_report = make_root(artifact::FORMAT_FWSC, artifact::STRUCTURE_VALID,
                                                  artifact::INTEGRITY_VERIFIED, "MYSTERY_SYNTH_42");
    recognition::Report report;
    CHECK(recognise_ok(artifact_report, recognition::production_registry(), &report));
    CHECK(report.status == recognition::STATUS_UNKNOWN);
    CHECK(report.candidate_count == 0);
    return true;
}

bool weak_filename_hint_only() {
    artifact::Report artifact_report = make_root(artifact::FORMAT_FWSC, artifact::STRUCTURE_VALID,
                                                  artifact::INTEGRITY_VERIFIED, "UNKNOWN_001");
    recognition::Registry registry;
    recognition::Rule rule;
    rule.family = recognition::FAMILY_FELUCCA;
    rule.level = recognition::E0_WEAK_HINT;
    rule.filename_match = recognition::MATCH_CONTAINS;
    snprintf(rule.filename, sizeof(rule.filename), "felucca");
    CHECK(add_ok(registry, rule));
    recognition::Hints hints{"Felucca-v99-test.fwsc", nullptr, nullptr};
    recognition::Report report;
    CHECK(recognise_ok(artifact_report, registry, &report, hints));
    CHECK(report.candidate_count == 1);
    CHECK(report.status == recognition::STATUS_UNKNOWN);
    CHECK(!report.identity.known);
    return true;
}

bool strong_structure_without_family() {
    artifact::Report artifact_report = make_root(artifact::FORMAT_FWSC, artifact::STRUCTURE_VALID,
                                                  artifact::INTEGRITY_VERIFIED, "VALID_UNKNOWN");
    add_component(artifact_report, "flash.bin", 0, artifact::FORMAT_RAW_BINARY);
    add_component(artifact_report, "data.bin", 7);
    recognition::Report report;
    CHECK(recognise_ok(artifact_report, recognition::production_registry(), &report));
    CHECK(report.evidence_count >= 3);
    CHECK(report.status == recognition::STATUS_UNKNOWN);
    CHECK(report.confidence == recognition::CONFIDENCE_STRUCTURAL);
    return true;
}

bool recognised_family_verified_markers() {
    // TEST-ONLY synthetic identity and component markers; not a real signature.
    artifact::Report artifact_report = make_root(artifact::FORMAT_FWSC, artifact::STRUCTURE_VALID,
                                                  artifact::INTEGRITY_VERIFIED, "TEST_FELUCCA_7");
    add_component(artifact_report, "test-core.bin", 0x7001);
    recognition::Registry registry;
    recognition::Rule rule = synthetic_marker_rule(recognition::FAMILY_FELUCCA, "TEST_FELUCCA_7", "7.0", "test");
    rule.component_count = 1;
    rule.components[0].name_match = recognition::MATCH_EXACT;
    snprintf(rule.components[0].name, sizeof(rule.components[0].name), "test-core.bin");
    rule.components[0].require_type = true;
    rule.components[0].type = 0x7001;
    CHECK(add_ok(registry, rule));
    recognition::Report report;
    CHECK(recognise_ok(artifact_report, registry, &report));
    CHECK(report.status == recognition::STATUS_RECOGNISED_LIMITED);
    CHECK(report.identity.known);
    CHECK(report.identity.family == recognition::FAMILY_FELUCCA);
    CHECK(strcmp(report.identity.version, "7.0") == 0);
    CHECK(report.confidence == recognition::CONFIDENCE_LIMITED);
    return true;
}

bool ambiguous_family_markers() {
    artifact::Report artifact_report = make_root(artifact::FORMAT_FWSC, artifact::STRUCTURE_VALID,
                                                  artifact::INTEGRITY_VERIFIED, "TEST_SHARED_MARKER");
    recognition::Registry registry;
    CHECK(add_ok(registry, synthetic_marker_rule(recognition::FAMILY_JIANT, "TEST_SHARED_MARKER")));
    CHECK(add_ok(registry, synthetic_marker_rule(recognition::FAMILY_SKIFF, "TEST_SHARED_MARKER")));
    recognition::Report report;
    CHECK(recognise_ok(artifact_report, registry, &report));
    CHECK(report.status == recognition::STATUS_AMBIGUOUS);
    CHECK(!report.identity.known);
    CHECK(has_conflict(report, recognition::CONFLICT_FAMILY));
    return true;
}

bool conflicting_version_claims() {
    artifact::Report artifact_report = make_root(artifact::FORMAT_FWSC, artifact::STRUCTURE_VALID,
                                                  artifact::INTEGRITY_VERIFIED, "TEST_SLOOP_CONFLICT");
    recognition::Registry registry;
    CHECK(add_ok(registry, synthetic_marker_rule(recognition::FAMILY_SLOOP, "TEST_SLOOP_CONFLICT", "1.0", "test")));
    CHECK(add_ok(registry, synthetic_marker_rule(recognition::FAMILY_SLOOP, "TEST_SLOOP_CONFLICT", "2.0", "test")));
    recognition::Report report;
    CHECK(recognise_ok(artifact_report, registry, &report));
    CHECK(report.status == recognition::STATUS_AMBIGUOUS);
    CHECK(has_conflict(report, recognition::CONFLICT_VERSION));
    return true;
}

bool malformed_artifact() {
    artifact::Report artifact_report = make_root(artifact::FORMAT_FWSC, artifact::STRUCTURE_MALFORMED,
                                                  artifact::INTEGRITY_NOT_AVAILABLE, "TEST_DAMAGED");
    recognition::Report report;
    CHECK(recognise_ok(artifact_report, recognition::production_registry(), &report));
    CHECK(report.status == recognition::STATUS_MALFORMED);
    CHECK(!report.identity.known);
    return true;
}

bool crc_corrupted_artifact() {
    artifact::Report artifact_report = make_root(artifact::FORMAT_FWSC, artifact::STRUCTURE_MALFORMED,
                                                  artifact::INTEGRITY_FAILED, "TEST_CORRUPT");
    recognition::Report report;
    CHECK(recognise_ok(artifact_report, recognition::production_registry(), &report));
    CHECK(report.status == recognition::STATUS_CORRUPTED);
    CHECK(!report.identity.known);
    return true;
}

bool raw_one_mib_image() {
    artifact::Report artifact_report = make_root(artifact::FORMAT_RAW_FLASH_IMAGE,
                                                  artifact::STRUCTURE_NOT_APPLICABLE,
                                                  artifact::INTEGRITY_NOT_AVAILABLE);
    recognition::Report report;
    CHECK(recognise_ok(artifact_report, recognition::production_registry(), &report));
    CHECK(report.status == recognition::STATUS_UNKNOWN);
    CHECK(report.role_count == 1);
    CHECK(report.roles[0].role == recognition::ROLE_FULL_FLASH_IMAGE);
    CHECK(report.roles[0].ambiguous);
    CHECK(has_warning(report, recognition::WARNING_RAW_IMAGE_NOT_BACKUP));
    return true;
}

bool smaller_raw_binary() {
    artifact::Report artifact_report = make_root(artifact::FORMAT_RAW_BINARY,
                                                  artifact::STRUCTURE_NOT_APPLICABLE,
                                                  artifact::INTEGRITY_NOT_AVAILABLE);
    recognition::Report report;
    CHECK(recognise_ok(artifact_report, recognition::production_registry(), &report));
    CHECK(report.status == recognition::STATUS_UNKNOWN);
    CHECK(report.role_count == 0);
    CHECK(!report.identity.known);
    return true;
}

bool ota_component_role_ambiguity() {
    artifact::Report artifact_report = make_root(artifact::FORMAT_FWSC, artifact::STRUCTURE_VALID,
                                                  artifact::INTEGRITY_VERIFIED, "TEST_OTA_UNKNOWN");
    uint16_t ota = add_component(artifact_report, "ota.bin", 100);
    recognition::Report report;
    CHECK(recognise_ok(artifact_report, recognition::production_registry(), &report));
    CHECK(report.role_count == 2);
    CHECK(report.roles[1].node == ota);
    CHECK(report.roles[1].role == recognition::ROLE_UNKNOWN_COMPONENT);
    CHECK(report.roles[1].ambiguous);
    CHECK(has_warning(report, recognition::WARNING_OTA_ROLE_UNVERIFIED));
    return true;
}

bool registry_capacity_limits() {
    recognition::Registry registry;
    for (uint8_t i = 0; i < recognition::MAX_REGISTRY_ENTRIES; i++) {
        recognition::Rule rule;
        rule.family = recognition::FAMILY_OTHER_DERIVATIVE;
        rule.level = recognition::E0_WEAK_HINT;
        rule.filename_match = recognition::MATCH_CONTAINS;
        snprintf(rule.filename, sizeof(rule.filename), "test-%u", (unsigned)i);
        CHECK(add_ok(registry, rule));
    }
    recognition::Rule extra;
    extra.family = recognition::FAMILY_OTHER_DERIVATIVE;
    extra.level = recognition::E0_WEAK_HINT;
    extra.filename_match = recognition::MATCH_CONTAINS;
    snprintf(extra.filename, sizeof(extra.filename), "overflow");
    char err[96] = {};
    CHECK(!recognition::add_rule(&registry, extra, err, sizeof(err)));
    CHECK(strstr(err, "capacity") != nullptr);
    return true;
}

bool evidence_capacity_limits() {
    artifact::Report artifact_report = make_root(artifact::FORMAT_FWSC, artifact::STRUCTURE_VALID,
                                                  artifact::INTEGRITY_VERIFIED, "TEST_EVIDENCE_CAP");
    add_component(artifact_report, "marker.bin", 0x4444);
    recognition::Registry registry;
    for (uint8_t i = 0; i < 6; i++) {
        recognition::Rule rule = synthetic_marker_rule(recognition::FAMILY_OTHER_DERIVATIVE,
                                                        "TEST_EVIDENCE_CAP", "1", "same");
        rule.filename_match = recognition::MATCH_CONTAINS;
        snprintf(rule.filename, sizeof(rule.filename), "evidence");
        rule.catalog_label_match = recognition::MATCH_CONTAINS;
        snprintf(rule.catalog_label, sizeof(rule.catalog_label), "evidence");
        rule.user_description_match = recognition::MATCH_CONTAINS;
        snprintf(rule.user_description, sizeof(rule.user_description), "evidence");
        rule.component_count = 1;
        rule.components[0].name_match = recognition::MATCH_EXACT;
        snprintf(rule.components[0].name, sizeof(rule.components[0].name), "marker.bin");
        CHECK(add_ok(registry, rule));
    }
    recognition::Hints hints{"evidence.fwsc", "evidence", "evidence"};
    recognition::Report report;
    CHECK(recognise_ok(artifact_report, registry, &report, hints));
    CHECK(report.evidence_count == recognition::MAX_EVIDENCE);
    CHECK(has_warning(report, recognition::WARNING_EVIDENCE_LIMIT));
    return true;
}

bool no_installation_authority() {
    artifact::Report artifact_report = make_root(artifact::FORMAT_FWSC, artifact::STRUCTURE_VALID,
                                                  artifact::INTEGRITY_VERIFIED, "TEST_AUTHORITY");
    recognition::Registry registry;
    recognition::Rule rule = synthetic_marker_rule(recognition::FAMILY_BAUD_GIRL_FM1_VA,
                                                    "TEST_AUTHORITY", "test", "test");
    rule.role = recognition::ROLE_APPLICATION_IMAGE;
    CHECK(add_ok(registry, rule));
    recognition::Report report;
    CHECK(recognise_ok(artifact_report, registry, &report));
    CHECK(report.status == recognition::STATUS_RECOGNISED_LIMITED);
    CHECK(report.roles[report.role_count - 1].role == recognition::ROLE_APPLICATION_IMAGE);
    // Recognition can describe this claim, but the public type has no install,
    // eligibility or flash-destination member (enforced by static_assert above).
    return true;
}

void run(const char *name, bool (*test)()) {
    if (test()) {
        passed++;
        printf("PASS %s\n", name);
    } else {
        failed++;
        printf("FAIL %s\n", name);
    }
}

}  // namespace

int main() {
    run("valid FWSC with no known family", valid_fwsc_no_known_family);
    run("unknown FWSC identity", unknown_fwsc_identity);
    run("weak filename hint only", weak_filename_hint_only);
    run("strong structural evidence without family", strong_structure_without_family);
    run("recognised family with verified markers", recognised_family_verified_markers);
    run("ambiguous family markers", ambiguous_family_markers);
    run("conflicting version claims", conflicting_version_claims);
    run("malformed artifact", malformed_artifact);
    run("CRC-corrupted artifact", crc_corrupted_artifact);
    run("raw 1 MiB image", raw_one_mib_image);
    run("smaller raw binary", smaller_raw_binary);
    run("OTA component role ambiguity", ota_component_role_ambiguity);
    run("registry capacity limits", registry_capacity_limits);
    run("evidence capacity limits", evidence_capacity_limits);
    run("no installation authority", no_installation_authority);
    printf("%d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}