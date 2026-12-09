#include "inspector_ui.h"
#include "inspector_fonts.h"
#include "ui_keys.h"
#include "ui_typography.h"

#include <stdio.h>
#include <string.h>

#include <type_traits>
#include <string>
#include <utility>
#include <vector>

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
struct has_flash : std::false_type {};
template <typename T>
struct has_flash<T, std::void_t<decltype(&T::flash)>> : std::true_type {};

static_assert(!has_execute<inspector_ui::LiveState>::value, "Inspector state cannot execute actions");
static_assert(!has_flash<inspector_ui::LiveState>::value, "Inspector state cannot flash firmware");
static_assert(inspector_ui::executable_action_count() == 0, "Inspector exposes no executable actions");

struct CatalogFilesystem {
    struct File {};
    struct ListedEntry {
        const char *name;
        uint64_t size;
        bool directory = false;
        bool accessible = true;
    };
    struct Directory {
        const char *path;
        sdreadonly::DirectoryStatus status;
        std::vector<ListedEntry> entries;
    };
    std::vector<Directory> directories;

    sdreadonly::DirectoryStatus scan_directory(const char *path, sdreadonly::DirectoryVisitor visitor, void *context) {
        for (const Directory &directory : directories) {
            if (strcmp(directory.path, path) != 0) continue;
            if (directory.status != sdreadonly::DirectoryStatus::OK) return directory.status;
            for (const ListedEntry &listed : directory.entries) {
                const sdreadonly::DirectoryEntry entry{listed.name, listed.size, listed.directory, listed.accessible};
                if (!visitor(context, entry)) break;
            }
            return sdreadonly::DirectoryStatus::OK;
        }
        return sdreadonly::DirectoryStatus::NOT_FOUND;
    }
};

sdreadonly::FirmwareCatalog make_catalog(const std::vector<CatalogFilesystem::ListedEntry> &entries,
                                         sdreadonly::FilterMask filters = sdreadonly::FILTER_INSPECTOR,
                                         const char *after_path = nullptr,
                                         const char *before_path = nullptr,
                                         bool retain_largest = false,
                                         uint32_t maximum_size = sdreadonly::DEFAULT_MAX_INSPECTION_SIZE) {
    CatalogFilesystem filesystem;
    filesystem.directories.push_back({"/fm1/firmware", sdreadonly::DirectoryStatus::OK, entries});
    filesystem.directories.push_back({"/fm1", sdreadonly::DirectoryStatus::OK, {}});
    filesystem.directories.push_back({"/", sdreadonly::DirectoryStatus::OK, {}});
    sdreadonly::FirmwareCatalog catalog;
    sdreadonly::CatalogOptions options;
    options.filters = filters;
    options.maximum_size = maximum_size;
    options.after_path = after_path;
    options.before_path = before_path;
    options.retain_largest = retain_largest;
    catalog.scan(filesystem, options);
    return catalog;
}

bool browser_categories_and_mixed_extensions() {
    const sdreadonly::FirmwareCatalog catalog = make_catalog({{"Alpha.FWSC", 1}, {"Beta.uFw", 2}, {"Gamma.BIN", 3},
                                                               {"notes.txt", 4}});
    inspector_ui::BrowserState state;
    CHECK(inspector_ui::browser_item_count(state, catalog) == 1);
    uint16_t index = 99;
    CHECK(inspector_ui::browser_selected_catalog_index(state, catalog, &index));
    CHECK(strcmp(catalog.entry(index).name, "Alpha.FWSC") == 0);
    CHECK(inspector_ui::browser_transition(&state, catalog, inspector_ui::INPUT_RIGHT) ==
          inspector_ui::BROWSER_EFFECT_CHANGE_CATEGORY);
    CHECK(state.category == inspector_ui::BROWSER_RAW_IMAGES);
    CHECK(inspector_ui::browser_item_count(state, catalog) == 1);
    CHECK(inspector_ui::browser_selected_catalog_index(state, catalog, &index));
    CHECK(strcmp(catalog.entry(index).name, "Gamma.BIN") == 0);
    CHECK(inspector_ui::browser_transition(&state, catalog, inspector_ui::INPUT_RIGHT) ==
          inspector_ui::BROWSER_EFFECT_CHANGE_CATEGORY);
    CHECK(state.category == inspector_ui::BROWSER_OTHER_FILES);
    CHECK(inspector_ui::browser_item_count(state, catalog) == 2);
    CHECK(inspector_ui::browser_transition(&state, catalog, inspector_ui::INPUT_RIGHT) ==
          inspector_ui::BROWSER_EFFECT_CHANGE_CATEGORY);
    CHECK(state.category == inspector_ui::BROWSER_SCAN_ISSUES);
    CHECK(inspector_ui::browser_transition(&state, catalog, inspector_ui::INPUT_RIGHT) ==
          inspector_ui::BROWSER_EFFECT_NONE);
    return true;
}

bool browser_selection_scrolling_and_bounds() {
    std::vector<std::string> names;
    std::vector<CatalogFilesystem::ListedEntry> entries;
    for (int i = 0; i < 9; ++i) {
        char name[20];
        snprintf(name, sizeof name, "file-%02d.bin", i);
        names.emplace_back(name);
    }
    for (const std::string &name : names) entries.push_back({name.c_str(), 100});
    const sdreadonly::FirmwareCatalog catalog = make_catalog(entries, sdreadonly::FILTER_BIN);
    inspector_ui::BrowserState state;
    state.category = inspector_ui::BROWSER_RAW_IMAGES;
    CHECK(inspector_ui::browser_transition(&state, catalog, inspector_ui::INPUT_UP) ==
          inspector_ui::BROWSER_EFFECT_NONE);
    for (int i = 0; i < 8; ++i) {
        CHECK(inspector_ui::browser_transition(&state, catalog, inspector_ui::INPUT_DOWN) ==
              inspector_ui::BROWSER_EFFECT_REDRAW);
    }
    CHECK(state.files[inspector_ui::BROWSER_RAW_IMAGES].selection == 8);
    CHECK(state.files[inspector_ui::BROWSER_RAW_IMAGES].first_visible == 6);
    CHECK(inspector_ui::browser_transition(&state, catalog, inspector_ui::INPUT_DOWN) ==
          inspector_ui::BROWSER_EFFECT_NONE);
    uint16_t selected = 99;
    CHECK(inspector_ui::browser_transition(&state, catalog, inspector_ui::INPUT_ENTER, &selected) ==
          inspector_ui::BROWSER_EFFECT_SELECT);
    CHECK(strcmp(catalog.entry(selected).name, "file-08.bin") == 0);
    CHECK(inspector_ui::browser_transition(&state, catalog, inspector_ui::INPUT_DETAILS, &selected) ==
          inspector_ui::BROWSER_EFFECT_DETAILS);
    CHECK(strcmp(catalog.entry(selected).name, "file-08.bin") == 0);
    CHECK(inspector_ui::browser_transition(&state, catalog, inspector_ui::INPUT_ESCAPE) ==
          inspector_ui::BROWSER_EFFECT_EXIT);
    CHECK(inspector_ui::browser_transition(&state, catalog, inspector_ui::INPUT_RESCAN) ==
          inspector_ui::BROWSER_EFFECT_RESCAN);
    return true;
}

bool browser_empty_and_issue_reports() {
    const sdreadonly::FirmwareCatalog empty = make_catalog({});
    inspector_ui::BrowserState state;
    uint16_t selected = 77;
    CHECK(inspector_ui::browser_item_count(state, empty) == 0);
    CHECK(!inspector_ui::browser_selected_catalog_index(state, empty, &selected));
    CHECK(inspector_ui::browser_transition(&state, empty, inspector_ui::INPUT_ENTER, &selected) ==
          inspector_ui::BROWSER_EFFECT_NONE);

    CatalogFilesystem filesystem;
    std::vector<std::string> names;
    std::vector<CatalogFilesystem::ListedEntry> entries;
    for (int i = 0; i < 50; ++i) {
        char name[20];
        snprintf(name, sizeof name, "item-%02d.bin", i);
        names.emplace_back(name);
    }
    for (const std::string &name : names) entries.push_back({name.c_str(), 1});
    entries.push_back({"oversized.bin", sdreadonly::DEFAULT_MAX_INSPECTION_SIZE + 1u});
    const std::string long_name(110, 'x');
    entries.push_back({long_name.c_str(), 1});
    filesystem.directories.push_back({"/fm1/firmware", sdreadonly::DirectoryStatus::OK, entries});
    filesystem.directories.push_back({"/fm1", sdreadonly::DirectoryStatus::INACCESSIBLE, {}});
    sdreadonly::FirmwareCatalog issues;
    issues.scan(filesystem);
    CHECK(issues.count() == sdreadonly::MAX_CATALOG_ENTRIES);
    CHECK(issues.report().capacity_exhausted);
    CHECK(issues.report().over_size_limit == 1);
    CHECK(issues.report().overlong_paths == 1);
    CHECK(issues.report().inaccessible_roots == 1);
    CHECK(issues.report().missing_roots == 1);
    CHECK(inspector_ui::catalog_issue_line_count(issues.report()) >= 5);
    state.category = inspector_ui::BROWSER_SCAN_ISSUES;
    state.issue_report = issues.report();
    CHECK(inspector_ui::browser_transition(&state, issues, inspector_ui::INPUT_DOWN) ==
          inspector_ui::BROWSER_EFFECT_REDRAW);
    return true;
}

bool browser_restore_selection_after_rescan() {
    inspector_ui::BrowserState state;
    state.category = inspector_ui::BROWSER_RAW_IMAGES;
    const sdreadonly::FirmwareCatalog first = make_catalog(
        {{"a.bin", 1}, {"b.bin", 2}, {"c.bin", 3}, {"d.bin", 4}, {"e.bin", 5}},
        sdreadonly::FILTER_BIN);
    inspector_ui::browser_restore_selection(&state, first, "/fm1/firmware/e.bin");
    CHECK(state.category == inspector_ui::BROWSER_RAW_IMAGES);
    CHECK(state.files[inspector_ui::BROWSER_RAW_IMAGES].selection == 4);
    CHECK(state.files[inspector_ui::BROWSER_RAW_IMAGES].first_visible == 2);
    uint16_t selected = 99;
    CHECK(inspector_ui::browser_selected_catalog_index(state, first, &selected));
    CHECK(strcmp(first.entry(selected).name, "e.bin") == 0);

    const sdreadonly::FirmwareCatalog removed = make_catalog({{"a.bin", 1}}, sdreadonly::FILTER_BIN);
    inspector_ui::browser_restore_selection(&state, removed, "/fm1/firmware/e.bin");
    CHECK(state.files[inspector_ui::BROWSER_RAW_IMAGES].selection == 0);
    CHECK(state.files[inspector_ui::BROWSER_RAW_IMAGES].first_visible == 0);
    CHECK(inspector_ui::browser_selected_catalog_index(state, removed, &selected));
    CHECK(strcmp(removed.entry(selected).name, "a.bin") == 0);
    return true;
}

bool independent_category_scans_prevent_fwsc_displacement_and_page_capacity() {
    std::vector<std::string> names;
    std::vector<CatalogFilesystem::ListedEntry> entries;
    for (int i = 0; i < 70; ++i) {
        char name[24];
        snprintf(name, sizeof name, "backup-%02d.bin", i);
        names.emplace_back(name);
    }
    for (int i = 0; i < 55; ++i) {
        char name[24];
        snprintf(name, sizeof name, "package-%02d.fwsc", i);
        names.emplace_back(name);
    }
    for (int i = 0; i < 60; ++i) {
        char name[24];
        snprintf(name, sizeof name, "unrelated-%02d.txt", i);
        names.emplace_back(name);
    }
    for (const std::string &name : names) {
        const bool large_fwsc = name == "package-00.fwsc";
        entries.push_back({name.c_str(), large_fwsc ? 3u * 1024u * 1024u : 1024u});
    }

    const sdreadonly::FirmwareCatalog first = make_catalog(entries, sdreadonly::FILTER_FWSC);
    CHECK(first.count() == sdreadonly::MAX_CATALOG_ENTRIES);
    CHECK(first.report().capacity_exhausted);
    CHECK(strcmp(first.entry(0).name, "package-00.fwsc") == 0);
    CHECK(strcmp(first.entry(47).name, "package-47.fwsc") == 0);
    CHECK(first.entry(0).extension == sdreadonly::EXTENSION_FWSC);
    CHECK(first.entry(0).size > 2u * 1024u * 1024u);
    CHECK(first.entry(0).size <= sdreadonly::DEFAULT_MAX_INSPECTION_SIZE);

    const sdreadonly::FirmwareCatalog second = make_catalog(
        entries, sdreadonly::FILTER_FWSC, first.entry(47).path);
    CHECK(second.count() == 7);
    CHECK(strcmp(second.entry(0).name, "package-48.fwsc") == 0);
    CHECK(strcmp(second.entry(6).name, "package-54.fwsc") == 0);
    CHECK(second.entry(6).size <= 2u * 1024u * 1024u);

    const sdreadonly::FirmwareCatalog installer = make_catalog(
        entries, sdreadonly::FILTER_FWSC, nullptr, nullptr, false, 2u * 1024u * 1024u);
    CHECK(installer.count() == sdreadonly::MAX_CATALOG_ENTRIES);
    CHECK(installer.report().capacity_exhausted);
    CHECK(installer.report().over_size_limit == 1);
    CHECK(strcmp(installer.entry(0).name, "package-01.fwsc") == 0);
    CHECK(strcmp(installer.entry(47).name, "package-48.fwsc") == 0);

    const sdreadonly::FirmwareCatalog previous = make_catalog(
        entries, sdreadonly::FILTER_FWSC, nullptr, second.entry(0).path, true);
    CHECK(previous.count() == sdreadonly::MAX_CATALOG_ENTRIES);
    CHECK(strcmp(previous.entry(0).name, "package-00.fwsc") == 0);
    CHECK(strcmp(previous.entry(47).name, "package-47.fwsc") == 0);

    const sdreadonly::FirmwareCatalog raw = make_catalog(entries, sdreadonly::FILTER_BIN);
    const sdreadonly::FirmwareCatalog other = make_catalog(
        entries, sdreadonly::FILTER_UFW | sdreadonly::FILTER_OTHER);
    CHECK(raw.count() == sdreadonly::MAX_CATALOG_ENTRIES && raw.report().capacity_exhausted);
    CHECK(other.count() == sdreadonly::MAX_CATALOG_ENTRIES && other.report().capacity_exhausted);
    return true;
}

bool category_switching_paging_and_cancel_controls() {
    const sdreadonly::FirmwareCatalog firmware = make_catalog(
        {{"a.fwsc", 1}, {"b.fwsc", 2}}, sdreadonly::FILTER_FWSC);
    inspector_ui::BrowserState state;
    state.files[inspector_ui::BROWSER_FIRMWARE].selection = 1;
    state.has_next_page[inspector_ui::BROWSER_FIRMWARE] = true;
    CHECK(inspector_ui::browser_transition(&state, firmware, inspector_ui::INPUT_DOWN) ==
          inspector_ui::BROWSER_EFFECT_NEXT_PAGE);
    CHECK(inspector_ui::browser_transition(&state, firmware, inspector_ui::INPUT_RIGHT) ==
          inspector_ui::BROWSER_EFFECT_CHANGE_CATEGORY);
    CHECK(state.category == inspector_ui::BROWSER_RAW_IMAGES);
    CHECK(inspector_ui::browser_transition(&state, firmware, inspector_ui::INPUT_LEFT) ==
          inspector_ui::BROWSER_EFFECT_CHANGE_CATEGORY);
    CHECK(state.category == inspector_ui::BROWSER_FIRMWARE);
    CHECK(state.files[inspector_ui::BROWSER_FIRMWARE].selection == 1);
    state.files[inspector_ui::BROWSER_FIRMWARE].selection = 0;
    state.has_previous_page[inspector_ui::BROWSER_FIRMWARE] = true;
    CHECK(inspector_ui::browser_transition(&state, firmware, inspector_ui::INPUT_UP) ==
          inspector_ui::BROWSER_EFFECT_PREVIOUS_PAGE);
    CHECK(inspector_ui::inspection_cancel_key(27));
    CHECK(inspector_ui::inspection_cancel_key('4'));
    CHECK(!inspector_ui::inspection_cancel_key('5'));
    return true;
}

bool shared_catalog_views_filter_and_dispatch() {
    const sdreadonly::FirmwareCatalog catalog = make_catalog(
        {{"install.fwsc", 1}, {"raw.bin", 2}, {"inspect.ufw", 3}, {"notes.txt", 4}});
    const sd_firmware_browser_ui::CatalogView normal{&catalog, sdreadonly::FILTER_FWSC};
    const sd_firmware_browser_ui::CatalogView raw{&catalog, sdreadonly::FILTER_BIN};
    const sd_firmware_browser_ui::CatalogView inspect{&catalog, sdreadonly::FILTER_INSPECTOR};
    CHECK(sd_firmware_browser_ui::item_count(normal) == 1);
    CHECK(sd_firmware_browser_ui::item_count(raw) == 1);
    CHECK(sd_firmware_browser_ui::item_count(inspect) == 4);
    CHECK(strcmp(sd_firmware_browser_ui::entry(normal, 0)->name, "install.fwsc") == 0);
    CHECK(strcmp(sd_firmware_browser_ui::entry(raw, 0)->name, "raw.bin") == 0);

    sd_firmware_browser_ui::State state = sd_firmware_browser_ui::initial_state(inspect);
    uint16_t selected = 99;
    CHECK(sd_firmware_browser_ui::transition(&state, inspect, contextual_ui::INPUT_ACTION_RIGHT,
                                             &selected) == sd_firmware_browser_ui::EFFECT_SELECT);
    CHECK(strcmp(catalog.entry(selected).name, "inspect.ufw") == 0);
    return true;
}

bool metadata_presentation() {
    const sdreadonly::FirmwareCatalog catalog = make_catalog({{"Example.FwSc", 1536}});
    inspector_ui::FileMetadata metadata;
    CHECK(inspector_ui::make_file_metadata(catalog.entry(0), true, 1536,
                                           sdreadonly::DEFAULT_MAX_INSPECTION_SIZE, &metadata));
    CHECK(strcmp(metadata.name, "Example.FwSc") == 0);
    CHECK(strcmp(metadata.path, "/fm1/firmware/Example.FwSc") == 0);
    CHECK(metadata.catalog_size == 1536 && metadata.current_size == 1536);
    CHECK(metadata.extension == sdreadonly::EXTENSION_FWSC);
    CHECK(metadata.within_inspection_limit);
    CHECK(metadata.status == inspector_ui::FILE_METADATA_READY);
    CHECK(strcmp(inspector_ui::extension_hint_name(metadata.extension), "FWSC hint") == 0);
    CHECK(strcmp(inspector_ui::source_directory_name(metadata.root_index), "/fm1/firmware") == 0);
    CHECK(strcmp(inspector_ui::file_metadata_status_name(metadata.status), "READY FOR READ-ONLY INSPECTION") == 0);
    char size[24];
    inspector_ui::format_file_size(0, size, sizeof size);
    CHECK(strcmp(size, "0 B") == 0);
    inspector_ui::format_file_size(1536, size, sizeof size);
    CHECK(strcmp(size, "1.5 KiB") == 0);
    inspector_ui::format_file_size(2u * 1024u * 1024u, size, sizeof size);
    CHECK(strcmp(size, "2.0 MiB") == 0);

    CHECK(inspector_ui::make_file_metadata(catalog.entry(0), false, 0,
                                           sdreadonly::DEFAULT_MAX_INSPECTION_SIZE, &metadata));
    CHECK(metadata.status == inspector_ui::FILE_METADATA_UNAVAILABLE);
    CHECK(strstr(inspector_ui::file_metadata_status_name(metadata.status), "UNAVAILABLE") != nullptr);
    CHECK(inspector_ui::make_file_metadata(catalog.entry(0), true, 2048,
                                           sdreadonly::DEFAULT_MAX_INSPECTION_SIZE, &metadata));
    CHECK(metadata.status == inspector_ui::FILE_METADATA_CHANGED);
    CHECK(strstr(inspector_ui::file_metadata_status_name(metadata.status), "CHANGED") != nullptr);
    return true;
}

bool metadata_wraps_and_scrolls_without_inaccessible_text() {
    inspector_ui::FileMetadata metadata;
    snprintf(metadata.name, sizeof(metadata.name),
             "community-release-with-a-complete-long-firmware-name.fwsc");
    snprintf(metadata.path, sizeof(metadata.path),
             "/fm1/firmware/community-release-with-a-complete-long-firmware-name.fwsc");
    metadata.catalog_size = 0x123456;
    metadata.extension = sdreadonly::EXTENSION_FWSC;
    metadata.status = inspector_ui::FILE_METADATA_READY;
    const int width = 220;
    const uint16_t count = inspector_ui::file_metadata_line_count(
        inspector_fonts::Barlow15, metadata, width);
    CHECK(count > inspector_ui::DETAIL_VISIBLE_LINES);
    bool saw_filename_end = false;
    bool saw_path = false;
    for (uint16_t i = 0; i < count; ++i) {
        char line[64];
        CHECK(inspector_ui::file_metadata_line_at(inspector_fonts::Barlow15, metadata, width,
                                                  i, line, sizeof(line)));
        CHECK(line[0] != 0);
        CHECK(ui_type::text_width(inspector_fonts::Barlow15, line, 0) <= width);
        if (strstr(line, "name.fwsc")) saw_filename_end = true;
        if (strstr(line, "/fm1/firmware")) saw_path = true;
    }
    CHECK(saw_filename_end);
    CHECK(saw_path);

    inspector_ui::LiveState state = inspector_ui::initial_live_state();
    for (uint16_t i = 0; i < count + 2; ++i)
        inspector_ui::live_transition(&state, nullptr, inspector_ui::INPUT_DOWN, 0, count);
    CHECK(state.metadata_scroll == count - inspector_ui::DETAIL_VISIBLE_LINES);
    for (uint16_t i = 0; i < count + 2; ++i)
        inspector_ui::live_transition(&state, nullptr, inspector_ui::INPUT_UP, 0, count);
    CHECK(state.metadata_scroll == 0);
    return true;
}

inspection_presenter::Model make_live_model(inspection::Result *result) {
    inspection_presenter::Model model;
    inspection_presenter::make_model(*result, {"selected.fwsc", "/fm1/firmware/selected.fwsc"}, &model);
    return model;
}

void set_live_component(inspection::Result *result, uint8_t ordinal, const char *name,
                        uint16_t type, uint16_t declared_index = 0) {
    inspection::ComponentRecord &component = result->components[ordinal];
    component = inspection::ComponentRecord{};
    component.table_ordinal = ordinal;
    component.declared_index = declared_index;
    component.declared_type = type;
    component.logical_offset = 0x1000u + static_cast<uint32_t>(ordinal) * 0x100u;
    component.payload_length = 0x80u + ordinal;
    component.declared_crc16 = static_cast<uint16_t>(0xA000u + ordinal);
    component.calculated_crc16 = component.declared_crc16;
    component.crc_verified = true;
    snprintf(component.name, sizeof(component.name), "%s", name);
}

void open_live_parts(inspector_ui::LiveState *state, const inspection_presenter::Model &model) {
    inspector_ui::live_transition(state, &model, inspector_ui::INPUT_RIGHT);
    inspector_ui::live_transition(state, &model, inspector_ui::INPUT_RIGHT);
}

bool find_section_row(const inspection_presenter::Model &model, inspector_ui::Section section,
                      const char *label, inspection_presenter::Row *out = nullptr) {
    for (uint8_t i = 0; i < inspector_ui::section_row_count(model, section); ++i) {
        inspection_presenter::Row row;
        if (inspector_ui::section_row_at(model, section, i, &row) && strcmp(row.label, label) == 0) {
            if (out) *out = row;
            return true;
        }
    }
    return false;
}

bool result_classifications_are_distinct_and_truthful() {
    struct Case {
        inspection::InspectionStatus status;
        inspection::Outcome outcome;
        inspection::DetectionCategory detection;
        inspection::StructuralValidity structure;
        inspection::IntegrityStatus integrity;
        inspection::ErrorCategory error;
        inspector_ui::ResultClassification expected;
    };
    const Case cases[] = {
        {inspection::STATUS_COMPLETE, inspection::OUTCOME_EXACT_REGISTERED_RELEASE,
         inspection::DETECTION_FWSC, inspection::STRUCTURE_VALID, inspection::INTEGRITY_VERIFIED,
         inspection::ERROR_NONE, inspector_ui::RESULT_RECOGNISED},
        {inspection::STATUS_COMPLETE, inspection::OUTCOME_UNKNOWN,
         inspection::DETECTION_FWSC, inspection::STRUCTURE_VALID, inspection::INTEGRITY_VERIFIED,
         inspection::ERROR_NONE, inspector_ui::RESULT_UNRECOGNISED},
        {inspection::STATUS_FAILED, inspection::OUTCOME_CORRUPTED,
         inspection::DETECTION_FWSC, inspection::STRUCTURE_VALID, inspection::INTEGRITY_FAILED,
         inspection::ERROR_INTEGRITY_FAILED, inspector_ui::RESULT_DAMAGED},
        {inspection::STATUS_FAILED, inspection::OUTCOME_MALFORMED,
         inspection::DETECTION_FWSC, inspection::STRUCTURE_INVALID, inspection::INTEGRITY_NOT_AVAILABLE,
         inspection::ERROR_MALFORMED_HEADER, inspector_ui::RESULT_DAMAGED},
        {inspection::STATUS_CANDIDATE_ONLY, inspection::OUTCOME_UNSUPPORTED,
         inspection::DETECTION_FM1PKG, inspection::STRUCTURE_UNKNOWN, inspection::INTEGRITY_NOT_AVAILABLE,
         inspection::ERROR_UNSUPPORTED_VARIANT, inspector_ui::RESULT_UNSUPPORTED},
        {inspection::STATUS_FAILED, inspection::OUTCOME_UNSUPPORTED,
         inspection::DETECTION_FWSC, inspection::STRUCTURE_VALID, inspection::INTEGRITY_VERIFIED,
         inspection::ERROR_UNSUPPORTED_VARIANT, inspector_ui::RESULT_UNSUPPORTED},
        {inspection::STATUS_FAILED, inspection::OUTCOME_UNKNOWN,
         inspection::DETECTION_UNKNOWN, inspection::STRUCTURE_NOT_APPLICABLE,
         inspection::INTEGRITY_NOT_AVAILABLE, inspection::ERROR_EMPTY_FILE,
         inspector_ui::RESULT_UNSUPPORTED},
        {inspection::STATUS_FAILED, inspection::OUTCOME_UNKNOWN,
         inspection::DETECTION_UNKNOWN, inspection::STRUCTURE_UNKNOWN,
         inspection::INTEGRITY_NOT_AVAILABLE, inspection::ERROR_READ_FAILED,
         inspector_ui::RESULT_INCOMPLETE},
        {inspection::STATUS_CANCELLED, inspection::OUTCOME_CANCELLED,
         inspection::DETECTION_UNKNOWN, inspection::STRUCTURE_UNKNOWN,
         inspection::INTEGRITY_NOT_AVAILABLE, inspection::ERROR_CANCELLED,
         inspector_ui::RESULT_CANCELLED},
    };
    for (const Case &item : cases) {
        inspection::Result result;
        result.status = item.status;
        result.outcome = item.outcome;
        result.detection = item.detection;
        result.structure = item.structure;
        result.integrity = item.integrity;
        result.error = item.error;
        CHECK(inspector_ui::result_classification(result) == item.expected);
        CHECK(inspector_ui::result_classification_name(item.expected)[0] != 0);
    }
    return true;
}

bool modern_sections_preserve_evidence_and_unknown_compatibility() {
    inspection::Result result;
    result.status = inspection::STATUS_COMPLETE;
    result.outcome = inspection::OUTCOME_UNKNOWN;
    result.detection = inspection::DETECTION_FWSC;
    result.structure = inspection::STRUCTURE_VALID;
    result.integrity = inspection::INTEGRITY_VERIFIED;
    result.file_size = 0x12345;
    result.error_offset = 0xABCDEF01;
    snprintf(result.format_identity, sizeof(result.format_identity), "M-VAVE FM-1");
    snprintf(result.detail, sizeof(result.detail), "technical service observation");
    result.component_records_valid = true;
    result.component_count = 1;
    set_live_component(&result, 0, "flash.bin", 0);
    inspection_presenter::Model model = make_live_model(&result);

    static const char *const NAMES[] = {"Overview", "Integrity", "Contents", "Compatibility", "Technical"};
    for (uint8_t section = 0; section < inspector_ui::SECTION_COUNT; ++section) {
        CHECK(strcmp(inspector_ui::section_name(static_cast<inspector_ui::Section>(section)),
                     NAMES[section]) == 0);
        CHECK(inspector_ui::section_row_count(model, static_cast<inspector_ui::Section>(section)) > 0);
    }
    inspection_presenter::Row row;
    CHECK(find_section_row(model, inspector_ui::SECTION_OVERVIEW, "Result", &row));
    CHECK(strcmp(row.value, "UNRECOGNISED FIRMWARE") == 0);
    CHECK(find_section_row(model, inspector_ui::SECTION_COMPATIBILITY, "FM-1 compatibility", &row));
    CHECK(strstr(row.value, "UNKNOWN") != nullptr);
    CHECK(find_section_row(model, inspector_ui::SECTION_COMPATIBILITY, "Install authority", &row));
    CHECK(strcmp(row.value, "NONE") == 0);
    CHECK(inspector_ui::section_row_opens_components(model, inspector_ui::SECTION_CONTENTS, 1));

    uint8_t legacy_count = 0;
    for (uint8_t section = 0; section < inspection_presenter::SECTION_COUNT; ++section)
        legacy_count = static_cast<uint8_t>(legacy_count + inspection_presenter::row_count(
            model, static_cast<inspection_presenter::Section>(section)));
    CHECK(inspector_ui::section_row_count(model, inspector_ui::SECTION_TECHNICAL) == legacy_count);
    CHECK(find_section_row(model, inspector_ui::SECTION_TECHNICAL, "Error offset", &row));
    CHECK(strstr(row.value, "ABCDEF01") != nullptr);
    CHECK(find_section_row(model, inspector_ui::SECTION_TECHNICAL, "Container identity", &row));
    CHECK(strcmp(row.value, "M-VAVE FM-1") == 0);
    return true;
}

void open_live_component_detail(inspector_ui::LiveState *state,
                                const inspection_presenter::Model &model,
                                uint8_t component = 0) {
    open_live_parts(state, model);
    inspector_ui::live_transition(state, &model, inspector_ui::INPUT_DOWN);
    inspector_ui::live_transition(state, &model, inspector_ui::INPUT_ENTER);
    while (state->component_selection < component) {
        inspector_ui::live_transition(state, &model, inspector_ui::INPUT_DOWN);
    }
    inspector_ui::live_transition(state, &model, inspector_ui::INPUT_ENTER);
}

uint16_t component_field_line_count(const inspector_ui::LiveState &state,
                                    const inspection_presenter::Model &model) {
    inspection_presenter::Row row;
    if (inspector_ui::live_selected_component_detail_row(state, &model, &row) !=
        inspection_presenter::COMPONENT_ACCESS_OK) {
        return 0;
    }
    return static_cast<uint16_t>(
        1u + inspector_ui::wrapped_text_line_count(inspector_fonts::Barlow15, row.value, 222) +
        (row.truncated ? 1u : 0u));
}

bool live_workflow_lifecycle() {
    inspection::Result result;
    result.status = inspection::STATUS_COMPLETE;
    result.outcome = inspection::OUTCOME_UNKNOWN;
    result.file_size = 123;
    inspection_presenter::Model model = make_live_model(&result);
    inspector_ui::LiveState state = inspector_ui::initial_live_state();
    CHECK(state.view == inspector_ui::LIVE_METADATA);
    CHECK(inspector_ui::live_transition(&state, nullptr, inspector_ui::INPUT_ENTER) ==
          inspector_ui::LIVE_EFFECT_START_INSPECTION);
    CHECK(state.view == inspector_ui::LIVE_RUNNING);
    CHECK(inspector_ui::live_transition(&state, nullptr, inspector_ui::INPUT_ESCAPE) ==
          inspector_ui::LIVE_EFFECT_REQUEST_CANCEL);
    inspector_ui::live_inspection_finished(&state, result);
    CHECK(state.view == inspector_ui::LIVE_RESULTS);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_ESCAPE) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.view == inspector_ui::LIVE_METADATA);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_ESCAPE) ==
          inspector_ui::LIVE_EFFECT_BACK_TO_BROWSER);
    return true;
}

bool live_results_navigation_and_detail() {
    inspection::Result result;
    result.status = inspection::STATUS_COMPLETE;
    result.outcome = inspection::OUTCOME_EXACT_REGISTERED_RELEASE;
    result.detection = inspection::DETECTION_FWSC;
    result.structure = inspection::STRUCTURE_VALID;
    result.integrity = inspection::INTEGRITY_VERIFIED;
    result.confidence = inspection::CONFIDENCE_EXACT_HASH;
    result.file_size = 4096;
    snprintf(result.family_id, sizeof(result.family_id), "FELUCCA");
    snprintf(result.profile_id, sizeof(result.profile_id), "felucca.1.8.2");
    snprintf(result.release_id, sizeof(result.release_id), "1.8.2");
    inspection_presenter::Model model = make_live_model(&result);
    inspector_ui::LiveState state = inspector_ui::initial_live_state();
    inspector_ui::live_inspection_finished(&state, result);
    for (int i = 0; i < 16; ++i) inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_DOWN);
    const uint8_t count = inspector_ui::section_row_count(model, inspector_ui::SECTION_OVERVIEW);
    CHECK(inspector_ui::live_selected_row(state) == count - 1);
    CHECK(inspector_ui::live_first_visible_row(state) == count - inspector_ui::BROWSER_VISIBLE_ROWS);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_RIGHT) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.section == inspector_ui::SECTION_INTEGRITY);
    inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_DOWN);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_LEFT) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.section == inspector_ui::SECTION_OVERVIEW);
    CHECK(inspector_ui::live_selected_row(state) == count - 1);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_ENTER) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.view == inspector_ui::LIVE_ROW_DETAIL);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_DOWN, 7) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.detail_scroll == 1);
    for (int i = 0; i < 8; ++i) inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_DOWN, 7);
    CHECK(state.detail_scroll == 3);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_ESCAPE, 7) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.view == inspector_ui::LIVE_RESULTS);
    CHECK(state.section == inspector_ui::SECTION_OVERVIEW);
    return true;
}

bool live_failure_cancel_and_repeat_reset() {
    inspector_ui::LiveState state = inspector_ui::initial_live_state();
    inspection::Result failed;
    failed.status = inspection::STATUS_FAILED;
    failed.outcome = inspection::OUTCOME_CORRUPTED;
    failed.error = inspection::ERROR_INTEGRITY_FAILED;
    snprintf(failed.family_id, sizeof(failed.family_id), "STALE");
    inspector_ui::live_inspection_finished(&state, failed);
    CHECK(state.view == inspector_ui::LIVE_FAILURE);
    inspection_presenter::Model failed_model = make_live_model(&failed);
    CHECK(inspector_ui::live_transition(&state, &failed_model, inspector_ui::INPUT_ENTER) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.view == inspector_ui::LIVE_RESULTS);
    CHECK(state.selection[0] == 0 && state.first_visible[0] == 0);

    inspection::Result cancelled;
    cancelled.status = inspection::STATUS_CANCELLED;
    cancelled.outcome = inspection::OUTCOME_CANCELLED;
    cancelled.error = inspection::ERROR_CANCELLED;
    cancelled.cancelled = true;
    inspector_ui::live_inspection_finished(&state, cancelled);
    CHECK(state.view == inspector_ui::LIVE_CANCELLED);
    CHECK(state.section == inspector_ui::SECTION_OVERVIEW);
    CHECK(state.selection[0] == 0 && state.first_visible[0] == 0);
    CHECK(inspector_ui::live_transition(&state, nullptr, inspector_ui::INPUT_ESCAPE) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.view == inspector_ui::LIVE_METADATA);
    return true;
}

bool live_component_browser_entry_and_unavailable() {
    inspection::Result result;
    result.status = inspection::STATUS_COMPLETE;
    result.outcome = inspection::OUTCOME_UNKNOWN;
    result.detection = inspection::DETECTION_FWSC;
    result.structure = inspection::STRUCTURE_VALID;
    result.integrity = inspection::INTEGRITY_VERIFIED;
    result.component_records_valid = true;
    result.component_count = 1;
    set_live_component(&result, 0, "single.bin", 77, 9);
    inspection_presenter::Model model = make_live_model(&result);
    inspector_ui::LiveState state = inspector_ui::initial_live_state();
    inspector_ui::live_inspection_finished(&state, result);
    open_live_parts(&state, model);
    CHECK(state.section == inspector_ui::SECTION_CONTENTS);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_DOWN) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(inspector_ui::live_selected_row(state) == 1);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_ENTER) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.view == inspector_ui::LIVE_COMPONENT_LIST);
    CHECK(state.component_selection == 0);
    CHECK(state.component_first_visible == 0);

    inspection::Result unavailable = result;
    unavailable.component_records_valid = false;
    inspection_presenter::Model unavailable_model = make_live_model(&unavailable);
    inspector_ui::LiveState unavailable_state = inspector_ui::initial_live_state();
    inspector_ui::live_inspection_finished(&unavailable_state, unavailable);
    open_live_parts(&unavailable_state, unavailable_model);
    inspector_ui::live_transition(&unavailable_state, &unavailable_model, inspector_ui::INPUT_DOWN);
    CHECK(inspector_ui::live_transition(&unavailable_state, &unavailable_model, inspector_ui::INPUT_ENTER) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(unavailable_state.view == inspector_ui::LIVE_ROW_DETAIL);
    CHECK(inspection_presenter::component_list_count(unavailable_model) == 0);
    return true;
}

bool live_component_list_navigation_and_scrolling() {
    inspection::Result result;
    result.status = inspection::STATUS_COMPLETE;
    result.outcome = inspection::OUTCOME_UNKNOWN;
    result.detection = inspection::DETECTION_FWSC;
    result.structure = inspection::STRUCTURE_VALID;
    result.integrity = inspection::INTEGRITY_VERIFIED;
    result.component_records_valid = true;
    result.component_count = fw::MAX_COMPONENTS;
    for (uint8_t i = 0; i < fw::MAX_COMPONENTS; ++i) {
        char name[17];
        snprintf(name, sizeof(name), "part%02u.bin", static_cast<unsigned>(i));
        set_live_component(&result, i, name, static_cast<uint16_t>(200 + i), i);
    }
    inspection_presenter::Model model = make_live_model(&result);
    inspector_ui::LiveState state = inspector_ui::initial_live_state();
    inspector_ui::live_inspection_finished(&state, result);
    open_live_parts(&state, model);
    inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_DOWN);
    inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_ENTER);
    CHECK(state.view == inspector_ui::LIVE_COMPONENT_LIST);
    for (uint8_t i = 0; i < 4; ++i) {
        CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_UP) ==
              inspector_ui::LIVE_EFFECT_NONE);
    }
    for (uint8_t i = 1; i < fw::MAX_COMPONENTS; ++i) {
        CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_DOWN) ==
              inspector_ui::LIVE_EFFECT_REDRAW);
    }
    CHECK(state.component_selection == fw::MAX_COMPONENTS - 1);
    CHECK(state.component_first_visible == fw::MAX_COMPONENTS - inspector_ui::BROWSER_VISIBLE_ROWS);
    for (uint8_t i = 0; i < 4; ++i) {
        CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_DOWN) ==
              inspector_ui::LIVE_EFFECT_NONE);
    }
    CHECK(state.component_detail_selection == 0);
    CHECK(state.component_detail_scroll == 0);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_LEFT) ==
          inspector_ui::LIVE_EFFECT_NONE);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_RIGHT) ==
          inspector_ui::LIVE_EFFECT_NONE);
    inspection_presenter::Row row;
    CHECK(inspection_presenter::component_list_row_at(model, state.component_selection, &row) ==
          inspection_presenter::COMPONENT_ACCESS_OK);
    CHECK(strcmp(row.label, "Component 32") == 0);
    CHECK(strstr(row.value, "part31.bin") != nullptr);
    return true;
}

bool live_component_detail_navigation_and_restore() {
    inspection::Result result;
    result.status = inspection::STATUS_FAILED;
    result.outcome = inspection::OUTCOME_UNSUPPORTED;
    result.detection = inspection::DETECTION_FWSC;
    result.structure = inspection::STRUCTURE_VALID;
    result.integrity = inspection::INTEGRITY_VERIFIED;
    result.error = inspection::ERROR_UNSUPPORTED_VARIANT;
    result.component_records_valid = true;
    result.component_count = 3;
    result.installation_authority = inspection::INSTALLATION_AUTHORITY_NONE;
    set_live_component(&result, 0, "duplicate.bin", 101, 5);
    set_live_component(&result, 1, "duplicate.bin", 101, 6);
    set_live_component(&result, 2, "type102.bin", 102, 7);
    inspection_presenter::Model model = make_live_model(&result);
    inspector_ui::LiveState state = inspector_ui::initial_live_state();
    inspector_ui::live_inspection_finished(&state, result);
    CHECK(state.view == inspector_ui::LIVE_FAILURE);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_ENTER) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.view == inspector_ui::LIVE_RESULTS);
    open_live_parts(&state, model);
    inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_DOWN);
    inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_ENTER);
    inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_DOWN);
    CHECK(state.component_selection == 1);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_ENTER) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.view == inspector_ui::LIVE_COMPONENT_DETAIL);
    const uint8_t detail_count =
        inspection_presenter::component_detail_row_count(model, state.component_selection);
    CHECK(detail_count == 12);
    const uint8_t maximum_detail_scroll =
        detail_count > inspector_ui::DETAIL_VISIBLE_LINES
            ? static_cast<uint8_t>(detail_count - inspector_ui::DETAIL_VISIBLE_LINES)
            : 0;
    for (uint8_t i = 0; i < 4; ++i) {
        CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_UP) ==
              inspector_ui::LIVE_EFFECT_NONE);
    }
    for (uint8_t i = 0; i < 10; ++i) {
        inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_DOWN);
    }
    CHECK(state.component_detail_selection == 10);
    CHECK(state.component_detail_scroll ==
          state.component_detail_selection - inspector_ui::DETAIL_VISIBLE_LINES + 1);
    inspection_presenter::Row meaning;
    CHECK(inspection_presenter::component_detail_row_at(model, state.component_selection, 10, &meaning) ==
          inspection_presenter::COMPONENT_ACCESS_OK);
    CHECK(strcmp(meaning.value, "OPAQUE; BYTES PRESERVED") == 0);
    CHECK(strstr(meaning.value, "destination") == nullptr);
    CHECK(result.installation_authority == inspection::INSTALLATION_AUTHORITY_NONE);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_DOWN) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.component_detail_selection == detail_count - 1);
    CHECK(state.component_detail_scroll == maximum_detail_scroll);
    inspection_presenter::Row direct_flash;
    CHECK(inspector_ui::live_selected_component_detail_row(state, &model, &direct_flash) ==
          inspection_presenter::COMPONENT_ACCESS_OK);
    CHECK(strcmp(direct_flash.label, "Direct flash") == 0);
    CHECK(strcmp(direct_flash.value, "UNSUPPORTED") == 0);
    for (uint8_t i = 0; i < 3; ++i) {
        CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_DOWN) ==
              inspector_ui::LIVE_EFFECT_NONE);
    }
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_LEFT) ==
          inspector_ui::LIVE_EFFECT_NONE);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_RIGHT) ==
          inspector_ui::LIVE_EFFECT_NONE);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_ESCAPE) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.view == inspector_ui::LIVE_COMPONENT_LIST);
    CHECK(state.component_selection == 1);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_DOWN) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.component_selection == 2);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_ENTER) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    inspection_presenter::Row type102;
    CHECK(inspection_presenter::component_detail_row_at(model, state.component_selection, 3, &type102) ==
          inspection_presenter::COMPONENT_ACCESS_OK);
    CHECK(strcmp(type102.value, "102") == 0);
    CHECK(inspection_presenter::component_detail_row_at(model, state.component_selection, 10, &type102) ==
          inspection_presenter::COMPONENT_ACCESS_OK);
    CHECK(strcmp(type102.value, "OPAQUE; BYTES PRESERVED") == 0);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_ESCAPE) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.view == inspector_ui::LIVE_COMPONENT_LIST);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_ESCAPE) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.view == inspector_ui::LIVE_RESULTS);
    CHECK(state.section == inspector_ui::SECTION_CONTENTS);
    CHECK(inspector_ui::live_selected_row(state) == 1);
    return true;
}

bool live_component_fields_expand_and_restore() {
    inspection::Result result;
    result.status = inspection::STATUS_COMPLETE;
    result.outcome = inspection::OUTCOME_UNKNOWN;
    result.detection = inspection::DETECTION_FWSC;
    result.structure = inspection::STRUCTURE_VALID;
    result.integrity = inspection::INTEGRITY_VERIFIED;
    result.component_records_valid = true;
    result.component_count = 2;
    result.installation_authority = inspection::INSTALLATION_AUTHORITY_NONE;
    set_live_component(&result, 0, "ABCDEFGHIJKLMNOP", UINT16_MAX, UINT16_MAX);
    result.components[0].logical_offset = UINT32_MAX;
    result.components[0].payload_length = UINT32_MAX;
    result.components[0].declared_crc16 = 0;
    result.components[0].calculated_crc16 = UINT16_MAX;
    result.components[0].crc_verified = true;
    set_live_component(&result, 1, "second.bin", 7, 1);
    inspection_presenter::Model model = make_live_model(&result);
    inspector_ui::LiveState state = inspector_ui::initial_live_state();
    inspector_ui::live_inspection_finished(&state, result);
    open_live_component_detail(&state, model, 0);
    CHECK(state.view == inspector_ui::LIVE_COMPONENT_DETAIL);

    static const char *const EXPECTED_LABELS[] = {
        "Component", "Table ordinal", "Declared index", "Declared type", "Declared name",
        "Logical UFW offset", "Payload length", "Declared CRC16", "Calculated CRC16", "CRC verification",
        "Inspector handling", "Direct flash",
    };
    static const char *const EXPECTED_VALUES[] = {
        "1 of 2", "0 (zero-based)", "65535", "65535", "ABCDEFGHIJKLMNOP",
        "0xFFFFFFFF (4294967295)", "0xFFFFFFFF (4294967295 B)", "0x0000", "0xFFFF",
        "VERIFIED", "OPAQUE; BYTES PRESERVED", "UNSUPPORTED",
    };
    const uint8_t detail_count =
        inspection_presenter::component_detail_row_count(model, state.component_selection);
    CHECK(detail_count == sizeof EXPECTED_LABELS / sizeof EXPECTED_LABELS[0]);
    CHECK(detail_count == sizeof EXPECTED_VALUES / sizeof EXPECTED_VALUES[0]);

    for (uint8_t field = 0; field < detail_count; ++field) {
        CHECK(state.component_detail_selection == field);
        inspection_presenter::Row row;
        CHECK(inspector_ui::live_selected_component_detail_row(state, &model, &row) ==
              inspection_presenter::COMPONENT_ACCESS_OK);
        CHECK(strcmp(row.label, EXPECTED_LABELS[field]) == 0);
        CHECK(strcmp(row.value, EXPECTED_VALUES[field]) == 0);
        const uint16_t line_count = component_field_line_count(state, model);
        CHECK(line_count >= 2);
        CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_ENTER, line_count) ==
              inspector_ui::LIVE_EFFECT_REDRAW);
        CHECK(state.view == inspector_ui::LIVE_COMPONENT_FIELD_DETAIL);
        CHECK(state.component_selection == 0);
        CHECK(state.component_detail_selection == field);
        CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_ENTER, line_count) ==
              inspector_ui::LIVE_EFFECT_NONE);
        CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_LEFT, line_count) ==
              inspector_ui::LIVE_EFFECT_NONE);
        CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_RIGHT, line_count) ==
              inspector_ui::LIVE_EFFECT_NONE);
        CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_ESCAPE, line_count) ==
              inspector_ui::LIVE_EFFECT_REDRAW);
        CHECK(state.view == inspector_ui::LIVE_COMPONENT_DETAIL);
        CHECK(state.component_selection == 0);
        CHECK(state.component_detail_selection == field);
        if (field + 1 < detail_count) {
            CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_DOWN) ==
                  inspector_ui::LIVE_EFFECT_REDRAW);
        }
    }
    CHECK(state.component_detail_scroll == detail_count - inspector_ui::DETAIL_VISIBLE_LINES);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_ESCAPE) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.view == inspector_ui::LIVE_COMPONENT_LIST);
    CHECK(state.component_selection == 0);
    CHECK(state.component_first_visible == 0);
    CHECK(result.installation_authority == inspection::INSTALLATION_AUTHORITY_NONE);
    return true;
}

bool live_component_field_wrapping_and_scroll_bounds() {
    inspection::Result result;
    result.status = inspection::STATUS_COMPLETE;
    result.component_records_valid = true;
    result.component_count = 1;
    set_live_component(&result, 0, "ABCDEFGHIJKLMNOP", 101, UINT16_MAX);
    inspection_presenter::Model model = make_live_model(&result);
    inspector_ui::LiveState state = inspector_ui::initial_live_state();
    inspector_ui::live_inspection_finished(&state, result);
    open_live_component_detail(&state, model);
    for (uint8_t i = 0; i < 10; ++i) {
        inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_DOWN);
    }
    inspection_presenter::Row meaning;
    CHECK(inspector_ui::live_selected_component_detail_row(state, &model, &meaning) ==
          inspection_presenter::COMPONENT_ACCESS_OK);
    CHECK(strcmp(meaning.value, "OPAQUE; BYTES PRESERVED") == 0);
    CHECK(strstr(meaning.value, "PRESERVED") != nullptr);

    static const char LONG_BOUNDED_TEXT[] =
        "COMPONENT FIELD CONTENT REMAINS AVAILABLE WITHOUT OVERVIEW ELLIPSIS AND WRAPS USING THE SAME "
        "MEASURED BARLOW WIDTH AS THE PHYSICAL 240 BY 135 DISPLAY DETAIL VIEW WHILE PRESERVING COMPLETE "
        "PRESENTER WORDING EMPHASIS NUMERIC EXTREMES CRC STATUS INSTALLATION LIMITATIONS AND SAFE BOUNDED "
        "WHOLE LINE SCROLLING THROUGH THE FINAL AVAILABLE CHARACTER";
    const uint16_t wrapped_count = inspector_ui::wrapped_text_line_count(
        inspector_fonts::Barlow15, LONG_BOUNDED_TEXT, 222);
    CHECK(wrapped_count > inspector_ui::DETAIL_VISIBLE_LINES);
    char first_line[48];
    char last_line[48];
    CHECK(inspector_ui::wrapped_text_line_at(inspector_fonts::Barlow15, LONG_BOUNDED_TEXT, 222, 0,
                                             first_line, sizeof first_line));
    CHECK(inspector_ui::wrapped_text_line_at(inspector_fonts::Barlow15, LONG_BOUNDED_TEXT, 222,
                                             wrapped_count - 1, last_line, sizeof last_line));
    CHECK(first_line[0] != 0 && last_line[0] != 0);

    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_ENTER, 7) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.view == inspector_ui::LIVE_COMPONENT_FIELD_DETAIL);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_UP, 7) ==
          inspector_ui::LIVE_EFFECT_NONE);
    for (uint8_t i = 0; i < 8; ++i) {
        inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_DOWN, 7);
    }
    CHECK(state.detail_scroll == 3);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_DOWN, 7) ==
          inspector_ui::LIVE_EFFECT_NONE);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_ESCAPE, 7) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.view == inspector_ui::LIVE_COMPONENT_DETAIL);
    CHECK(state.component_detail_selection == 10);
    CHECK(state.component_detail_scroll == 7);
    return true;
}

bool live_component_field_invalid_state_fails_closed() {
    inspection::Result result;
    result.status = inspection::STATUS_COMPLETE;
    result.component_records_valid = true;
    result.component_count = 1;
    set_live_component(&result, 0, "safe.bin", 77);
    inspection_presenter::Model model = make_live_model(&result);

    inspector_ui::LiveState state = inspector_ui::initial_live_state();
    state.view = inspector_ui::LIVE_COMPONENT_FIELD_DETAIL;
    state.component_selection = 0;
    state.component_detail_selection = UINT8_MAX;
    state.detail_scroll = UINT16_MAX;
    const uint8_t detail_count = inspection_presenter::component_detail_row_count(model, 0);
    const uint8_t maximum_detail_scroll =
        detail_count > inspector_ui::DETAIL_VISIBLE_LINES
            ? static_cast<uint8_t>(detail_count - inspector_ui::DETAIL_VISIBLE_LINES)
            : 0;
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_LEFT, 7) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.view == inspector_ui::LIVE_COMPONENT_DETAIL);
    CHECK(state.component_selection == 0);
    CHECK(state.component_detail_selection == detail_count - 1);
    CHECK(state.component_detail_scroll == maximum_detail_scroll);
    CHECK(state.detail_scroll == 0);

    state.view = inspector_ui::LIVE_COMPONENT_FIELD_DETAIL;
    state.component_selection = UINT8_MAX;
    state.component_detail_selection = 4;
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_RIGHT, 2) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.view == inspector_ui::LIVE_COMPONENT_DETAIL);
    CHECK(state.component_selection == 0);
    CHECK(state.component_detail_selection == 4);

    inspection::Result unavailable = result;
    unavailable.component_records_valid = false;
    inspection_presenter::Model unavailable_model = make_live_model(&unavailable);
    state.view = inspector_ui::LIVE_COMPONENT_FIELD_DETAIL;
    state.component_detail_selection = 4;
    CHECK(inspector_ui::live_transition(&state, &unavailable_model, inspector_ui::INPUT_DOWN, 2) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.view == inspector_ui::LIVE_RESULTS);
    CHECK(state.section == inspector_ui::SECTION_CONTENTS);
    CHECK(state.component_selection == 0);
    CHECK(state.component_detail_selection == 0);
    CHECK(state.component_detail_scroll == 0);
    CHECK(state.detail_scroll == 0);

    state.view = inspector_ui::LIVE_COMPONENT_FIELD_DETAIL;
    state.component_selection = 0;
    state.component_detail_selection = 4;
    CHECK(inspector_ui::live_transition(&state, nullptr, inspector_ui::INPUT_ESCAPE, 2) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.view == inspector_ui::LIVE_METADATA);
    CHECK(state.component_selection == 0);
    CHECK(state.component_detail_selection == 0);
    CHECK(state.detail_scroll == 0);

    inspection_presenter::Row row;
    CHECK(inspector_ui::live_selected_component_detail_row(state, nullptr, &row) ==
          inspection_presenter::COMPONENT_ACCESS_RECORDS_UNAVAILABLE);
    CHECK(row.label[0] == 0 && row.value[0] == 0);
    return true;
}

bool live_component_reset_and_invalid_recovery() {
    inspection::Result result;
    result.status = inspection::STATUS_COMPLETE;
    result.component_records_valid = true;
    result.component_count = 2;
    set_live_component(&result, 0, "old-one.bin", 7);
    set_live_component(&result, 1, "old-two.bin", 8);
    inspection_presenter::Model model = make_live_model(&result);
    inspector_ui::LiveState state = inspector_ui::initial_live_state();
    inspector_ui::live_inspection_finished(&state, result);
    open_live_parts(&state, model);
    inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_DOWN);
    inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_ENTER);
    inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_DOWN);
    inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_ENTER);
    state.component_detail_scroll = 5;

    inspection::Result replacement;
    replacement.status = inspection::STATUS_COMPLETE;
    replacement.component_records_valid = false;
    inspection_presenter::Model replacement_model = make_live_model(&replacement);
    CHECK(inspector_ui::live_transition(&state, &replacement_model, inspector_ui::INPUT_DOWN) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.view == inspector_ui::LIVE_RESULTS);
    CHECK(state.section == inspector_ui::SECTION_CONTENTS);
    CHECK(state.component_selection == 0);
    CHECK(state.component_first_visible == 0);
    CHECK(state.component_detail_selection == 0);
    CHECK(state.component_detail_scroll == 0);

    state.component_selection = 9;
    state.component_first_visible = 8;
    state.component_detail_scroll = 7;
    inspection::Result failed;
    failed.status = inspection::STATUS_FAILED;
    failed.error = inspection::ERROR_INTEGRITY_FAILED;
    inspector_ui::live_inspection_finished(&state, failed);
    CHECK(state.view == inspector_ui::LIVE_FAILURE);
    CHECK(state.component_selection == 0 && state.component_first_visible == 0);
    CHECK(state.component_detail_selection == 0);
    CHECK(state.component_detail_scroll == 0);

    state.component_selection = 4;
    inspection::Result cancelled;
    cancelled.status = inspection::STATUS_CANCELLED;
    cancelled.error = inspection::ERROR_CANCELLED;
    inspector_ui::live_inspection_finished(&state, cancelled);
    CHECK(state.view == inspector_ui::LIVE_CANCELLED);
    CHECK(state.component_selection == 0 && state.component_first_visible == 0);
    CHECK(state.component_detail_selection == 0);
    CHECK(state.component_detail_scroll == 0);
    CHECK(inspection_presenter::component_list_count(replacement_model) == 0);

    inspection::Result invalid_count;
    invalid_count.status = inspection::STATUS_COMPLETE;
    invalid_count.component_records_valid = true;
    invalid_count.component_count = fw::MAX_COMPONENTS + 1;
    inspection_presenter::Model invalid_model = make_live_model(&invalid_count);
    state.view = inspector_ui::LIVE_COMPONENT_LIST;
    state.section = inspector_ui::SECTION_CONTENTS;
    state.component_selection = 31;
    CHECK(inspector_ui::live_transition(&state, &invalid_model, inspector_ui::INPUT_DOWN) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.view == inspector_ui::LIVE_RESULTS);
    CHECK(state.component_selection == 0 && state.component_first_visible == 0);
    return true;
}

bool live_component_replacement_lifecycle_matrix() {
    inspection::Result valid;
    valid.status = inspection::STATUS_COMPLETE;
    valid.component_records_valid = true;
    valid.component_count = 2;
    set_live_component(&valid, 0, "first.bin", 7);
    set_live_component(&valid, 1, "second.bin", 8);
    inspection_presenter::Model valid_model = make_live_model(&valid);

    struct Replacement {
        inspection::InspectionStatus status;
        inspection::Outcome outcome;
        inspection::ErrorCategory error;
        inspector_ui::LiveView expected_view;
    };
    const Replacement replacements[] = {
        {inspection::STATUS_COMPLETE, inspection::OUTCOME_UNKNOWN, inspection::ERROR_NONE,
         inspector_ui::LIVE_RESULTS},
        {inspection::STATUS_CANCELLED, inspection::OUTCOME_CANCELLED, inspection::ERROR_CANCELLED,
         inspector_ui::LIVE_CANCELLED},
        {inspection::STATUS_FAILED, inspection::OUTCOME_MALFORMED, inspection::ERROR_MALFORMED_HEADER,
         inspector_ui::LIVE_FAILURE},
        {inspection::STATUS_FAILED, inspection::OUTCOME_UNKNOWN, inspection::ERROR_READ_FAILED,
         inspector_ui::LIVE_FAILURE},
        {inspection::STATUS_FAILED, inspection::OUTCOME_UNSUPPORTED, inspection::ERROR_UNSUPPORTED_VARIANT,
         inspector_ui::LIVE_FAILURE},
    };

    for (const Replacement &replacement : replacements) {
        inspector_ui::LiveState state = inspector_ui::initial_live_state();
        inspector_ui::live_inspection_finished(&state, valid);
        open_live_parts(&state, valid_model);
        inspector_ui::live_transition(&state, &valid_model, inspector_ui::INPUT_DOWN);
        inspector_ui::live_transition(&state, &valid_model, inspector_ui::INPUT_ENTER);
        inspector_ui::live_transition(&state, &valid_model, inspector_ui::INPUT_DOWN);
        inspector_ui::live_transition(&state, &valid_model, inspector_ui::INPUT_ENTER);
        for (uint8_t i = 0; i < 10; ++i) {
            inspector_ui::live_transition(&state, &valid_model, inspector_ui::INPUT_DOWN);
        }
        CHECK(inspector_ui::live_transition(&state, &valid_model, inspector_ui::INPUT_ENTER,
                                            component_field_line_count(state, valid_model)) ==
              inspector_ui::LIVE_EFFECT_REDRAW);
        CHECK(state.view == inspector_ui::LIVE_COMPONENT_FIELD_DETAIL);

        inspection::Result next;
        next.status = replacement.status;
        next.outcome = replacement.outcome;
        next.error = replacement.error;
        inspector_ui::live_inspection_finished(&state, next);
        CHECK(state.view == replacement.expected_view);
        CHECK(state.section == inspector_ui::SECTION_OVERVIEW);
        CHECK(state.detail_return_view == inspector_ui::LIVE_RESULTS);
        CHECK(state.detail_scroll == 0);
        CHECK(state.component_selection == 0);
        CHECK(state.component_first_visible == 0);
        CHECK(state.component_detail_selection == 0);
        CHECK(state.component_detail_scroll == 0);

        inspection_presenter::Model next_model = make_live_model(&next);
        if (state.view == inspector_ui::LIVE_FAILURE || state.view == inspector_ui::LIVE_CANCELLED) {
            CHECK(inspector_ui::live_transition(&state, &next_model, inspector_ui::INPUT_ESCAPE) ==
                  inspector_ui::LIVE_EFFECT_REDRAW);
            CHECK(state.view == inspector_ui::LIVE_METADATA);
        } else {
            CHECK(inspector_ui::live_transition(&state, &next_model, inspector_ui::INPUT_ESCAPE) ==
                  inspector_ui::LIVE_EFFECT_REDRAW);
            CHECK(state.view == inspector_ui::LIVE_METADATA);
        }
    }

    inspector_ui::LiveState list_state = inspector_ui::initial_live_state();
    inspector_ui::live_inspection_finished(&list_state, valid);
    open_live_parts(&list_state, valid_model);
    inspector_ui::live_transition(&list_state, &valid_model, inspector_ui::INPUT_DOWN);
    inspector_ui::live_transition(&list_state, &valid_model, inspector_ui::INPUT_ENTER);
    inspector_ui::live_transition(&list_state, &valid_model, inspector_ui::INPUT_DOWN);
    CHECK(list_state.view == inspector_ui::LIVE_COMPONENT_LIST);
    inspection::Result list_replacement;
    list_replacement.status = inspection::STATUS_FAILED;
    list_replacement.outcome = inspection::OUTCOME_MALFORMED;
    list_replacement.error = inspection::ERROR_MALFORMED_HEADER;
    inspector_ui::live_inspection_finished(&list_state, list_replacement);
    CHECK(list_state.view == inspector_ui::LIVE_FAILURE);
    CHECK(list_state.component_selection == 0 && list_state.component_first_visible == 0);

    inspection::Result unsupported = valid;
    unsupported.status = inspection::STATUS_FAILED;
    unsupported.outcome = inspection::OUTCOME_UNSUPPORTED;
    unsupported.error = inspection::ERROR_UNSUPPORTED_VARIANT;
    unsupported.structure = inspection::STRUCTURE_VALID;
    unsupported.integrity = inspection::INTEGRITY_VERIFIED;
    set_live_component(&unsupported, 0, "type101.bin", 101);
    inspection_presenter::Model unsupported_model = make_live_model(&unsupported);
    inspector_ui::LiveState unsupported_state = inspector_ui::initial_live_state();
    inspector_ui::live_inspection_finished(&unsupported_state, unsupported);
    CHECK(inspector_ui::live_transition(&unsupported_state, &unsupported_model, inspector_ui::INPUT_ENTER) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    open_live_parts(&unsupported_state, unsupported_model);
    inspector_ui::live_transition(&unsupported_state, &unsupported_model, inspector_ui::INPUT_DOWN);
    inspector_ui::live_transition(&unsupported_state, &unsupported_model, inspector_ui::INPUT_ENTER);
    CHECK(unsupported_state.view == inspector_ui::LIVE_COMPONENT_LIST);
    inspection::Result after_unsupported;
    after_unsupported.status = inspection::STATUS_COMPLETE;
    after_unsupported.outcome = inspection::OUTCOME_UNKNOWN;
    inspector_ui::live_inspection_finished(&unsupported_state, after_unsupported);
    CHECK(unsupported_state.view == inspector_ui::LIVE_RESULTS);
    CHECK(unsupported_state.section == inspector_ui::SECTION_OVERVIEW);
    CHECK(unsupported_state.component_selection == 0 && unsupported_state.component_first_visible == 0);
    CHECK(unsupported_state.component_detail_selection == 0);
    CHECK(unsupported_state.component_detail_scroll == 0);
    return true;
}

bool live_malformed_state_recovers_safely() {
    inspection::Result result;
    result.status = inspection::STATUS_COMPLETE;
    result.component_records_valid = true;
    result.component_count = 1;
    set_live_component(&result, 0, "safe.bin", 77);
    inspection_presenter::Model model = make_live_model(&result);

    inspector_ui::LiveState state = inspector_ui::initial_live_state();
    state.view = static_cast<inspector_ui::LiveView>(255);
    state.detail_return_view = static_cast<inspector_ui::LiveView>(254);
    state.section = static_cast<inspector_ui::Section>(253);
    state.selection[0] = UINT8_MAX;
    state.first_visible[0] = UINT8_MAX;
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_NONE) ==
          inspector_ui::LIVE_EFFECT_NONE);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_DOWN) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.view == inspector_ui::LIVE_RESULTS);
    CHECK(state.detail_return_view == inspector_ui::LIVE_RESULTS);
    CHECK(state.section == inspector_ui::SECTION_OVERVIEW);
    CHECK(state.selection[0] < inspector_ui::section_row_count(model, inspector_ui::SECTION_OVERVIEW));

    state.view = inspector_ui::LIVE_COMPONENT_DETAIL;
    state.component_selection = UINT8_MAX;
    state.component_first_visible = UINT8_MAX;
    state.component_detail_selection = UINT8_MAX;
    state.component_detail_scroll = UINT8_MAX;
    const uint8_t detail_count = inspection_presenter::component_detail_row_count(model, 0);
    const uint8_t maximum_detail_scroll =
        detail_count > inspector_ui::DETAIL_VISIBLE_LINES
            ? static_cast<uint8_t>(detail_count - inspector_ui::DETAIL_VISIBLE_LINES)
            : 0;
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_LEFT) ==
          inspector_ui::LIVE_EFFECT_NONE);
    CHECK(state.view == inspector_ui::LIVE_COMPONENT_DETAIL);
    CHECK(state.component_selection == 0);
    CHECK(state.component_first_visible == 0);
    CHECK(state.component_detail_scroll == maximum_detail_scroll);
    CHECK(state.component_detail_selection == detail_count - 1);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_ENTER,
                                        component_field_line_count(state, model)) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.view == inspector_ui::LIVE_COMPONENT_FIELD_DETAIL);
    CHECK(inspector_ui::live_transition(&state, &model, inspector_ui::INPUT_ESCAPE,
                                        component_field_line_count(state, model)) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.view == inspector_ui::LIVE_COMPONENT_DETAIL);

    state.view = inspector_ui::LIVE_COMPONENT_DETAIL;
    state.component_selection = 9;
    state.component_first_visible = 8;
    state.component_detail_scroll = 7;
    CHECK(inspector_ui::live_transition(&state, nullptr, inspector_ui::INPUT_DOWN) ==
          inspector_ui::LIVE_EFFECT_REDRAW);
    CHECK(state.view == inspector_ui::LIVE_METADATA);
    CHECK(state.component_selection == 0);
    CHECK(state.component_first_visible == 0);
    CHECK(state.component_detail_selection == 0);
    CHECK(state.component_detail_scroll == 0);
    CHECK(inspector_ui::live_transition(&state, nullptr, inspector_ui::INPUT_ESCAPE) ==
          inspector_ui::LIVE_EFFECT_BACK_TO_BROWSER);
    return true;
}

bool live_component_long_and_duplicate_names_fit() {
    inspection::Result result;
    result.status = inspection::STATUS_COMPLETE;
    result.component_records_valid = true;
    result.component_count = 2;
    set_live_component(&result, 0, "ABCDEFGHIJKLMNOP", 88);
    set_live_component(&result, 1, "ABCDEFGHIJKLMNOP", 88);
    inspection_presenter::Model model = make_live_model(&result);
    inspection_presenter::Row first, second;
    CHECK(inspection_presenter::component_list_row_at(model, 0, &first) ==
          inspection_presenter::COMPONENT_ACCESS_OK);
    CHECK(inspection_presenter::component_list_row_at(model, 1, &second) ==
          inspection_presenter::COMPONENT_ACCESS_OK);
    CHECK(strcmp(first.value, second.value) != 0);
    char fitted[48];
    CHECK(ui_type::ellipsize(inspector_fonts::Barlow15, first.value, 160, fitted, sizeof(fitted), 0));
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, fitted, 0) <= 160);
    CHECK(strcmp(fitted + strlen(fitted) - 3, "...") == 0);
    return true;
}

bool physical_arrow_mapping() {
    CHECK(ui_key::normalize_cardputer_arrow(true, ';') == ui_key::UP);
    CHECK(ui_key::normalize_cardputer_arrow(true, ',') == ui_key::LEFT);
    CHECK(ui_key::normalize_cardputer_arrow(true, '.') == ui_key::DOWN);
    CHECK(ui_key::normalize_cardputer_arrow(true, '/') == ui_key::RIGHT);
    CHECK(ui_key::normalize_cardputer_arrow(false, ';') == 0);
    CHECK(ui_key::normalize_cardputer_arrow(true, 'j') == 0);
    CHECK(inspector_ui::map_key(ui_key::UP) == inspector_ui::INPUT_UP);
    CHECK(inspector_ui::map_key(ui_key::DOWN) == inspector_ui::INPUT_DOWN);
    CHECK(inspector_ui::map_key(ui_key::LEFT) == inspector_ui::INPUT_LEFT);
    CHECK(inspector_ui::map_key(ui_key::RIGHT) == inspector_ui::INPUT_RIGHT);
    CHECK(inspector_ui::map_key(';') == inspector_ui::INPUT_UP);
    CHECK(inspector_ui::map_key('.') == inspector_ui::INPUT_DOWN);
    CHECK(inspector_ui::map_key(',') == inspector_ui::INPUT_LEFT);
    CHECK(inspector_ui::map_key('/') == inspector_ui::INPUT_RIGHT);
    CHECK(inspector_ui::map_key('\n') == inspector_ui::INPUT_ENTER);
    CHECK(inspector_ui::map_key(27) == inspector_ui::INPUT_ESCAPE);
    CHECK(inspector_ui::map_key('4') == inspector_ui::INPUT_ESCAPE);
    CHECK(inspector_ui::map_key('5') == inspector_ui::INPUT_DETAILS);
    CHECK(inspector_ui::map_key('6') == inspector_ui::INPUT_ENTER);
    CHECK(inspector_ui::map_key('j') == inspector_ui::INPUT_DOWN);
    CHECK(inspector_ui::map_key('k') == inspector_ui::INPUT_UP);
    CHECK(inspector_ui::map_key('x') == inspector_ui::INPUT_NONE);
    return true;
}

bool font_lookup_and_measurement() {
    const ui_type::Glyph *upper_a = ui_type::glyph(inspector_fonts::Barlow15, 'A');
    const ui_type::Glyph *lower_i = ui_type::glyph(inspector_fonts::Barlow15, 'i');
    CHECK(upper_a != nullptr);
    CHECK(lower_i != nullptr);
    CHECK(upper_a->advance > lower_i->advance);
    CHECK(ui_type::glyph(inspector_fonts::Barlow15, '\n') == nullptr);
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, "A", 0) == upper_a->advance);
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, "AA", 1) >= upper_a->advance * 2);
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, "AV", 0) <=
          ui_type::text_width(inspector_fonts::Barlow15, "A", 0) +
              ui_type::text_width(inspector_fonts::Barlow15, "V", 0));
    CHECK(inspector_fonts::Barlow15.line_height == 18);
    CHECK(inspector_fonts::Barlow18.line_height == 22);
    return true;
}

int glyph_region_coverage(const ui_type::Font &font, char character, int x0, int y0, int x1, int y1) {
    const ui_type::Glyph *item = ui_type::glyph(font, character);
    if (!item) return 0;
    int coverage = 0;
    for (int y = y0; y < y1 && y < item->height; ++y) {
        for (int x = x0; x < x1 && x < item->width; ++x) {
            if (x < 0 || y < 0) continue;
            const uint32_t pixel = static_cast<uint32_t>(y) * item->width + x;
            const uint8_t packed = font.bitmap[item->bitmap_offset + pixel / 2];
            coverage += pixel & 1 ? packed & 0x0F : packed >> 4;
        }
    }
    return coverage;
}

bool upright_asymmetric_glyphs(const ui_type::Font &font, const char *name) {
    const ui_type::Glyph *f = ui_type::glyph(font, 'F');
    const ui_type::Glyph *p = ui_type::glyph(font, 'P');
    const ui_type::Glyph *l = ui_type::glyph(font, 'L');
    CHECK(f != nullptr);
    CHECK(p != nullptr);
    CHECK(l != nullptr);

    const int f_upper = glyph_region_coverage(font, 'F', 2, 0, f->width, (f->height + 1) / 2);
    const int f_lower = glyph_region_coverage(font, 'F', 2, (f->height + 1) / 2, f->width, f->height);
    const int p_upper = glyph_region_coverage(font, 'P', 2, 0, p->width, (p->height + 1) / 2);
    const int p_lower = glyph_region_coverage(font, 'P', 2, (p->height + 1) / 2, p->width, p->height);
    const int l_top = glyph_region_coverage(font, 'L', 2, 0, l->width, 3);
    const int l_bottom = glyph_region_coverage(font, 'L', 2, l->height - 3, l->width, l->height);
    if (f_upper <= f_lower || p_upper <= p_lower || l_bottom <= l_top) {
        fprintf(stderr,
                "orientation diagnostic: font=%s F(right upper/lower)=%d/%d P(right upper/lower)=%d/%d "
                "L(right top/bottom)=%d/%d\n",
                name, f_upper, f_lower, p_upper, p_lower, l_top, l_bottom);
        return false;
    }
    return true;
}

bool font_bitmap_orientation() {
    CHECK(upright_asymmetric_glyphs(inspector_fonts::Barlow15, "Barlow15"));
    CHECK(upright_asymmetric_glyphs(inspector_fonts::Barlow18, "Barlow18"));
    return true;
}

bool rgb565_alpha_blending() {
    CHECK(ui_type::blend_rgb565(0xFFFF, 0x0000, 0) == 0x0000);
    CHECK(ui_type::blend_rgb565(0xFFFF, 0x0000, 15) == 0xFFFF);
    const uint16_t midpoint = ui_type::blend_rgb565(0xFFFF, 0x0000, 8);
    CHECK(midpoint != 0x0000);
    CHECK(midpoint != 0xFFFF);
    return true;
}

struct PixelCapture {
    int writes = 0;
    bool outside_clip = false;
    bool outside_surface = false;
    ui_type::Rect clip{};
    int16_t surface_width = 0;
    int16_t surface_height = 0;
};

void capture_pixel(void *context, int16_t x, int16_t y, uint16_t) {
    PixelCapture *capture = static_cast<PixelCapture *>(context);
    capture->writes++;
    if (x < capture->clip.x || y < capture->clip.y || x >= capture->clip.x + capture->clip.width ||
        y >= capture->clip.y + capture->clip.height) {
        capture->outside_clip = true;
    }
    if (x < 0 || y < 0 || x >= capture->surface_width || y >= capture->surface_height) capture->outside_surface = true;
}

bool renderer_clipping() {
    static constexpr int16_t SURFACE_W = 16;
    static constexpr int16_t SURFACE_H = 16;
    static constexpr int16_t TEXT_X = 0;
    static constexpr int16_t TEXT_Y = 0;
    static constexpr ui_type::Rect FULL_CLIP = {0, 0, SURFACE_W, SURFACE_H};
    static constexpr ui_type::Rect PARTIAL_CLIP = {3, 2, 8, 9};
    const ui_type::Glyph *glyph = ui_type::glyph(inspector_fonts::Barlow15, 'A');
    CHECK(glyph != nullptr);

    const int glyph_x = TEXT_X + glyph->x_offset;
    const int glyph_y = TEXT_Y + inspector_fonts::Barlow15.ascent + glyph->y_offset;
    int expected_full = 0;
    int expected_clipped = 0;
    for (uint8_t row = 0; row < glyph->height; ++row) {
        for (uint8_t column = 0; column < glyph->width; ++column) {
            const uint32_t pixel = static_cast<uint32_t>(row) * glyph->width + column;
            const uint8_t packed = inspector_fonts::Barlow15.bitmap[glyph->bitmap_offset + pixel / 2];
            const uint8_t coverage = pixel & 1 ? packed & 0x0F : packed >> 4;
            if (!coverage) continue;
            const int px = glyph_x + column;
            const int py = glyph_y + row;
            const bool inside_surface = px >= 0 && py >= 0 && px < SURFACE_W && py < SURFACE_H;
            const bool inside_partial = px >= PARTIAL_CLIP.x && py >= PARTIAL_CLIP.y &&
                                        px < PARTIAL_CLIP.x + PARTIAL_CLIP.width &&
                                        py < PARTIAL_CLIP.y + PARTIAL_CLIP.height;
            if (inside_surface) ++expected_full;
            if (inside_surface && inside_partial) ++expected_clipped;
        }
    }

    PixelCapture full = {0, false, false, FULL_CLIP, SURFACE_W, SURFACE_H};
    const ui_type::Surface full_surface = {SURFACE_W, SURFACE_H, &full, capture_pixel};
    ui_type::draw_text(full_surface, FULL_CLIP, inspector_fonts::Barlow15, TEXT_X, TEXT_Y, "A", 0xFFFF, 0x0000, 0);

    PixelCapture clipped = {0, false, false, PARTIAL_CLIP, SURFACE_W, SURFACE_H};
    const ui_type::Surface clipped_surface = {SURFACE_W, SURFACE_H, &clipped, capture_pixel};
    ui_type::draw_text(clipped_surface, PARTIAL_CLIP, inspector_fonts::Barlow15, TEXT_X, TEXT_Y, "A", 0xFFFF, 0x0000,
                       0);

    if (expected_full <= 0 || expected_clipped <= 0 || expected_clipped >= expected_full ||
        full.writes != expected_full || clipped.writes != expected_clipped || full.outside_clip || full.outside_surface ||
        clipped.outside_clip || clipped.outside_surface) {
        fprintf(stderr,
                "clipping diagnostic: glyph=A box=(%d,%d %ux%u) origin=(%d,%d) ascent=%u "
                "clip=(%d,%d %dx%d) surface=%dx%d expected_full=%d expected_clipped=%d "
                "full_writes=%d clipped_writes=%d "
                "full_outside_clip=%d full_outside_surface=%d clipped_outside_clip=%d clipped_outside_surface=%d\n",
                glyph_x, glyph_y, glyph->width, glyph->height, TEXT_X, TEXT_Y, inspector_fonts::Barlow15.ascent,
                PARTIAL_CLIP.x, PARTIAL_CLIP.y, PARTIAL_CLIP.width, PARTIAL_CLIP.height, SURFACE_W, SURFACE_H,
                expected_full, expected_clipped, full.writes, clipped.writes, full.outside_clip, full.outside_surface,
                clipped.outside_clip, clipped.outside_surface);
        return false;
    }
    return true;
}

bool measured_ellipsis() {
    char output[24];
    const int limit = ui_type::text_width(inspector_fonts::Barlow15, "TEST...", 0);
    CHECK(ui_type::ellipsize(inspector_fonts::Barlow15, "TEST_PACKAGE.fwsc", limit, output, sizeof output, 0));
    CHECK(strlen(output) >= 3);
    CHECK(strcmp(output + strlen(output) - 3, "...") == 0);
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, output, 0) <= limit);
    char short_output[16];
    CHECK(!ui_type::ellipsize(inspector_fonts::Barlow15, "FWSC", 200, short_output, sizeof short_output, 0));
    CHECK(strcmp(short_output, "FWSC") == 0);
    char bounded_output[8];
    CHECK(ui_type::ellipsize(inspector_fonts::Barlow15, "A_VERY_LONG_IDENTIFIER", 200, bounded_output,
                             sizeof bounded_output, 0));
    CHECK(strlen(bounded_output) < sizeof bounded_output);
    CHECK(strcmp(bounded_output + strlen(bounded_output) - 3, "...") == 0);
    return true;
}

bool inspector_text_fits_screen() {
    static const char *const TITLES[] = {
        "File Information", "Inspecting File", "Overview", "Integrity", "Contents",
        "Compatibility", "Technical", "FWSC Components", "Component Detail",
        "Component Field", "Inspection Cancelled", "Inspection Failed",
    };
    for (const char *title : TITLES)
        CHECK(ui_type::text_width(inspector_fonts::Barlow18, title, 0) <= 170);
    static const char *const ACTIONS[] = {"BACK", "DETAILS", "INSPECT", "CANCEL", "RESCAN", "OPEN"};
    for (const char *action : ACTIONS)
        CHECK(ui_type::text_width(inspector_fonts::Barlow15, action, 0) <= contextual_ui::ACTION_LABEL_MAX_WIDTH);
    CHECK(27 + inspector_ui::BROWSER_VISIBLE_ROWS * 20 <= contextual_ui::ACTION_Y);
    return true;
}

bool no_executable_actions() {
    CHECK(inspector_ui::executable_action_count() == 0);
    return true;
}

void run_test(const char *name, bool (*test)()) {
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
    run_test("browser categories and mixed extensions", browser_categories_and_mixed_extensions);
    run_test("browser selection scrolling and bounds", browser_selection_scrolling_and_bounds);
    run_test("browser empty and issue reports", browser_empty_and_issue_reports);
    run_test("browser restore selection after rescan", browser_restore_selection_after_rescan);
    run_test("independent category scans prevent FWSC displacement and page capacity",
             independent_category_scans_prevent_fwsc_displacement_and_page_capacity);
    run_test("category switching paging and cancel controls", category_switching_paging_and_cancel_controls);
    run_test("shared catalog views filter and dispatch", shared_catalog_views_filter_and_dispatch);
    run_test("metadata presentation", metadata_presentation);
    run_test("metadata wraps and scrolls without inaccessible text", metadata_wraps_and_scrolls_without_inaccessible_text);
    run_test("result classifications are distinct and truthful", result_classifications_are_distinct_and_truthful);
    run_test("modern sections preserve evidence and unknown compatibility", modern_sections_preserve_evidence_and_unknown_compatibility);
    run_test("live workflow lifecycle", live_workflow_lifecycle);
    run_test("live results navigation and detail", live_results_navigation_and_detail);
    run_test("live failure cancel and repeat reset", live_failure_cancel_and_repeat_reset);
    run_test("live component browser entry and unavailable", live_component_browser_entry_and_unavailable);
    run_test("live component list navigation and scrolling", live_component_list_navigation_and_scrolling);
    run_test("live component detail navigation and restore", live_component_detail_navigation_and_restore);
    run_test("live component fields expand and restore", live_component_fields_expand_and_restore);
    run_test("live component field wrapping and scroll bounds", live_component_field_wrapping_and_scroll_bounds);
    run_test("live component field invalid state fails closed", live_component_field_invalid_state_fails_closed);
    run_test("live component reset and invalid recovery", live_component_reset_and_invalid_recovery);
    run_test("live component replacement lifecycle matrix", live_component_replacement_lifecycle_matrix);
    run_test("live malformed state recovers safely", live_malformed_state_recovers_safely);
    run_test("live component long and duplicate names fit", live_component_long_and_duplicate_names_fit);
    run_test("physical arrow mapping", physical_arrow_mapping);
    run_test("font lookup and measurement", font_lookup_and_measurement);
    run_test("font bitmap orientation", font_bitmap_orientation);
    run_test("rgb565 alpha blending", rgb565_alpha_blending);
    run_test("renderer clipping", renderer_clipping);
    run_test("measured ellipsis", measured_ellipsis);
    run_test("inspector text fits screen", inspector_text_fits_screen);
    run_test("no executable actions", no_executable_actions);
    printf("sizeof(LiveState)=%zu\n", sizeof(inspector_ui::LiveState));
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}