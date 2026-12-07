#include "fm1pkg_profile_registry.h"

#include <string.h>

namespace fm1pkg {
namespace portable {
namespace {

template <typename T, size_t N>
constexpr ArrayView<T> view(const T (&items)[N]) {
    return {items, N};
}

#ifndef FM1_CARDPUTER_PRODUCTION
static constexpr uint32_t JEDEC_IDS[] = {0x856014, 0xB36014};
static constexpr PayloadRule PAYLOAD_RULES[] = {
    {"device-head-reference", "comparison_data", 0, 0, 0x4000, false},
    {"application-ciphertext", "candidate_write_payload", 0, 0x4000, 0x8F000, true},
};
static constexpr Operation OPERATIONS[] = {
    {"compare-device-head", "compare_equal", "device-head-reference", 0, 0,
     0, 0x4000, nullptr, nullptr},
    {"candidate-application-write", "write", "application-ciphertext", 0, 0x8F000,
     0x4000, 0x8F000, nullptr, nullptr},
    {"verify-application-readback", "verify_readback", nullptr, 0, 0, 0, 0,
     "candidate-application-write", "byte_compare_and_sha256"},
};
#endif

static constexpr ComponentExpectation SLOOP_COMPONENTS[] = {
    {"flash.bin", 0, 0, 0x400, 0x93000, 0xDA10, true},
    {"ota.bin", 100, 1, 0x93400, 6920, 0x9F7A, false},
};
#ifndef FM1_CARDPUTER_PRODUCTION
static constexpr Region SLOOP_REGIONS[] = {
    {"boot-and-device-head", 0x00000, 0x04000, "protected"},
    {"candidate-application", 0x04000, 0x8F000, "candidate_write"},
    {"persistent-upper-flash-before-ota", 0x93000, 0x4D000, "preserve"},
    {"ota-staging-pending-policy", 0xE0000, 0x05000, "preserve_pending_resolution"},
    {"persistent-upper-flash-after-ota", 0xE5000, 0x1B000, "preserve"},
};
static constexpr Requirement SLOOP_REQUIREMENTS[] = {
    {"ota_staging_cleanup_policy", "physical_before_after_flash_captures"},
    {"same_device_restore_validation", "independently_prevalidated_restore"},
    {"both_flash_variants_physical_validation", "0x856014_and_0xB36014_captures"},
};
static constexpr Field SLOOP_FIELDS[] = {
    {"backup.integrity_required", "true"},
    {"backup.required", "true"},
    {"backup.same_device_binding_required", "true"},
    {"backup.scope", "full_device"},
    {"backup.versioned_manifest_required", "true"},
    {"post_install.0.id", "reported-device-identity"},
    {"post_install.0.required_value", "FM-1_900"},
    {"post_install.0.type", "device_identity_equals"},
    {"post_install.1.id", "full-flash-reconciliation"},
    {"post_install.1.type", "protected_and_preserved_regions_unchanged"},
    {"post_install.count", "2"},
    {"precondition.0.id", "device-head-equality"},
    {"precondition.0.operation", "compare-device-head"},
    {"precondition.0.required", "true"},
    {"precondition.count", "1"},
    {"recovery.prevalidated_restore_required", "true"},
    {"recovery.required", "true"},
    {"recovery.same_device_required", "true"},
    {"verification.readback.required", "true"},
    {"verification.readback.scope", "every_written_byte"},
    {"verification.unchanged_regions.required", "true"},
};
#endif

static constexpr ComponentExpectation TRANSIT_COMPONENTS[] = {
    {"flash.bin", 0, 0, 0x400, 0x93000, 0x3F1E, true},
    {"ota.bin", 100, 1, 0x93400, 7466, 0xAEDF, true},
};
#ifndef FM1_CARDPUTER_PRODUCTION
static constexpr Region TRANSIT_REGIONS[] = {
    {"boot-and-device-head", 0x00000, 0x04000, "protected"},
    {"candidate-application-with-rescue-stub", 0x04000, 0x8F000, "candidate_write"},
    {"persistent-upper-flash-before-staging", 0x93000, 0x4D000, "preserve"},
    {"persistent-transit-rescue-loader", 0xE0000, 0x05000, "preserve"},
    {"persistent-upper-flash-after-staging", 0xE5000, 0x1B000, "preserve"},
};
static constexpr Requirement TRANSIT_REQUIREMENTS[] = {
    {"transit_commit_order_not_simulated", "physical_power_cut_validation"},
    {"persistent_rescue_loader_reconciliation", "physical_before_after_flash_captures"},
    {"same_device_restore_validation", "independently_prevalidated_restore"},
    {"both_flash_variants_physical_validation", "0x856014_and_0xB36014_captures"},
};
static constexpr Field TRANSIT_FIELDS[] = {
    {"backup.integrity_required", "true"},
    {"backup.required", "true"},
    {"backup.same_device_binding_required", "true"},
    {"backup.scope", "full_device"},
    {"backup.versioned_manifest_required", "true"},
    {"installation.application_region_boot_stub", "choralroot_derived_comparison_only_head_and_preserved_candidate_ciphertext"},
    {"installation.commit_marker", "observed_around_0x91FE0_not_modelled_as_direct_write"},
    {"installation.direct_rom_equivalence", "not_equivalent_to_transit_interruption_safe_ota"},
    {"installation.ota_write_ordering", "special_ordering_not_reproduced_by_direct_rom_candidate"},
    {"installation.persistent_recovery_loader", "existing_device_state_at_0xE0000_preserved_not_packaged_or_written"},
    {"recognition.outer_identity_limit", "FM-1_015_is_shared_and_not_stock_v15_proof"},
    {"post_install.0.id", "reported-device-identity"},
    {"post_install.0.required_value", "FM-1_015"},
    {"post_install.0.type", "device_identity_equals"},
    {"post_install.1.id", "full-flash-reconciliation"},
    {"post_install.1.type", "protected_and_preserved_regions_unchanged"},
    {"post_install.count", "2"},
    {"precondition.0.id", "device-head-equality"},
    {"precondition.0.operation", "compare-device-head"},
    {"precondition.0.required", "true"},
    {"precondition.count", "1"},
    {"recovery.prevalidated_restore_required", "true"},
    {"recovery.required", "true"},
    {"recovery.same_device_required", "true"},
    {"source.provenance.url", "https://github.com/Quixotic7/TransitFM1/releases/download/v0.1.4/transit-0.1.4.fwsc"},
    {"verification.readback.required", "true"},
    {"verification.readback.scope", "every_written_byte"},
    {"verification.unchanged_regions.required", "true"},
};
#endif

static constexpr ComponentExpectation FELUCCA_COMPONENTS[] = {
    {"flash.bin", 0, 0, 0x400, 0x93000, 0xCB11, true},
    {"ota.bin", 100, 1, 0x93400, 7130, 0x1AE0, true},
};
#ifndef FM1_CARDPUTER_PRODUCTION
static constexpr Region FELUCCA_REGIONS[] = {
    {"boot-and-device-head", 0x00000, 0x04000, "protected"},
    {"candidate-application", 0x04000, 0x8F000, "candidate_write"},
    {"persistent-upper-flash-including-user-data-and-ota-staging", 0x93000, 0x6D000, "preserve"},
};
static constexpr Requirement FELUCCA_REQUIREMENTS[] = {
    {"direct_rom_equivalence_to_felucca_loader", "physical_validation_of_loader_cleanup_retry_and_resume_semantics"},
    {"same_device_restore_validation", "independently_prevalidated_restore"},
    {"both_flash_variants_physical_validation", "0x856014_and_0xB36014_captures"},
};
static constexpr Field FELUCCA_FIELDS[] = {
    {"backup.integrity_required", "true"},
    {"backup.required", "true"},
    {"backup.same_device_binding_required", "true"},
    {"backup.scope", "full_device"},
    {"backup.versioned_manifest_required", "true"},
    {"installation.application_cipher", "unchanged_sfc_ciphertext_key_0x980F"},
    {"installation.application_range", "0x4000_through_0x92FFF"},
    {"installation.direct_rom_equivalence", "not_equivalent_to_felucca_two_stage_update_loader"},
    {"installation.loader_cleanup", "update_record_cleanup_not_reproduced"},
    {"installation.loader_retry_and_resume", "sector_retry_readback_and_power_loss_resume_not_reproduced"},
    {"installation.ota_staging", "real_updater_stages_loader_at_0xE0000_and_record_at_0xE4F00"},
    {"post_install.0.id", "reported-device-identity"},
    {"post_install.0.required_value", "FM-1_918"},
    {"post_install.0.type", "device_identity_equals"},
    {"post_install.1.id", "full-flash-reconciliation"},
    {"post_install.1.type", "protected_and_preserved_regions_unchanged"},
    {"post_install.count", "2"},
    {"precondition.0.id", "device-head-equality"},
    {"precondition.0.operation", "compare-device-head"},
    {"precondition.0.required", "true"},
    {"precondition.count", "1"},
    {"recovery.prevalidated_restore_required", "true"},
    {"recovery.required", "true"},
    {"recovery.same_device_required", "true"},
    {"source.provenance.url", "https://github.com/hugelton/Felucca/releases/download/v1.8.2/felucca-1.8.2.fwsc"},
    {"verification.readback.required", "true"},
    {"verification.readback.scope", "every_written_byte"},
    {"verification.unchanged_regions.required", "true"},
};
#endif

#ifdef FM1_CARDPUTER_PRODUCTION
#define FM1PKG_HOST_VIEW(items) {}
#define FM1PKG_HOST_TEXT(text) nullptr
#define FM1PKG_HOST_U32(value) 0
#define FM1PKG_HOST_U16(value) 0
#define FM1PKG_HOST_BOOL(value) false
#else
#define FM1PKG_HOST_VIEW(items) view(items)
#define FM1PKG_HOST_TEXT(text) text
#define FM1PKG_HOST_U32(value) value
#define FM1PKG_HOST_U16(value) value
#define FM1PKG_HOST_BOOL(value) value
#endif

static constexpr Profile PROFILES[] = {
    {1, 1, "SLOOP_FELUCCA", "2.8.5",
     {"sloop.felucca.2.8.5", 1,
      "b0446effb840740a3aa5c386ce004e79334e4f833d48d82a9eb5edbfde92ae67",
      {{0xb0, 0x44, 0x6e, 0xff, 0xb8, 0x40, 0x74, 0x0a,
        0x3a, 0xa5, 0xc3, 0x86, 0xce, 0x00, 0x4e, 0x79,
        0x33, 0x4e, 0x4f, 0x83, 0x3d, 0x48, 0xd8, 0x2a,
        0x9e, 0xb5, 0xed, 0xbf, 0xde, 0x92, 0xae, 0x67}},
      610076, "FM-1_900", 610056, 20, view(SLOOP_COMPONENTS)},
     FM1PKG_HOST_TEXT("split_unchanged_flash_head_and_application_ciphertext"),
     FM1PKG_HOST_TEXT("M-VAVE_FM-1"), FM1PKG_HOST_U32(0x100000),
     FM1PKG_HOST_U16(0x980F), FM1PKG_HOST_VIEW(JEDEC_IDS),
     FM1PKG_HOST_VIEW(PAYLOAD_RULES), FM1PKG_HOST_VIEW(OPERATIONS),
     FM1PKG_HOST_VIEW(SLOOP_REGIONS), FM1PKG_HOST_VIEW(SLOOP_REQUIREMENTS),
     FM1PKG_HOST_VIEW(SLOOP_FIELDS), FM1PKG_HOST_TEXT("sloop-2.8.5.fwsc"),
     FM1PKG_HOST_TEXT("isod89/sloop-fm1"), FM1PKG_HOST_TEXT("v2.8.5"),
     FM1PKG_HOST_TEXT("exact_bytes_reviewed_unsigned_source"),
     FM1PKG_HOST_TEXT("FM-1_900"), nullptr, nullptr, nullptr, FM1PKG_HOST_BOOL(true)},
    {1, 1, "TRANSITFM1", "0.1.4",
     {"transitfm1.0.1.4", 1,
      "3ba8541031b2973c6aec07dc91ff4d9499ae8c51658c6093c5e334e77979f668",
      {{0x3b, 0xa8, 0x54, 0x10, 0x31, 0xb2, 0x97, 0x3c,
        0x6a, 0xec, 0x07, 0xdc, 0x91, 0xff, 0x4d, 0x94,
        0x99, 0xae, 0x8c, 0x51, 0x65, 0x8c, 0x60, 0x93,
        0xc5, 0xe3, 0x34, 0xe7, 0x79, 0x79, 0xf6, 0x68}},
      610622, "FM-1_015", 610602, 20, view(TRANSIT_COMPONENTS)},
     FM1PKG_HOST_TEXT("split_unchanged_flash_head_and_application_ciphertext"),
     FM1PKG_HOST_TEXT("M-VAVE_FM-1"), FM1PKG_HOST_U32(0x100000),
     FM1PKG_HOST_U16(0x980F), FM1PKG_HOST_VIEW(JEDEC_IDS),
     FM1PKG_HOST_VIEW(PAYLOAD_RULES), FM1PKG_HOST_VIEW(OPERATIONS),
     FM1PKG_HOST_VIEW(TRANSIT_REGIONS), FM1PKG_HOST_VIEW(TRANSIT_REQUIREMENTS),
     FM1PKG_HOST_VIEW(TRANSIT_FIELDS), FM1PKG_HOST_TEXT("transit-0.1.4.fwsc"),
     FM1PKG_HOST_TEXT("Quixotic7/TransitFM1"), FM1PKG_HOST_TEXT("v0.1.4"),
     FM1PKG_HOST_TEXT("exact_hash_and_source_layout_reviewed"),
     FM1PKG_HOST_TEXT("FM-1_015"),
     FM1PKG_HOST_TEXT("persistent_rescue_loader_boot_stub_and_commit_marker"),
     FM1PKG_HOST_TEXT("validated_but_incoming_loader_not_used_by_transit_updater"),
     FM1PKG_HOST_TEXT("does_not_model_commit_sector_order_or_power_loss_recovery"),
     FM1PKG_HOST_BOOL(true)},
    {1, 1, "FELUCCA", "1.8.2",
     {"felucca.1.8.2", 1,
      "770ea7c756088d08ac59a193f1ae78126476c3c8251a86938c837ead5ab0048a",
      {{0x77, 0x0e, 0xa7, 0xc7, 0x56, 0x08, 0x8d, 0x08,
        0xac, 0x59, 0xa1, 0x93, 0xf1, 0xae, 0x78, 0x12,
        0x64, 0x76, 0xc3, 0xc8, 0x25, 0x1a, 0x86, 0x93,
        0x8c, 0x83, 0x7e, 0xad, 0x5a, 0xb0, 0x04, 0x8a}},
      610286, "FM-1_918", 610266, 20, view(FELUCCA_COMPONENTS)},
     FM1PKG_HOST_TEXT("split_unchanged_flash_head_and_application_ciphertext"),
     FM1PKG_HOST_TEXT("M-VAVE_FM-1"), FM1PKG_HOST_U32(0x100000),
     FM1PKG_HOST_U16(0x980F), FM1PKG_HOST_VIEW(JEDEC_IDS),
     FM1PKG_HOST_VIEW(PAYLOAD_RULES), FM1PKG_HOST_VIEW(OPERATIONS),
     FM1PKG_HOST_VIEW(FELUCCA_REGIONS), FM1PKG_HOST_VIEW(FELUCCA_REQUIREMENTS),
     FM1PKG_HOST_VIEW(FELUCCA_FIELDS), FM1PKG_HOST_TEXT("felucca-1.8.2.fwsc"),
     FM1PKG_HOST_TEXT("hugelton/Felucca"), FM1PKG_HOST_TEXT("v1.8.2"),
     FM1PKG_HOST_TEXT("exact_hash_release_and_pinned_source_layout_reviewed"),
     FM1PKG_HOST_TEXT("FM-1_918"),
     FM1PKG_HOST_TEXT("two_stage_staged_loader_with_resumable_sector_install"),
     FM1PKG_HOST_TEXT("validated_update_loader_not_directly_written_by_offline_candidate"),
     FM1PKG_HOST_TEXT("does_not_model_loader_staging_record_cleanup_sector_retry_or_power_loss_resume"),
     FM1PKG_HOST_BOOL(true)},
};

#undef FM1PKG_HOST_VIEW
#undef FM1PKG_HOST_TEXT
#undef FM1PKG_HOST_U32
#undef FM1PKG_HOST_U16
#undef FM1PKG_HOST_BOOL

static_assert(sizeof(PROFILES) / sizeof(PROFILES[0]) <= PROFILE_REGISTRY_CAPACITY,
              "portable profile registry capacity exceeded");

}  // namespace

RegistryView profile_registry() {
    return {PROFILES, sizeof(PROFILES) / sizeof(PROFILES[0])};
}

const Profile *find_profile(const char *profile_id) {
    if (!profile_id) return nullptr;
    RegistryView registry = profile_registry();
    for (size_t i = 0; i < registry.count; i++) {
        if (registry.profiles[i].source.profile_id &&
            strcmp(registry.profiles[i].source.profile_id, profile_id) == 0) {
            return &registry.profiles[i];
        }
    }
    return nullptr;
}

}  // namespace portable
}  // namespace fm1pkg