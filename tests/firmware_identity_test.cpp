#include "firmware_identity.h"
#include "uboot_host.h"

#include <stdio.h>
#include <string.h>

namespace {
int passed;
int failed;
#define CHECK(value) do { if (!(value)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #value); return false; } } while (0)

firmware_identity::Observation observed(const char *identity, uint8_t hash_seed = 0,
                                        bool with_hash = false) {
    firmware_identity::Observation value;
    value.identity_valid = identity != nullptr;
    if (identity) snprintf(value.raw_identity, sizeof value.raw_identity, "%s", identity);
    value.build_hash_valid = with_hash;
    if (with_hash) for (size_t i = 0; i < sizeof value.build_hash; ++i)
        value.build_hash[i] = static_cast<uint8_t>(hash_seed + i);
    return value;
}

firmware_identity::LearnedRecord learned(const char *identity, const char *name,
                                         const char *version = nullptr,
                                         uint8_t hash_seed = 0, bool with_hash = false) {
    firmware_identity::LearnedRecord value;
    snprintf(value.raw_identity, sizeof value.raw_identity, "%s", identity);
    snprintf(value.name, sizeof value.name, "%s", name);
    value.version_known = version != nullptr;
    if (version) snprintf(value.version, sizeof value.version, "%s", version);
    value.build_hash_valid = with_hash;
    if (with_hash) for (size_t i = 0; i < sizeof value.build_hash; ++i)
        value.build_hash[i] = static_cast<uint8_t>(hash_seed + i);
    return value;
}

bool exact_verified_and_generic_learned_identities() {
    firmware_identity::Description description;
    CHECK(firmware_identity::resolve(observed("FM-1_9673539"), nullptr, 0,
                                     &description) == firmware_identity::STATUS_RECOGNISED);
    CHECK(strcmp(description.identity.name, "JamesOS") == 0);
    CHECK(!description.identity.version_known);

    const auto future = learned("FM-1_777777", "Future Waves", "3.4.1", 7, true);
    CHECK(firmware_identity::resolve(observed("FM-1_777777", 7, true), &future, 1,
                                     &description) == firmware_identity::STATUS_RECOGNISED);
    CHECK(strcmp(description.identity.name, "Future Waves") == 0);
    CHECK(strcmp(description.identity.version, "3.4.1") == 0);
    CHECK(strstr(description.source, "build hash") != nullptr);
    return true;
}

bool identity_only_unknown_and_ambiguity_are_safe() {
    firmware_identity::Description description;
    CHECK(firmware_identity::resolve(observed("FM-1_123"), nullptr, 0,
                                     &description) == firmware_identity::STATUS_UNKNOWN);
    CHECK(!description.identity.known);
    auto records = learned("FM-1_123", "One");
    firmware_identity::LearnedRecord conflicting[2] = {
        records, learned("FM-1_123", "Two", "2.0")};
    CHECK(firmware_identity::resolve(observed("FM-1_123"), conflicting, 2,
                                     &description) == firmware_identity::STATUS_AMBIGUOUS);
    CHECK(!description.identity.known);
    CHECK(strstr(description.limitation, "more than one") != nullptr);
    firmware_identity::LearnedRecord reused[2] = {
        learned("FM-1_9673539", "JamesOS"),
        learned("FM-1_9673539", "Future Reuser", "1.0")};
    CHECK(firmware_identity::resolve(observed("FM-1_9673539"), reused, 2,
                                     &description) == firmware_identity::STATUS_AMBIGUOUS);
    CHECK(!description.identity.known);
    return true;
}

bool build_hash_disambiguates_reused_identity() {
    firmware_identity::LearnedRecord records[2] = {
        learned("FM-1_015", "Transit", "0.1.4", 10, true),
        learned("FM-1_015", "Different Firmware", "1.0", 40, true),
    };
    firmware_identity::Description description;
    CHECK(firmware_identity::resolve(observed("FM-1_015", 10, true), records, 2,
                                     &description) == firmware_identity::STATUS_RECOGNISED);
    CHECK(strcmp(description.identity.name, "Transit") == 0);
    CHECK(firmware_identity::resolve(observed("FM-1_015"), records, 2,
                                     &description) == firmware_identity::STATUS_AMBIGUOUS);
    return true;
}

bool rescue_and_failed_query_fallbacks() {
    auto rescue = observed("ota-FM-1_900");
    rescue.rescue_bootloader_verified = true;
    firmware_identity::Description description;
    CHECK(firmware_identity::resolve(rescue, nullptr, 0, &description) ==
          firmware_identity::STATUS_RECOGNISED);
    CHECK(strcmp(description.identity.name, "FM1-Bootloader") == 0);
    CHECK(firmware_identity::resolve({}, nullptr, 0, &description) ==
          firmware_identity::STATUS_UNKNOWN);
    CHECK(!description.identity.known);
    return true;
}

bool incoming_package_identity_is_not_installed_identity() {
    firmware_identity::Description description;
    CHECK(firmware_identity::resolve(observed("FM-1_901"), nullptr, 0,
                                     &description) == firmware_identity::STATUS_UNKNOWN);
    CHECK(!description.identity.known);
    return true;
}

bool learned_record_requires_observed_installed_identity() {
    backup_metadata::Identity identity;
    identity.known = true;
    snprintf(identity.name, sizeof identity.name, "Unlisted Community Firmware");
    firmware_identity::LearnedRecord record;
    CHECK(!firmware_identity::make_record({}, identity, &record));
    CHECK(firmware_identity::make_record(observed("FM-1_424242"), identity, &record));
    CHECK(strcmp(record.name, "Unlisted Community Firmware") == 0);
    return true;
}

bool session_evidence_retains_identity_without_capability_and_clears_stale_state() {
    CHECK(host::MIDI_IDENTITY_ATTEMPTS == 2);
    firmware_identity::SessionEvidence session;
    CHECK(!session.observation().identity_valid);

    const auto bigorna = observed("FM-1_8125");
    CHECK(!bigorna.build_hash_valid);
    session.retain(bigorna);
    CHECK(session.observation().identity_valid);
    CHECK(strcmp(session.observation().raw_identity, "FM-1_8125") == 0);
    CHECK(!session.observation().build_hash_valid);

    const auto retained = session.observation();
    const auto record = learned("FM-1_8125", "Bigorna", "2026.12.03");
    firmware_identity::Description description;
    CHECK(firmware_identity::resolve(retained, &record, 1, &description) ==
          firmware_identity::STATUS_RECOGNISED);
    CHECK(strcmp(description.identity.name, "Bigorna") == 0);
    CHECK(strcmp(description.identity.version, "2026.12.03") == 0);

    session.clear();
    CHECK(!session.observation().identity_valid);
    CHECK(session.observation().raw_identity[0] == 0);
    CHECK(firmware_identity::resolve(session.observation(), &record, 1, &description) ==
          firmware_identity::STATUS_UNKNOWN);
    CHECK(!description.identity.known);
    return true;
}

void run(const char *name, bool (*test)()) {
    if (test()) { ++passed; printf("PASS %s\n", name); }
    else ++failed;
}
}  // namespace

int main() {
    run("verified and future learned identities", exact_verified_and_generic_learned_identities);
    run("unknown and ambiguous identities fail safely", identity_only_unknown_and_ambiguity_are_safe);
    run("build hash disambiguates reused identity", build_hash_disambiguates_reused_identity);
    run("rescue and failed query fallbacks", rescue_and_failed_query_fallbacks);
    run("incoming package identity remains separate", incoming_package_identity_is_not_installed_identity);
    run("learning requires installed evidence", learned_record_requires_observed_installed_identity);
    run("session evidence survives capability absence and clears stale state",
        session_evidence_retains_identity_without_capability_and_clears_stale_state);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}