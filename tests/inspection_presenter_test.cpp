#include "inspection_presenter.h"

#include <limits.h>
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

static_assert(!has_execute<inspection_presenter::Model>::value, "presenter cannot execute actions");
static_assert(inspection_presenter::executable_action_count() == 0, "presenter exposes no actions");
static_assert(sizeof(inspection_presenter::Model) <= 3 * sizeof(void *), "model remains a small non-owning view");

inspection::Result base_result() {
    inspection::Result result;
    result.status = inspection::STATUS_COMPLETE;
    result.outcome = inspection::OUTCOME_UNKNOWN;
    result.structure = inspection::STRUCTURE_NOT_APPLICABLE;
    result.integrity = inspection::INTEGRITY_NOT_AVAILABLE;
    result.file_size = 123;
    snprintf(result.detail, sizeof(result.detail), "test detail");
    return result;
}

void set_component(inspection::Result *result, uint8_t ordinal, const char *name,
                   uint16_t type, uint16_t index, uint32_t offset, uint32_t length,
                   uint16_t declared_crc, uint16_t calculated_crc, bool verified = true) {
    inspection::ComponentRecord &component = result->components[ordinal];
    component = inspection::ComponentRecord{};
    component.table_ordinal = ordinal;
    component.declared_type = type;
    component.declared_index = index;
    component.logical_offset = offset;
    component.payload_length = length;
    component.declared_crc16 = declared_crc;
    component.calculated_crc16 = calculated_crc;
    component.crc_verified = verified;
    component.direct_flash_supported = type == 0 && name && strcmp(name, "flash.bin") == 0;
    snprintf(component.name, sizeof(component.name), "%s", name ? name : "");
}

bool find_row(const inspection_presenter::Model &model, inspection_presenter::Section section,
              const char *label, inspection_presenter::Row *out) {
    for (uint8_t i = 0; i < inspection_presenter::row_count(model, section); ++i) {
        inspection_presenter::Row row;
        if (inspection_presenter::row_at(model, section, i, &row) && strcmp(row.label, label) == 0) {
            if (out) *out = row;
            return true;
        }
    }
    return false;
}

bool exact_registered_release() {
    inspection::Result result = base_result();
    result.detection = inspection::DETECTION_FWSC;
    result.outcome = inspection::OUTCOME_EXACT_REGISTERED_RELEASE;
    result.structure = inspection::STRUCTURE_VALID;
    result.integrity = inspection::INTEGRITY_VERIFIED;
    result.confidence = inspection::CONFIDENCE_EXACT_HASH;
    snprintf(result.family_id, sizeof(result.family_id), "FELUCCA");
    snprintf(result.release_id, sizeof(result.release_id), "1.8.2");
    snprintf(result.profile_id, sizeof(result.profile_id), "felucca.1.8.2");
    snprintf(result.format_identity, sizeof(result.format_identity), "FM-1_015");
    inspection_presenter::Model model;
    CHECK(inspection_presenter::make_model(result, {"misleading-name.bin", "/fm1/misleading-name.bin"}, &model));
    inspection_presenter::Row row;
    CHECK(find_row(model, inspection_presenter::SECTION_IDENTITY, "Recognition", &row));
    CHECK(strcmp(row.value, "EXACT REGISTERED RELEASE") == 0);
    CHECK(find_row(model, inspection_presenter::SECTION_IDENTITY, "Verified release", &row));
    CHECK(strcmp(row.value, "1.8.2") == 0);
    CHECK(find_row(model, inspection_presenter::SECTION_IDENTITY, "Profile", &row));
    CHECK(strcmp(row.value, "felucca.1.8.2") == 0);
    CHECK(find_row(model, inspection_presenter::SECTION_IDENTITY, "Meaning", &row));
    CHECK(strstr(row.value, "Compatibility is not evaluated") != nullptr);
    return true;
}

bool non_exact_identity_safety() {
    const inspection::Outcome outcomes[] = {
        inspection::OUTCOME_LAYOUT_CANDIDATE, inspection::OUTCOME_SHARED_ARCHITECTURE,
        inspection::OUTCOME_UNKNOWN,
    };
    for (inspection::Outcome outcome : outcomes) {
        inspection::Result result = base_result();
        result.detection = inspection::DETECTION_FWSC;
        result.outcome = outcome;
        result.structure = inspection::STRUCTURE_VALID;
        result.integrity = inspection::INTEGRITY_VERIFIED;
        result.confidence = outcome == inspection::OUTCOME_LAYOUT_CANDIDATE
                                ? inspection::CONFIDENCE_LAYOUT : inspection::CONFIDENCE_STRUCTURAL;
        snprintf(result.family_id, sizeof(result.family_id), "CANDIDATE_FAMILY");
        snprintf(result.release_id, sizeof(result.release_id), "SHOULD_NOT_APPEAR");
        snprintf(result.profile_id, sizeof(result.profile_id), "SHOULD_NOT_APPEAR");
        snprintf(result.format_identity, sizeof(result.format_identity), "FM-1_015");
        inspection_presenter::Model model;
        CHECK(inspection_presenter::make_model(result, {"felucca.1.8.2.fwsc", nullptr}, &model));
        inspection_presenter::Row row;
        CHECK(!find_row(model, inspection_presenter::SECTION_IDENTITY, "Verified release", &row));
        CHECK(!find_row(model, inspection_presenter::SECTION_IDENTITY, "Profile", &row));
        CHECK(!find_row(model, inspection_presenter::SECTION_IDENTITY, "Verified family", &row));
        if (outcome == inspection::OUTCOME_LAYOUT_CANDIDATE) {
            CHECK(find_row(model, inspection_presenter::SECTION_IDENTITY, "Candidate family", &row));
        } else {
            CHECK(!find_row(model, inspection_presenter::SECTION_IDENTITY, "Candidate family", &row));
        }
    }
    return true;
}

bool raw_and_unknown_formats() {
    struct Case { inspection::DetectionCategory detection; uint32_t size; const char *format; };
    const Case cases[] = {
        {inspection::DETECTION_RAW_FLASH_IMAGE, 0x100000, "RAW 1 MiB"},
        {inspection::DETECTION_RAW_BINARY, 0x8000, "RAW ALIGNED"},
        {inspection::DETECTION_UNKNOWN, 123, "UNKNOWN"},
    };
    for (const Case &item : cases) {
        inspection::Result result = base_result();
        result.detection = item.detection;
        result.file_size = item.size;
        inspection_presenter::Model model;
        CHECK(inspection_presenter::make_model(result, &model));
        inspection_presenter::Row row;
        CHECK(find_row(model, inspection_presenter::SECTION_FILE, "Format", &row));
        CHECK(strcmp(row.value, item.format) == 0);
        CHECK(find_row(model, inspection_presenter::SECTION_IDENTITY, "Recognition", &row));
        CHECK(strcmp(row.value, "UNKNOWN IDENTITY") == 0);
    }
    return true;
}

bool fm1pkg_candidate() {
    inspection::Result result = base_result();
    result.detection = inspection::DETECTION_FM1PKG;
    result.status = inspection::STATUS_CANDIDATE_ONLY;
    result.outcome = inspection::OUTCOME_UNSUPPORTED;
    result.structure = inspection::STRUCTURE_UNKNOWN;
    result.error = inspection::ERROR_UNSUPPORTED_VARIANT;
    inspection_presenter::Model model;
    CHECK(inspection_presenter::make_model(result, &model));
    inspection_presenter::Row row;
    CHECK(find_row(model, inspection_presenter::SECTION_FILE, "Format", &row));
    CHECK(strcmp(row.value, "FM1PKG CANDIDATE") == 0);
    CHECK(find_row(model, inspection_presenter::SECTION_FILE, "Integrity", &row));
    CHECK(strcmp(row.value, "NOT VERIFIED") == 0);
    CHECK(find_row(model, inspection_presenter::SECTION_FILE, "Package inspection", &row));
    CHECK(strcmp(row.value, "NOT SUPPORTED YET") == 0);
    CHECK(find_row(model, inspection_presenter::SECTION_IDENTITY, "Meaning", &row));
    CHECK(strstr(row.value, "full package inspection is not supported yet") != nullptr);
    return true;
}

bool failure_outcomes_and_stale_identity() {
    struct Case { inspection::Outcome outcome; inspection::ErrorCategory error; const char *label; };
    const Case cases[] = {
        {inspection::OUTCOME_MALFORMED, inspection::ERROR_MALFORMED_HEADER, "MALFORMED"},
        {inspection::OUTCOME_CORRUPTED, inspection::ERROR_INTEGRITY_FAILED, "CORRUPTED"},
        {inspection::OUTCOME_UNSUPPORTED, inspection::ERROR_UNSUPPORTED_VARIANT, "UNSUPPORTED"},
        {inspection::OUTCOME_CANCELLED, inspection::ERROR_CANCELLED, "CANCELLED"},
    };
    for (const Case &item : cases) {
        inspection::Result result = base_result();
        result.outcome = item.outcome;
        result.error = item.error;
        result.status = item.outcome == inspection::OUTCOME_CANCELLED
                            ? inspection::STATUS_CANCELLED : inspection::STATUS_FAILED;
        snprintf(result.family_id, sizeof(result.family_id), "STALE_FAMILY");
        snprintf(result.profile_id, sizeof(result.profile_id), "stale.profile");
        snprintf(result.release_id, sizeof(result.release_id), "9.9");
        inspection_presenter::Model model;
        CHECK(inspection_presenter::make_model(result, &model));
        inspection_presenter::Row row;
        CHECK(find_row(model, inspection_presenter::SECTION_IDENTITY, "Recognition", &row));
        CHECK(strcmp(row.value, item.label) == 0);
        CHECK(!find_row(model, inspection_presenter::SECTION_IDENTITY, "Verified family", &row));
        CHECK(!find_row(model, inspection_presenter::SECTION_IDENTITY, "Verified release", &row));
        CHECK(!find_row(model, inspection_presenter::SECTION_IDENTITY, "Profile", &row));
    }
    return true;
}

bool parts_are_count_only() {
    const uint16_t counts[] = {0, 1, fw::MAX_COMPONENTS};
    for (uint16_t count : counts) {
        inspection::Result result = base_result();
        result.component_count = count;
        result.component_records_valid = count != 0;
        if (count != 0) {
            snprintf(result.components[0].name, sizeof(result.components[0].name), "first.bin");
            result.components[0].table_ordinal = 0;
            result.components[0].declared_type = 101;
            result.components[0].crc_verified = true;
        }
        inspection_presenter::Model model;
        CHECK(inspection_presenter::make_model(result, &model));
        CHECK(inspection_presenter::row_count(model, inspection_presenter::SECTION_PARTS) == 2);
        inspection_presenter::Row row;
        CHECK(inspection_presenter::row_at(model, inspection_presenter::SECTION_PARTS, 0, &row));
        CHECK(strstr(row.value, "verified component") != nullptr);
        CHECK(inspection_presenter::row_at(model, inspection_presenter::SECTION_PARTS, 1, &row));
        CHECK(strcmp(row.value,
                     count ? "Component details not available in the inspection result. No component list is inferred."
                           : "No verified component details are available.") == 0);
        CHECK(strstr(row.value, "first.bin") == nullptr);
        CHECK(!inspection_presenter::row_at(model, inspection_presenter::SECTION_PARTS, 2, &row));
    }
    return true;
}

bool component_list_single_and_multipart() {
    inspection::Result result = base_result();
    result.component_records_valid = true;
    result.component_count = 1;
    set_component(&result, 0, "core.bin", 77, 9, 0x120, 0x345, 0x12AB, 0x12AB);
    inspection_presenter::Model model;
    CHECK(inspection_presenter::make_model(result, &model));
    CHECK(inspection_presenter::component_list_count(model) == 1);
    inspection_presenter::Row row;
    CHECK(inspection_presenter::component_list_row_at(model, 0, &row) ==
          inspection_presenter::COMPONENT_ACCESS_OK);
    CHECK(strcmp(row.label, "Component 1") == 0);
    CHECK(strstr(row.value, "core.bin") != nullptr);
    CHECK(strstr(row.value, "type 77") != nullptr);
    CHECK(strstr(row.value, "table 0") != nullptr);
    CHECK(row.emphasis == inspection_presenter::EMPHASIS_VERIFIED);

    result.component_count = 3;
    set_component(&result, 0, "same.bin", 88, 3, 0x100, 1, 0x0001, 0x0001);
    set_component(&result, 1, "same.bin", 88, 4, 0x101, 2, 0x0002, 0x0002);
    set_component(&result, 2, "last.bin", 99, 5, 0x103, 3, 0x0003, 0x0003);
    CHECK(inspection_presenter::component_list_count(model) == 3);
    inspection_presenter::Row first, second, third;
    CHECK(inspection_presenter::component_list_row_at(model, 0, &first) ==
          inspection_presenter::COMPONENT_ACCESS_OK);
    CHECK(inspection_presenter::component_list_row_at(model, 1, &second) ==
          inspection_presenter::COMPONENT_ACCESS_OK);
    CHECK(inspection_presenter::component_list_row_at(model, 2, &third) ==
          inspection_presenter::COMPONENT_ACCESS_OK);
    CHECK(strcmp(first.label, "Component 1") == 0);
    CHECK(strcmp(second.label, "Component 2") == 0);
    CHECK(strcmp(third.label, "Component 3") == 0);
    CHECK(strcmp(first.value, second.value) != 0);
    CHECK(strstr(first.value, "table 0") != nullptr);
    CHECK(strstr(second.value, "table 1") != nullptr);
    CHECK(strstr(third.value, "last.bin") != nullptr);
    return true;
}

bool component_details_are_parser_derived() {
    inspection::Result result = base_result();
    result.component_records_valid = true;
    result.component_count = 2;
    set_component(&result, 0, "0123456789ABCDEF", 0xCAFE, 65530, 0x00ABCDEF,
                  0x00123456, 0xBEEF, 0xBEEF);
    set_component(&result, 1, "second.bin", 7, 2, 0x10, 0x20, 0x1111, 0x1111);
    inspection_presenter::Model model;
    CHECK(inspection_presenter::make_model(result, &model));
    CHECK(inspection_presenter::component_detail_row_count(model, 0) ==
          inspection_presenter::COMPONENT_DETAIL_ROWS);

    struct Expected {
        const char *label;
        const char *value;
    };
    const Expected expected[] = {
        {"Component", "1 of 2"},
        {"Table ordinal", "0 (zero-based)"},
        {"Declared index", "65530"},
        {"Declared type", "51966"},
        {"Declared name", "0123456789ABCDEF"},
        {"Logical UFW offset", "0x00ABCDEF (11259375)"},
        {"Payload length", "0x00123456 (1193046 B)"},
        {"Declared CRC16", "0xBEEF"},
        {"Calculated CRC16", "0xBEEF"},
        {"CRC verification", "VERIFIED"},
        {"Inspector handling", "OPAQUE; BYTES PRESERVED"},
        {"Direct flash", "UNSUPPORTED"},
    };
    for (uint8_t i = 0; i < inspection_presenter::COMPONENT_DETAIL_ROWS; ++i) {
        inspection_presenter::Row row;
        CHECK(inspection_presenter::component_detail_row_at(model, 0, i, &row) ==
              inspection_presenter::COMPONENT_ACCESS_OK);
        CHECK(strcmp(row.label, expected[i].label) == 0);
        CHECK(strcmp(row.value, expected[i].value) == 0);
        CHECK(!row.truncated);
        CHECK(strstr(row.value, "destination") == nullptr);
        CHECK(strstr(row.value, "compatible") == nullptr);
        CHECK(strstr(row.value, "safe") == nullptr);
    }

    memset(result.components[0].name, 'X', sizeof(result.components[0].name));
    inspection_presenter::Row bounded_list, bounded_detail;
    CHECK(inspection_presenter::component_list_row_at(model, 0, &bounded_list) ==
          inspection_presenter::COMPONENT_ACCESS_OK);
    CHECK(strstr(bounded_list.value, "XXXXXXXXXXXXXXXXX | type") != nullptr);
    CHECK(inspection_presenter::component_detail_row_at(model, 0, 4, &bounded_detail) ==
          inspection_presenter::COMPONENT_ACCESS_OK);
    CHECK(strcmp(bounded_detail.value, "XXXXXXXXXXXXXXXXX") == 0);
    CHECK(strlen(bounded_detail.value) < sizeof(bounded_detail.value));
    return true;
}

bool opaque_component_types_remain_verified() {
    const uint16_t types[] = {101, 102};
    for (uint16_t type : types) {
        inspection::Result result = base_result();
        result.component_records_valid = true;
        result.component_count = 1;
        result.installation_authority = inspection::INSTALLATION_AUTHORITY_NONE;
        set_component(&result, 0, type == 101 ? "type101.bin" : "type102.bin",
                      type, 6, 0x220, 64, 0xA55A, 0xA55A);
        inspection_presenter::Model model;
        CHECK(inspection_presenter::make_model(result, &model));
        inspection_presenter::Row row;
        CHECK(inspection_presenter::component_list_row_at(model, 0, &row) ==
              inspection_presenter::COMPONENT_ACCESS_OK);
        CHECK(strstr(row.value, type == 101 ? "type101.bin" : "type102.bin") != nullptr);
        char type_text[16];
        snprintf(type_text, sizeof(type_text), "type %u", type);
        CHECK(strstr(row.value, type_text) != nullptr);
        CHECK(inspection_presenter::component_detail_row_at(model, 0, 9, &row) ==
              inspection_presenter::COMPONENT_ACCESS_OK);
        CHECK(strcmp(row.label, "CRC verification") == 0);
        CHECK(strcmp(row.value, "VERIFIED") == 0);
        CHECK(inspection_presenter::component_detail_row_at(model, 0, 10, &row) ==
              inspection_presenter::COMPONENT_ACCESS_OK);
        CHECK(strcmp(row.label, "Inspector handling") == 0);
        CHECK(strcmp(row.value, "OPAQUE; BYTES PRESERVED") == 0);
        CHECK(inspection_presenter::component_detail_row_at(model, 0, 11, &row) ==
              inspection_presenter::COMPONENT_ACCESS_OK);
        CHECK(strcmp(row.label, "Direct flash") == 0);
        CHECK(strcmp(row.value, "UNSUPPORTED") == 0);
        CHECK(result.installation_authority == inspection::INSTALLATION_AUTHORITY_NONE);
    }
    return true;
}

bool component_unavailable_zero_and_bounds() {
    inspection::Result result = base_result();
    result.component_count = 2;
    set_component(&result, 0, "STALE.bin", 101, 8, 0x100, 10, 0x1234, 0x1234);
    inspection_presenter::Model model;
    CHECK(inspection_presenter::make_model(result, &model));
    CHECK(inspection_presenter::component_list_count(model) == 0);
    CHECK(inspection_presenter::component_detail_row_count(model, 0) == 0);
    inspection_presenter::Row row;
    CHECK(inspection_presenter::component_list_row_at(model, 0, &row) ==
          inspection_presenter::COMPONENT_ACCESS_RECORDS_UNAVAILABLE);
    CHECK(row.label[0] == 0 && row.value[0] == 0);
    CHECK(inspection_presenter::component_detail_row_at(model, 0, 0, &row) ==
          inspection_presenter::COMPONENT_ACCESS_RECORDS_UNAVAILABLE);
    CHECK(strstr(row.value, "STALE") == nullptr);

    result = inspection::Result{};
    result.component_records_valid = true;
    result.component_count = 0;
    CHECK(inspection_presenter::component_list_count(model) == 0);
    CHECK(inspection_presenter::component_list_row_at(model, 0, &row) ==
          inspection_presenter::COMPONENT_ACCESS_OUT_OF_RANGE);
    CHECK(inspection_presenter::component_detail_row_count(model, 0) == 0);
    CHECK(inspection_presenter::component_detail_row_at(model, 0, 0, &row) ==
          inspection_presenter::COMPONENT_ACCESS_OUT_OF_RANGE);
    CHECK(inspection_presenter::component_list_row_at(model, 0, nullptr) ==
          inspection_presenter::COMPONENT_ACCESS_INVALID_ARGUMENT);
    CHECK(inspection_presenter::component_detail_row_at(model, 0, 0, nullptr) ==
          inspection_presenter::COMPONENT_ACCESS_INVALID_ARGUMENT);

    inspection_presenter::Model empty_model;
    CHECK(inspection_presenter::component_list_count(empty_model) == 0);
    CHECK(inspection_presenter::component_list_row_at(empty_model, 0, &row) ==
          inspection_presenter::COMPONENT_ACCESS_RECORDS_UNAVAILABLE);
    return true;
}

bool unverified_component_counts_fail_closed() {
    inspection::Result result = base_result();
    result.component_count = 2;
    result.component_records_valid = false;
    set_component(&result, 0, "STALE.bin", 101, 8, 0x100, 10, 0x1234, 0x1234);
    inspection_presenter::Model model;
    CHECK(inspection_presenter::make_model(result, &model));
    inspection_presenter::Row row;
    CHECK(inspection_presenter::row_at(model, inspection_presenter::SECTION_PARTS, 0, &row));
    CHECK(strcmp(row.value, "0 verified components") == 0);
    CHECK(row.emphasis == inspection_presenter::EMPHASIS_MUTED);
    CHECK(inspection_presenter::row_at(model, inspection_presenter::SECTION_PARTS, 1, &row));
    CHECK(strcmp(row.value, "No verified component details are available.") == 0);
    CHECK(strstr(row.value, "STALE") == nullptr);

    result.component_records_valid = true;
    result.component_count = fw::MAX_COMPONENTS + 1;
    CHECK(inspection_presenter::row_at(model, inspection_presenter::SECTION_PARTS, 0, &row));
    CHECK(strcmp(row.value, "0 verified components") == 0);
    CHECK(inspection_presenter::component_list_count(model) == 0);
    return true;
}

bool component_metadata_extremes_and_stale_row_clearing() {
    inspection::Result result = base_result();
    result.component_records_valid = true;
    result.component_count = 2;
    set_component(&result, 0, "", UINT16_MAX, UINT16_MAX, UINT32_MAX, UINT32_MAX,
                  0x0000, 0xFFFF, false);
    memset(result.components[1].name, 'Z', sizeof(result.components[1].name));
    result.components[1].table_ordinal = 1;
    result.components[1].declared_type = 103;
    result.components[1].declared_crc16 = 0xFFFF;
    result.components[1].calculated_crc16 = 0x0000;
    inspection_presenter::Model model;
    CHECK(inspection_presenter::make_model(result, &model));

    inspection_presenter::Row row;
    CHECK(inspection_presenter::component_list_row_at(model, 0, &row) ==
          inspection_presenter::COMPONENT_ACCESS_OK);
    CHECK(strstr(row.value, "(unnamed)") != nullptr);
    CHECK(strstr(row.value, "type 65535") != nullptr);
    CHECK(row.emphasis == inspection_presenter::EMPHASIS_WARNING);

    struct Expected {
        uint8_t index;
        const char *value;
    };
    const Expected expected[] = {
        {2, "65535"},
        {3, "65535"},
        {4, "(unnamed)"},
        {5, "0xFFFFFFFF (4294967295)"},
        {6, "0xFFFFFFFF (4294967295 B)"},
        {7, "0x0000"},
        {8, "0xFFFF"},
        {9, "NOT VERIFIED"},
        {10, "OPAQUE; BYTES PRESERVED"},
        {11, "UNSUPPORTED"},
    };
    for (const Expected &item : expected) {
        CHECK(inspection_presenter::component_detail_row_at(model, 0, item.index, &row) ==
              inspection_presenter::COMPONENT_ACCESS_OK);
        CHECK(strcmp(row.value, item.value) == 0);
    }
    CHECK(inspection_presenter::component_detail_row_at(model, 1, 4, &row) ==
          inspection_presenter::COMPONENT_ACCESS_OK);
    CHECK(strcmp(row.value, "ZZZZZZZZZZZZZZZZZ") == 0);

    snprintf(row.label, sizeof(row.label), "STALE LABEL");
    snprintf(row.value, sizeof(row.value), "STALE VALUE");
    CHECK(inspection_presenter::component_list_row_at(model, 2, &row) ==
          inspection_presenter::COMPONENT_ACCESS_OUT_OF_RANGE);
    CHECK(row.label[0] == 0 && row.value[0] == 0);
    snprintf(row.label, sizeof(row.label), "STALE LABEL");
    snprintf(row.value, sizeof(row.value), "STALE VALUE");
    CHECK(inspection_presenter::component_detail_row_at(
              model, 0, inspection_presenter::COMPONENT_DETAIL_ROWS, &row) ==
          inspection_presenter::COMPONENT_ACCESS_OUT_OF_RANGE);
    CHECK(row.label[0] == 0 && row.value[0] == 0);
    return true;
}

bool component_maximum_capacity_and_repeatability() {
    inspection::Result result = base_result();
    result.component_records_valid = true;
    result.component_count = fw::MAX_COMPONENTS;
    for (uint8_t i = 0; i < fw::MAX_COMPONENTS; ++i) {
        char name[17];
        snprintf(name, sizeof(name), "part%02u.bin", static_cast<unsigned>(i));
        set_component(&result, i, name, static_cast<uint16_t>(200 + i),
                      static_cast<uint16_t>(300 + i), 0x1000u + i * 0x20u,
                      0x20u, static_cast<uint16_t>(0x4000u + i),
                      static_cast<uint16_t>(0x4000u + i));
    }
    inspection_presenter::Model model;
    CHECK(inspection_presenter::make_model(result, &model));
    CHECK(inspection_presenter::component_list_count(model) == fw::MAX_COMPONENTS);
    for (uint8_t i = 0; i < fw::MAX_COMPONENTS; ++i) {
        inspection_presenter::Row first, second;
        CHECK(inspection_presenter::component_list_row_at(model, i, &first) ==
              inspection_presenter::COMPONENT_ACCESS_OK);
        CHECK(inspection_presenter::component_list_row_at(model, i, &second) ==
              inspection_presenter::COMPONENT_ACCESS_OK);
        CHECK(memcmp(&first, &second, sizeof(first)) == 0);
        char expected_label[24];
        snprintf(expected_label, sizeof(expected_label), "Component %u",
                 static_cast<unsigned>(i) + 1u);
        CHECK(strcmp(first.label, expected_label) == 0);
    }
    inspection_presenter::Row row;
    CHECK(inspection_presenter::component_list_row_at(model, fw::MAX_COMPONENTS, &row) ==
          inspection_presenter::COMPONENT_ACCESS_OUT_OF_RANGE);
    CHECK(inspection_presenter::component_detail_row_at(model, fw::MAX_COMPONENTS, 0, &row) ==
          inspection_presenter::COMPONENT_ACCESS_OUT_OF_RANGE);
    CHECK(inspection_presenter::component_detail_row_at(
              model, fw::MAX_COMPONENTS - 1, inspection_presenter::COMPONENT_DETAIL_ROWS, &row) ==
          inspection_presenter::COMPONENT_ACCESS_OUT_OF_RANGE);
    return true;
}

bool error_explanations() {
    const inspection::ErrorCategory errors[] = {
        inspection::ERROR_NONE, inspection::ERROR_INVALID_ARGUMENT, inspection::ERROR_OPEN_FAILED,
        inspection::ERROR_EMPTY_FILE, inspection::ERROR_FILE_TOO_LARGE, inspection::ERROR_READ_FAILED,
        inspection::ERROR_SEEK_FAILED, inspection::ERROR_SHORT_READ, inspection::ERROR_FILE_SIZE_CHANGED,
        inspection::ERROR_MALFORMED_HEADER, inspection::ERROR_INTEGRITY_FAILED,
        inspection::ERROR_UNSUPPORTED_VARIANT, inspection::ERROR_TRUNCATED_SIGNATURE,
        inspection::ERROR_CONFLICTING_EVIDENCE, inspection::ERROR_CANCELLED, inspection::ERROR_INTERNAL,
    };
    for (inspection::ErrorCategory error : errors) {
        inspection::Result result = base_result();
        result.error = error;
        result.status = inspection::STATUS_FAILED;
        inspection_presenter::Model model;
        CHECK(inspection_presenter::make_model(result, &model));
        inspection_presenter::Row row;
        CHECK(find_row(model, inspection_presenter::SECTION_FILE, "Explanation", &row));
        CHECK(row.value[0] != 0);
        if (error == inspection::ERROR_SHORT_READ || error == inspection::ERROR_SEEK_FAILED) {
            CHECK(strstr(row.value, "corruption") != nullptr || strstr(row.value, "integrity") != nullptr);
        }
        if (error == inspection::ERROR_CANCELLED) CHECK(strstr(row.value, "No corruption") != nullptr);
    }
    return true;
}

bool service_detail_is_preserved() {
    inspection::Result result = base_result();
    result.outcome = inspection::OUTCOME_MALFORMED;
    result.error = inspection::ERROR_MALFORMED_HEADER;
    snprintf(result.detail, sizeof(result.detail), "Component 31 outside package bounds");
    inspection_presenter::Model model;
    CHECK(inspection_presenter::make_model(result, &model));
    inspection_presenter::Row row;
    CHECK(find_row(model, inspection_presenter::SECTION_FILE, "Service detail", &row));
    CHECK(strcmp(row.value, "Component 31 outside package bounds") == 0);
    return true;
}

bool opaque_component_wording() {
    const uint16_t types[] = {101, 102};
    for (uint16_t type : types) {
        inspection::Result result = base_result();
        result.detection = inspection::DETECTION_FWSC;
        result.status = inspection::STATUS_COMPLETE;
        result.outcome = inspection::OUTCOME_UNKNOWN;
        result.structure = inspection::STRUCTURE_VALID;
        result.integrity = inspection::INTEGRITY_VERIFIED;
        result.confidence = inspection::CONFIDENCE_STRUCTURAL;
        result.error = inspection::ERROR_NONE;
        result.component_count = 3;
        result.diagnostic.category = inspection::DIAGNOSTIC_OPAQUE_COMPONENTS;
        result.diagnostic.has_component_ordinal = true;
        result.diagnostic.component_ordinal = 2;
        result.diagnostic.has_declared_component_type = true;
        result.diagnostic.declared_component_type = type;
        result.diagnostic.affected_component_count = type == 101 ? 1 : 2;
        inspection_presenter::Model model;
        CHECK(inspection_presenter::make_model(result, &model));
        inspection_presenter::Row row;
        CHECK(find_row(model, inspection_presenter::SECTION_FILE, "Error", &row));
        CHECK(strcmp(row.value, "none") == 0);
        CHECK(find_row(model, inspection_presenter::SECTION_IDENTITY, "Opaque components", &row));
        CHECK(strstr(row.value, "Table 2") != nullptr);
        CHECK(strstr(row.value, type == 101 ? "type 101" : "type 102") != nullptr);
        CHECK(strstr(row.value, "bytes remain preserved") != nullptr);
        CHECK(strstr(row.value, "request-driven OTA") != nullptr);
        if (type == 102) CHECK(strstr(row.value, "Other opaque components") != nullptr);
        CHECK(find_row(model, inspection_presenter::SECTION_IDENTITY, "Meaning", &row));
        CHECK(strstr(row.value, "does not establish a registered firmware identity") != nullptr);
    }
    CHECK(inspection_presenter::executable_action_count() == 0);
    return true;
}

bool diagnostic_row_truncation_and_detail_bounds() {
    inspection::Result result = base_result();
    result.outcome = inspection::OUTCOME_UNKNOWN;
    result.error = inspection::ERROR_NONE;
    result.diagnostic.category = inspection::DIAGNOSTIC_OPAQUE_COMPONENTS;
    result.diagnostic.has_component_ordinal = true;
    result.diagnostic.component_ordinal = UINT16_MAX;
    result.diagnostic.has_declared_component_type = true;
    result.diagnostic.declared_component_type = UINT16_MAX;
    result.diagnostic.affected_component_count = UINT16_MAX;
    inspection_presenter::Model model;
    CHECK(inspection_presenter::make_model(result, &model));
    inspection_presenter::Row row;
    CHECK(find_row(model, inspection_presenter::SECTION_IDENTITY, "Opaque components", &row));
    CHECK(!row.truncated);
    CHECK(strlen(row.value) < sizeof(row.value));

    char small[32];
    CHECK(inspection_presenter::truncate_text(row.value, small, sizeof(small)));
    CHECK(strcmp(small + strlen(small) - 3, "...") == 0);
    return true;
}

bool error_offset_and_maximum_values() {
    inspection::Result result = base_result();
    result.file_size = UINT32_MAX;
    result.error = inspection::ERROR_READ_FAILED;
    result.error_offset = UINT32_MAX - 1u;
    inspection_presenter::Model model;
    CHECK(inspection_presenter::make_model(result, &model));
    inspection_presenter::Row row;
    CHECK(find_row(model, inspection_presenter::SECTION_FILE, "Error offset", &row));
    CHECK(strstr(row.value, "0xFFFFFFFE") != nullptr);
    CHECK(find_row(model, inspection_presenter::SECTION_FILE, "Size", &row));
    CHECK(strstr(row.value, "MiB") != nullptr);
    return true;
}

bool safety_is_unconditional() {
    inspection::Result result = base_result();
    result.outcome = inspection::OUTCOME_EXACT_REGISTERED_RELEASE;
    result.installation_authority = inspection::INSTALLATION_AUTHORITY_NONE;
    inspection_presenter::Model model;
    CHECK(inspection_presenter::make_model(result, &model));
    CHECK(inspection_presenter::row_count(model, inspection_presenter::SECTION_SAFETY) == 7);
    inspection_presenter::Row row;
    CHECK(find_row(model, inspection_presenter::SECTION_SAFETY, "Install authority", &row));
    CHECK(strcmp(row.value, "NONE") == 0);
    CHECK(find_row(model, inspection_presenter::SECTION_SAFETY, "Device compatibility", &row));
    CHECK(strcmp(row.value, "NOT ESTABLISHED") == 0);
    CHECK(find_row(model, inspection_presenter::SECTION_SAFETY, "OTA preflight", &row));
    CHECK(strcmp(row.value, "NOT PERFORMED") == 0);
    CHECK(find_row(model, inspection_presenter::SECTION_SAFETY, "Direct flash", &row));
    CHECK(strcmp(row.value, "NOT AUTHORISED") == 0);
    CHECK(find_row(model, inspection_presenter::SECTION_SAFETY, "Install result", &row));
    CHECK(strcmp(row.value, "NOT GUARANTEED") == 0);
    CHECK(find_row(model, inspection_presenter::SECTION_SAFETY, "Backup", &row));
    CHECK(strcmp(row.value, "NOT PERFORMED") == 0);
    CHECK(find_row(model, inspection_presenter::SECTION_SAFETY, "Writes", &row));
    CHECK(strcmp(row.value, "NO FIRMWARE WRITES PERFORMED") == 0);
    return true;
}

bool bounded_formatting_and_sources() {
    char long_name[320];
    memset(long_name, 'N', sizeof(long_name));
    long_name[sizeof(long_name) - 1] = 0;
    inspection::Result result = base_result();
    inspection_presenter::Model model;
    CHECK(inspection_presenter::make_model(result, {long_name, long_name}, &model));
    inspection_presenter::Row row;
    CHECK(find_row(model, inspection_presenter::SECTION_FILE, "File", &row));
    CHECK(row.truncated);
    CHECK(strlen(row.value) < sizeof(row.value));
    CHECK(strcmp(row.value + strlen(row.value) - 3, "...") == 0);
    CHECK(find_row(model, inspection_presenter::SECTION_FILE, "Path", &row));
    CHECK(row.truncated);

    char tiny[4];
    CHECK(inspection_presenter::truncate_text("abcdef", tiny, sizeof(tiny)));
    CHECK(strcmp(tiny, "...") == 0);
    char empty[8];
    CHECK(!inspection_presenter::truncate_text(nullptr, empty, sizeof(empty)));
    CHECK(empty[0] == 0);
    return true;
}

bool public_contract_helpers() {
    CHECK(strcmp(inspection_presenter::section_name(inspection_presenter::SECTION_FILE), "FILE") == 0);
    CHECK(strcmp(inspection_presenter::section_name(inspection_presenter::SECTION_IDENTITY), "IDENTITY") == 0);
    CHECK(strcmp(inspection_presenter::section_name(inspection_presenter::SECTION_PARTS), "PARTS") == 0);
    CHECK(strcmp(inspection_presenter::section_name(inspection_presenter::SECTION_SAFETY), "SAFETY") == 0);
    CHECK(strcmp(inspection_presenter::section_name(static_cast<inspection_presenter::Section>(99)), "") == 0);

    char size[32];
    CHECK(inspection_presenter::format_size(0, size, sizeof(size)) && strcmp(size, "0 B") == 0);
    CHECK(inspection_presenter::format_size(1536, size, sizeof(size)) && strcmp(size, "1.5 KiB") == 0);
    CHECK(inspection_presenter::format_size(2u * 1024u * 1024u, size, sizeof(size)) &&
          strcmp(size, "2.0 MiB") == 0);
    CHECK(!inspection_presenter::format_size(1, nullptr, 0));

    inspection::Result result = base_result();
    inspection_presenter::Model model;
    CHECK(!inspection_presenter::make_model(result, static_cast<inspection_presenter::Model *>(nullptr)));
    CHECK(inspection_presenter::make_model(result, {"", nullptr}, &model));
    inspection_presenter::Row row;
    CHECK(!find_row(model, inspection_presenter::SECTION_FILE, "File", &row));
    CHECK(!find_row(model, inspection_presenter::SECTION_FILE, "Path", &row));
    CHECK(!inspection_presenter::row_at(model, inspection_presenter::SECTION_FILE, 0, nullptr));
    return true;
}

bool filename_size_and_embedded_identity_do_not_create_release() {
    inspection::Result result = base_result();
    result.detection = inspection::DETECTION_FWSC;
    result.file_size = 1048576;
    result.outcome = inspection::OUTCOME_UNKNOWN;
    result.confidence = inspection::CONFIDENCE_STRUCTURAL;
    snprintf(result.format_identity, sizeof(result.format_identity), "FM-1_015");
    inspection_presenter::Model model;
    CHECK(inspection_presenter::make_model(result, {"sloop.felucca.2.8.5", "/fm1/felucca.1.8.2.fwsc"}, &model));
    inspection_presenter::Row row;
    CHECK(find_row(model, inspection_presenter::SECTION_IDENTITY, "Recognition", &row));
    CHECK(strcmp(row.value, "UNKNOWN IDENTITY") == 0);
    CHECK(!find_row(model, inspection_presenter::SECTION_IDENTITY, "Verified family", &row));
    CHECK(!find_row(model, inspection_presenter::SECTION_IDENTITY, "Verified release", &row));
    CHECK(!find_row(model, inspection_presenter::SECTION_IDENTITY, "Profile", &row));
    CHECK(find_row(model, inspection_presenter::SECTION_IDENTITY, "Container identity", &row));
    CHECK(strcmp(row.value, "FM-1_015") == 0);
    return true;
}

bool deterministic_scrolling_and_bounds() {
    inspection::Result result = base_result();
    result.detection = inspection::DETECTION_FWSC;
    result.outcome = inspection::OUTCOME_EXACT_REGISTERED_RELEASE;
    result.confidence = inspection::CONFIDENCE_EXACT_HASH;
    snprintf(result.family_id, sizeof(result.family_id), "SLOOP");
    snprintf(result.release_id, sizeof(result.release_id), "2.8.5");
    snprintf(result.profile_id, sizeof(result.profile_id), "sloop.felucca.2.8.5");
    snprintf(result.format_identity, sizeof(result.format_identity), "FM-1_015");
    inspection_presenter::Model model;
    CHECK(inspection_presenter::make_model(result, {nullptr, nullptr}, &model));
    for (uint8_t section = 0; section < inspection_presenter::SECTION_COUNT; ++section) {
        const auto typed = static_cast<inspection_presenter::Section>(section);
        const uint8_t count = inspection_presenter::row_count(model, typed);
        CHECK(count > 0 && count < 16);
        for (uint8_t i = 0; i < count; ++i) {
            inspection_presenter::Row first, second;
            CHECK(inspection_presenter::row_at(model, typed, i, &first));
            CHECK(inspection_presenter::row_at(model, typed, i, &second));
            CHECK(memcmp(&first, &second, sizeof(first)) == 0);
        }
        inspection_presenter::Row outside;
        CHECK(!inspection_presenter::row_at(model, typed, count, &outside));
    }
    CHECK(inspection_presenter::row_count(model, static_cast<inspection_presenter::Section>(99)) == 0);
    return true;
}

void run(const char *name, bool (*test)()) {
    if (test()) {
        ++passed;
        printf("PASS %s\n", name);
    } else {
        ++failed;
        printf("FAIL %s\n", name);
    }
}

}  // namespace

int main() {
    run("exact registered release", exact_registered_release);
    run("non-exact identity safety", non_exact_identity_safety);
    run("raw and unknown formats", raw_and_unknown_formats);
    run("FM1PKG candidate", fm1pkg_candidate);
    run("failure outcomes and stale identity", failure_outcomes_and_stale_identity);
    run("parts are count only", parts_are_count_only);
    run("component list single and multipart", component_list_single_and_multipart);
    run("component details are parser derived", component_details_are_parser_derived);
    run("opaque component types remain verified", opaque_component_types_remain_verified);
    run("component unavailable zero and bounds", component_unavailable_zero_and_bounds);
    run("unverified component counts fail closed", unverified_component_counts_fail_closed);
    run("component metadata extremes and stale row clearing",
        component_metadata_extremes_and_stale_row_clearing);
    run("component maximum capacity and repeatability", component_maximum_capacity_and_repeatability);
    run("error explanations", error_explanations);
    run("service detail is preserved", service_detail_is_preserved);
    run("opaque component wording", opaque_component_wording);
    run("diagnostic row truncation and detail bounds", diagnostic_row_truncation_and_detail_bounds);
    run("error offset and maximum values", error_offset_and_maximum_values);
    run("safety is unconditional", safety_is_unconditional);
    run("bounded formatting and sources", bounded_formatting_and_sources);
    run("public contract helpers", public_contract_helpers);
    run("filename size and embedded identity do not create release",
        filename_size_and_embedded_identity_do_not_create_release);
    run("deterministic scrolling and bounds", deterministic_scrolling_and_bounds);
    printf("sizeof(Model)=%zu sizeof(Row)=%zu sizeof(Result)=%zu\n",
           sizeof(inspection_presenter::Model), sizeof(inspection_presenter::Row),
           sizeof(inspection::Result));
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}