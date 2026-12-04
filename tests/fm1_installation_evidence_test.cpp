#include "fm1_installation_evidence.h"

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
struct has_execute : std::false_type {};
template <typename T>
struct has_execute<T, std::void_t<decltype(&T::execute)>> : std::true_type {};

template <typename T, typename = void>
struct has_install : std::false_type {};
template <typename T>
struct has_install<T, std::void_t<decltype(&T::install)>> : std::true_type {};

template <typename T, typename = void>
struct has_write : std::false_type {};
template <typename T>
struct has_write<T, std::void_t<decltype(&T::write)>> : std::true_type {};

static_assert(!has_execute<fm1_installation_evidence::Assessment>::value,
              "evidence assessments must not execute operations");
static_assert(!has_install<fm1_installation_evidence::Assessment>::value,
              "evidence assessments must not install firmware");
static_assert(!has_write<fm1_installation_evidence::Assessment>::value,
              "evidence assessments must not write firmware");

using fm1_installation_evidence::Assessment;
using fm1_installation_evidence::Observations;

bool is_unready(const Assessment &assessment) {
    return assessment.readiness == fm1_installation_evidence::READINESS_NOT_READY &&
           assessment.installation_authority == inspection::INSTALLATION_AUTHORITY_NONE;
}

bool registered_profiles_remain_unready() {
    const char *profiles[] = {
        "sloop.felucca.2.8.5",
        "transitfm1.0.1.4",
        "felucca.1.8.2",
    };
    for (const char *profile : profiles) {
        Assessment assessment = fm1_installation_evidence::assess(profile, {true, true});
        CHECK(assessment.profile_registered);
        CHECK(assessment.profile_id && strcmp(assessment.profile_id, profile) == 0);
        CHECK(is_unready(assessment));
    }
    return true;
}

bool unknown_profile_fails_closed() {
    Assessment assessment = fm1_installation_evidence::assess("unknown.profile", {true, true});
    CHECK(!assessment.profile_registered);
    CHECK(assessment.profile_id == nullptr);
    CHECK(is_unready(assessment));
    CHECK(assessment.categories[fm1_installation_evidence::CATEGORY_EXACT_ARTIFACT_IDENTITY] ==
          fm1_installation_evidence::STATUS_UNKNOWN);
    CHECK(assessment.categories[fm1_installation_evidence::CATEGORY_COMPONENT_INTEGRITY] ==
          fm1_installation_evidence::STATUS_UNKNOWN);
    CHECK(assessment.categories[fm1_installation_evidence::CATEGORY_PACKAGE_BUILDING] ==
          fm1_installation_evidence::STATUS_UNKNOWN);
    return true;
}

bool descriptive_evidence_is_not_authority() {
    Assessment baseline = fm1_installation_evidence::assess("felucca.1.8.2");
    Assessment exact = fm1_installation_evidence::assess("felucca.1.8.2", {true, false});
    Assessment crc = fm1_installation_evidence::assess("felucca.1.8.2", {false, true});
    Assessment both = fm1_installation_evidence::assess("felucca.1.8.2", {true, true});

    CHECK(baseline.categories[fm1_installation_evidence::CATEGORY_EXACT_ARTIFACT_IDENTITY] ==
          fm1_installation_evidence::STATUS_UNKNOWN);
    CHECK(exact.categories[fm1_installation_evidence::CATEGORY_EXACT_ARTIFACT_IDENTITY] ==
          fm1_installation_evidence::STATUS_DESCRIPTIVE_EVIDENCE);
    CHECK(crc.categories[fm1_installation_evidence::CATEGORY_COMPONENT_INTEGRITY] ==
          fm1_installation_evidence::STATUS_DESCRIPTIVE_EVIDENCE);
    CHECK(both.categories[fm1_installation_evidence::CATEGORY_PACKAGE_BUILDING] ==
          fm1_installation_evidence::STATUS_AVAILABLE_NOT_AUTHORITY);
    CHECK(is_unready(baseline));
    CHECK(is_unready(exact));
    CHECK(is_unready(crc));
    CHECK(is_unready(both));
    return true;
}

bool installation_critical_gaps_block() {
    Assessment assessment = fm1_installation_evidence::assess("sloop.felucca.2.8.5", {true, true});
    const fm1_installation_evidence::Category blockers[] = {
        fm1_installation_evidence::CATEGORY_HARDWARE_COMPATIBILITY,
        fm1_installation_evidence::CATEGORY_PHYSICAL_FLASH_LAYOUT,
        fm1_installation_evidence::CATEGORY_PROTECTED_STATE,
        fm1_installation_evidence::CATEGORY_BACKUP_AND_RESTORE,
        fm1_installation_evidence::CATEGORY_RECOVERY_AND_POWER_LOSS,
        fm1_installation_evidence::CATEGORY_TRUSTED_RECIPE,
        fm1_installation_evidence::CATEGORY_EXECUTION_BACKEND,
    };
    for (fm1_installation_evidence::Category category : blockers) {
        CHECK(assessment.categories[category] == fm1_installation_evidence::STATUS_MISSING_BLOCKER);
    }
    CHECK(is_unready(assessment));
    return true;
}

bool repeated_queries_are_deterministic() {
    Observations observations{true, true};
    Assessment first = fm1_installation_evidence::assess("transitfm1.0.1.4", observations);
    Assessment second = fm1_installation_evidence::assess("transitfm1.0.1.4", observations);
    CHECK(first.profile_id == second.profile_id);
    CHECK(first.profile_registered == second.profile_registered);
    CHECK(first.readiness == second.readiness);
    CHECK(first.installation_authority == second.installation_authority);
    CHECK(memcmp(first.categories, second.categories, sizeof(first.categories)) == 0);
    return true;
}

bool status_text_is_bounded_and_explicit() {
    CHECK(strcmp(fm1_installation_evidence::readiness_name(
                     fm1_installation_evidence::READINESS_NOT_READY),
                 "NOT READY") == 0);
    for (uint8_t i = 0; i < fm1_installation_evidence::CATEGORY_COUNT; i++) {
        CHECK(fm1_installation_evidence::category_name(
                  static_cast<fm1_installation_evidence::Category>(i))[0] != 0);
    }
    CHECK(strcmp(fm1_installation_evidence::status_name(
                     fm1_installation_evidence::STATUS_AVAILABLE_NOT_AUTHORITY),
                 "AVAILABLE, NOT AUTHORITY") == 0);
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
    run("registered profiles remain installation-unready", registered_profiles_remain_unready);
    run("unknown profile fails closed", unknown_profile_fails_closed);
    run("recognition CRCs and building are not authority", descriptive_evidence_is_not_authority);
    run("installation-critical evidence gaps block", installation_critical_gaps_block);
    run("repeated queries are deterministic", repeated_queries_are_deterministic);
    run("status text is bounded and explicit", status_text_is_bounded_and_explicit);
    printf("%d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}