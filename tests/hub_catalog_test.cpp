#include "sd_category_hints.h"
#include "hub_catalog.h"
#include "hub_availability.h"
#include "hub_browse_index.h"
#include "hub_sort.h"
#include "hub_cache_promotion.h"
#include "hub_cache_session.h"
#include "hub_cache_validation.h"

#include <stdio.h>
#include <string.h>

#include <fstream>
#include <algorithm>
#include <limits>
#include <map>
#include <string>
#include <vector>

namespace {

int passed;
int failed;

#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); return false; } } while (0)

struct ParseStats {
    uint32_t entries = 0;
    uint32_t normalized_bytes = 0;
    uint32_t stored_bytes = 0;
    uint32_t tag_only_without_asset_pkg = 0;
};

void append_bytes(std::vector<uint8_t> *output, const void *data, size_t length) {
    const uint8_t *bytes = static_cast<const uint8_t *>(data);
    output->insert(output->end(), bytes, bytes + length);
}

void append_string(std::vector<uint8_t> *output, const char *value) {
    if (!value || !value[0]) return;
    append_bytes(output, value, strlen(value) + 1);
}

bool cached_string_valid(const std::vector<uint8_t> &image,
                         const hub_catalog::Hub3Header &header, uint16_t offset) {
    if (offset == hub_catalog::NO_STRING) return true;
    if (offset >= header.strings_size) return false;
    const size_t base = hub_catalog::hub3_records_end(header);
    for (size_t index = base + offset; index < base + header.strings_size; ++index)
        if (image[index] == 0) return true;
    return false;
}

bool valid_hub3_image(const std::vector<uint8_t> &image) {
    if (image.size() < sizeof(hub_catalog::Hub3Header)) return false;
    hub_catalog::Hub3Header header{};
    memcpy(&header, image.data(), sizeof header);
    if (!hub_catalog::valid_hub3_header(header, static_cast<uint32_t>(image.size()))) return false;
    for (uint32_t index = 0; index < header.count; ++index) {
        hub_catalog::HubRecord record{};
        const size_t offset = sizeof header + index * sizeof record;
        memcpy(&record, image.data() + offset, sizeof record);
        if (!hub_catalog::valid_hub3_record(record, header.strings_size) ||
            !cached_string_valid(image, header, record.metadata.repo_offset) ||
            !cached_string_valid(image, header, record.metadata.tag_offset) ||
            !cached_string_valid(image, header, record.metadata.release_offset) ||
            !cached_string_valid(image, header, record.metadata.asset_pkg_offset)) return false;
    }
    return true;
}

bool build_fixture_hub3(std::vector<uint8_t> *image,
                        std::vector<hub_catalog::HubRecord> *records,
                        std::vector<uint8_t> *strings) {
    if (!image || !records || !strings) return false;
    std::ifstream input("tests/fixtures/fwh-catalog.json");
    if (!input.good()) return false;
    hub_catalog::Parser parser;
    parser.reset();
    char error[128] = {};
    std::string line;
    while (std::getline(input, line)) {
        hub_catalog::ParsedEntry entry;
        const hub_catalog::ConsumeResult result = parser.consume_line(
            line.c_str(), &entry, error, sizeof error);
        if (result == hub_catalog::CONSUME_ERROR) return false;
        if (result != hub_catalog::CONSUME_ENTRY) continue;
        if ((entry.record.metadata.flags & hub_catalog::META_RELEASE_PRESENT) &&
            hub_catalog::canonical_release(entry.repo, entry.tag, entry.release))
            entry.record.metadata.flags |= hub_catalog::META_RELEASE_DERIVED;
        if (strings->size() >= hub_catalog::NO_STRING ||
            !hub_catalog::assign_string_offsets(
                &entry, static_cast<uint16_t>(strings->size()), nullptr)) return false;
        append_string(strings, entry.repo);
        append_string(strings, entry.tag);
        if (!(entry.record.metadata.flags & hub_catalog::META_RELEASE_DERIVED))
            append_string(strings, entry.release);
        append_string(strings, entry.asset_pkg);
        records->push_back(entry.record);
    }
    if (!parser.finish(error, sizeof error) || records->empty() ||
        records->size() > hub_catalog::MAX_ENTRIES ||
        strings->size() >= hub_catalog::NO_STRING) return false;
    const hub_catalog::Hub3Header header{
        hub_catalog::HUB3_MAGIC, hub_catalog::HUB3_VERSION,
        sizeof(hub_catalog::Hub3Header), sizeof(hub_catalog::HubRecord),
        hub_catalog::MAX_ENTRIES, static_cast<uint32_t>(records->size()),
        static_cast<uint32_t>(strings->size()), hub_catalog::HUB3_COMPLETE, 0, 0};
    append_bytes(image, &header, sizeof header);
    append_bytes(image, records->data(), records->size() * sizeof((*records)[0]));
    append_bytes(image, strings->data(), strings->size());
    return true;
}

struct PromotionFile {
    bool valid = false;
    bool hub3 = false;
    int identity = 0;
};

struct PromotionFilesystem {
    std::map<std::string, PromotionFile> files;
    bool fail_install_rename = false;
    bool corrupt_after_install = false;

    bool valid_hub3(const char *path) {
        auto file = files.find(path);
        return file != files.end() && file->second.valid && file->second.hub3;
    }
    bool valid(const char *path) {
        auto file = files.find(path);
        return file != files.end() && file->second.valid;
    }
    bool exists(const char *path) { return files.count(path) != 0; }
    bool remove(const char *path) { return files.erase(path) != 0; }
    bool rename(const char *from, const char *to) {
        auto source = files.find(from);
        if (source == files.end() || files.count(to)) return false;
        if (fail_install_rename && strcmp(from, "/temp") == 0 &&
            strcmp(to, "/active") == 0) return false;
        PromotionFile moved = source->second;
        files.erase(source);
        if (corrupt_after_install && strcmp(from, "/temp") == 0 &&
            strcmp(to, "/active") == 0) moved.valid = false;
        files[to] = moved;
        return true;
    }
};

bool consume_lines(const char *const *lines, size_t count,
                   hub_catalog::ParsedEntry *last, ParseStats *stats = nullptr) {
    hub_catalog::Parser parser;
    parser.reset();
    char error[128] = {};
    for (size_t i = 0; i < count; ++i) {
        hub_catalog::ParsedEntry entry;
        const hub_catalog::ConsumeResult result = parser.consume_line(lines[i], &entry, error, sizeof error);
        if (result == hub_catalog::CONSUME_ERROR) {
            fprintf(stderr, "parser error: %s\n", error);
            return false;
        }
        if (result != hub_catalog::CONSUME_ENTRY) continue;
        if (last) *last = entry;
        if (!stats) continue;
        ++stats->entries;
        if (entry.record.metadata.flags & hub_catalog::META_RELEASE_PRESENT) {
            if (hub_catalog::canonical_release(entry.repo, entry.tag, entry.release))
                entry.record.metadata.flags |= hub_catalog::META_RELEASE_DERIVED;
        }
        stats->normalized_bytes += static_cast<uint32_t>(strlen(entry.repo) + strlen(entry.tag));
        if (!(entry.record.metadata.flags & hub_catalog::META_RELEASE_DERIVED))
            stats->normalized_bytes += static_cast<uint32_t>(strlen(entry.release));
        stats->normalized_bytes += static_cast<uint32_t>(strlen(entry.asset_pkg));
        stats->stored_bytes += static_cast<uint32_t>(hub_catalog::stored_string_bytes(entry));
        const bool tag_only = (entry.record.metadata.flags & hub_catalog::META_TAG_PRESENT) &&
                              !(entry.record.metadata.flags & hub_catalog::META_ASSET_VALID);
        if (tag_only && !(entry.record.metadata.flags & hub_catalog::META_ASSET_PKG_PRESENT))
            ++stats->tag_only_without_asset_pkg;
    }
    return parser.finish(error, sizeof error);
}

bool fixed_layout_and_memory_bounds() {
    CHECK(sizeof(hub_catalog::HubEntry) == 488);
    CHECK(sizeof(hub_catalog::HubMetadata) == 32);
    CHECK(sizeof(hub_catalog::HubRecord) == 520);
    CHECK(sizeof(hub_catalog::Hub3Header) == 32);
    CHECK(hub_catalog::MAX_ENTRIES == 1024);
    CHECK(hub_catalog::MAX_RAM_ENTRIES == 60);
    CHECK(hub_catalog::RAM_STRING_ARENA_SIZE == 6144);
    CHECK(hub_catalog::MAX_RAM_ENTRIES * sizeof(hub_catalog::HubRecord) == 31200);
    CHECK(hub_catalog::MAX_RAM_ENTRIES * sizeof(hub_catalog::HubRecord) +
              hub_catalog::RAM_STRING_ARENA_SIZE == 37344);
    CHECK(4001 + hub_catalog::MAX_RAM_ENTRIES * 4 <= hub_catalog::RAM_STRING_ARENA_SIZE);
    return true;
}

bool checked_asset_and_date_parsing() {
    uint64_t asset = 0;
    CHECK(hub_catalog::parse_asset_id("794766092 2026-11-26T07:27:49Z", &asset));
    CHECK(asset == 794766092ULL);
    CHECK(hub_catalog::parse_asset_id("4294967296 2026-01-01T00:00:00Z", &asset));
    CHECK(asset == 4294967296ULL);
    CHECK(hub_catalog::parse_asset_id("18446744073709551615 x", &asset));
    CHECK(asset == std::numeric_limits<uint64_t>::max());
    CHECK(!hub_catalog::parse_asset_id("18446744073709551616 x", &asset));
    CHECK(!hub_catalog::parse_asset_id("asset-123", &asset));

    uint16_t days = 0;
    uint32_t published = 0;
    CHECK(hub_catalog::parse_added_date("2026-10-08", &days));
    CHECK(!hub_catalog::parse_added_date("2026-02-29", &days));
    CHECK(hub_catalog::parse_published_time("2026-11-27T14:09:03Z", &published));
    CHECK(!hub_catalog::parse_published_time("2026-11-27T25:09:03Z", &published));
    return true;
}

bool actual_structure_ignores_nested_duplicates() {
    static const char *const LINES[] = {
        "{", " \"firmwares\": [", "  {",
        "   \"kind\": \"groove\",", "   \"name\": \"Top Level\",",
        "   \"author\": \"Maker\",", "   \"repo\": \"maker/top\",",
        "   \"what\": \"Top-level description\",", "   \"devices\": [",
        "    \"m-vave-fm-1\"", "   ],", "   \"added\": \"2026-10-08\",",
        "   \"fmhub\": {", "    \"data\": {", "     \"what\": \"Nested overwrite\",",
        "     \"kind\": \"drums\"", "    }", "   },", "   \"version\": \"1.0\",",
        "   \"published\": \"2026-11-27T14:09:03Z\",",
        "   \"pkg\": \"fw/top-1.0.fwsc\",", "   \"size\": 612919,",
        "   \"sha256\": \"3e37b14b43566baf3e0bf18e31266a504b63ec3b1e4d127e1138c5ec9ed4a386\",",
        "   \"release\": \"https://github.com/maker/top/releases/tag/v1.0\",",
        "   \"tag\": \"v1.0\",", "   \"provenance\": {",
        "    \"sha256\": \"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\",",
        "    \"repo\": \"attacker/nested\"", "   },",
        "   \"asset\": \"794766092 2026-11-26T07:27:49Z\",",
        "   \"installs\": 0,", "   \"installs7\": 0", "  }", " ]", "}",
    };
    hub_catalog::ParsedEntry entry;
    CHECK(consume_lines(LINES, sizeof LINES / sizeof LINES[0], &entry));
    CHECK(strcmp(entry.record.entry.name, "Top Level") == 0);
    CHECK(strcmp(entry.record.entry.kind, "groove") == 0);
    CHECK(strcmp(entry.record.entry.what, "Top-level description") == 0);
    CHECK(strcmp(entry.record.entry.sha256,
                 "3e37b14b43566baf3e0bf18e31266a504b63ec3b1e4d127e1138c5ec9ed4a386") == 0);
    CHECK(strcmp(entry.repo, "maker/top") == 0);
    CHECK(entry.record.metadata.asset_id == 794766092ULL);
    CHECK(entry.record.metadata.installs == 0);
    CHECK(entry.record.metadata.flags & hub_catalog::META_INSTALLS_PRESENT);
    CHECK(entry.record.metadata.flags & hub_catalog::META_INSTALLS7_PRESENT);
    return true;
}

bool filters_non_fm1_and_rejects_incomplete_updates() {
    static const char *const FILTERED[] = {
        "{", " \"firmwares\": [", "  {", "   \"name\": \"SMK only\",",
        "   \"devices\": [", "    \"m-vave-smk-37\"", "   ],",
        "   \"pkg\": \"fw/smk.fwsc\"", "  }", " ]", "}",
    };
    ParseStats stats;
    CHECK(consume_lines(FILTERED, sizeof FILTERED / sizeof FILTERED[0], nullptr, &stats));
    CHECK(stats.entries == 0);

    static const char *const INCOMPLETE[] = {
        "{", " \"firmwares\": [", "  {", "   \"name\": \"Broken\",",
        "   \"devices\": [", "    \"m-vave-fm-1\"", "   ],",
        "   \"pkg\": \"fw/broken.fwsc\",", "   \"size\": 10", "  }", " ]", "}",
    };
    hub_catalog::Parser parser;
    parser.reset();
    char error[128] = {};
    bool rejected = false;
    for (const char *line : INCOMPLETE) {
        hub_catalog::ParsedEntry entry;
        if (parser.consume_line(line, &entry, error, sizeof error) == hub_catalog::CONSUME_ERROR) {
            rejected = true;
            break;
        }
    }
    CHECK(rejected);
    CHECK(strstr(error, "Incomplete or malformed") != nullptr);

    static const char *const MALFORMED_PACKAGE[] = {
        "{", " \"firmwares\": [", "  {", "   \"name\": \"Bad package\",",
        "   \"devices\": [", "    \"m-vave-fm-1\"", "   ],",
        "   \"pkg\": 123,", "   \"size\": 10,",
        "   \"sha256\": \"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"",
        "  }", " ]", "}",
    };
    parser.reset();
    rejected = false;
    error[0] = 0;
    for (const char *line : MALFORMED_PACKAGE) {
        hub_catalog::ParsedEntry entry;
        if (parser.consume_line(line, &entry, error, sizeof error) == hub_catalog::CONSUME_ERROR) {
            rejected = true;
            break;
        }
    }
    CHECK(rejected);

    static const char *const INSTALLS_OVERFLOW_LINES[] = {
        "{", " \"firmwares\": [", "  {", "   \"name\": \"Overflow\",",
        "   \"devices\": [", "    \"m-vave-fm-1\"", "   ],",
        "   \"pkg\": \"fw/overflow.fwsc\",", "   \"size\": 10,",
        "   \"sha256\": \"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\",",
        "   \"installs\": 4294967296", "  }", " ]", "}",
    };
    parser.reset();
    rejected = false;
    error[0] = 0;
    for (const char *line : INSTALLS_OVERFLOW_LINES) {
        hub_catalog::ParsedEntry entry;
        if (parser.consume_line(line, &entry, error, sizeof error) == hub_catalog::CONSUME_ERROR) {
            rejected = true;
            break;
        }
    }
    CHECK(rejected);
    return true;
}

bool filters_external_packages_without_relaxing_package_bounds() {
    static const char *const EXTERNAL[] = {
        "{", " \"firmwares\": [", "  {", "   \"name\": \"OG Synth\",",
        "   \"devices\": [", "    \"m-vave-fm-1\"", "   ],",
        "   \"pkg\": \"https://github.com/mikejohnsonbeats/OG-Synth-source/releases/download/v3.1.0/ogs-3.1.0.fwsc\",",
        "   \"size\": 693780,",
        "   \"sha256\": \"019fc7911123ed194100a2688773e455ec9286b9900bda6a151d40fbb554eafd\"",
        "  }", " ]", "}",
    };
    ParseStats stats;
    CHECK(consume_lines(EXTERNAL, sizeof EXTERNAL / sizeof EXTERNAL[0], nullptr, &stats));
    CHECK(stats.entries == 0);

    static const char *const APPROVED_EXTERNAL[] = {
        "{", " \"firmwares\": [", "  {", "   \"name\": \"OG Synth\",",
        "   \"repo\": \"mikejohnsonbeats/OG-Synth-source\",",
        "   \"devices\": [", "    \"m-vave-fm-1\"", "   ],",
        "   \"pkg\": \"https://github.com/mikejohnsonbeats/OG-Synth-source/releases/download/v3.1.0/ogs-3.1.0.fwsc\",",
        "   \"size\": 693780,",
        "   \"sha256\": \"019fc7911123ed194100a2688773e455ec9286b9900bda6a151d40fbb554eafd\",",
        "   \"asset\": \"870609443 2026-12-12T15:19:37Z\"",
        "  }", " ]", "}",
    };
    hub_catalog::ParsedEntry approved;
    CHECK(consume_lines(APPROVED_EXTERNAL,
                        sizeof APPROVED_EXTERNAL / sizeof APPROVED_EXTERNAL[0], &approved));
    CHECK(strcmp(approved.record.entry.pkg, "ogs-3.1.0.fwsc") == 0);
    CHECK(approved.record.metadata.asset_id == 870609443ULL);

    static const char *const OVERSIZED_RELATIVE[] = {
        "{", " \"firmwares\": [", "  {", "   \"name\": \"Oversized package\",",
        "   \"devices\": [", "    \"m-vave-fm-1\"", "   ],",
        "   \"pkg\": \"fw/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa.fwsc\",",
        "   \"size\": 10,",
        "   \"sha256\": \"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"",
        "  }", " ]", "}",
    };
    hub_catalog::Parser parser;
    parser.reset();
    char error[128] = {};
    bool rejected = false;
    for (const char *line : OVERSIZED_RELATIVE) {
        hub_catalog::ParsedEntry entry;
        if (parser.consume_line(line, &entry, error, sizeof error) == hub_catalog::CONSUME_ERROR) {
            rejected = true;
            break;
        }
    }
    CHECK(rejected);
    CHECK(strstr(error, "Incomplete or malformed") != nullptr);
    return true;
}

bool cache_headers_offsets_and_legacy_layout() {
    hub_catalog::Hub3Header header{hub_catalog::HUB3_MAGIC, hub_catalog::HUB3_VERSION,
                                   sizeof(hub_catalog::Hub3Header), sizeof(hub_catalog::HubRecord),
                                   hub_catalog::MAX_ENTRIES, 474, 24054,
                                   hub_catalog::HUB3_COMPLETE, 0, 0};
    const uint32_t expected = sizeof header + 474 * sizeof(hub_catalog::HubRecord) + 24054;
    CHECK(hub_catalog::valid_hub3_header(header, expected));
    CHECK(!hub_catalog::valid_hub3_header(header, expected - 1));
    header.count = hub_catalog::MAX_ENTRIES + 1;
    CHECK(!hub_catalog::valid_hub3_header(header, expected));
    CHECK(hub_catalog::MAX_ENTRIES == 1024);
    CHECK(sizeof(hub_catalog::Hub2Header) == 8);
    CHECK(sizeof(hub_catalog::Hub2Header) + 474 * sizeof(hub_catalog::HubEntry) == 231320);
    hub_catalog::Hub2Header legacy{hub_catalog::HUB2_MAGIC, 474};
    CHECK(hub_catalog::valid_hub2_header(legacy, 231320));
    CHECK(!hub_catalog::valid_hub2_header(legacy, 231319));
    legacy.count = hub_catalog::MAX_ENTRIES + 1;
    CHECK(!hub_catalog::valid_hub2_header(legacy, 231320));

    hub_catalog::ParsedEntry entry;
    snprintf(entry.repo, sizeof entry.repo, "%s", "owner/repository");
    snprintf(entry.tag, sizeof entry.tag, "%s", "v1.0");
    snprintf(entry.release, sizeof entry.release, "%s", "https://example.test/release");
    uint16_t end = 0;
    CHECK(hub_catalog::assign_string_offsets(&entry, 4001, &end));
    CHECK(entry.record.metadata.repo_offset == 4001);
    CHECK(end == 4001 + strlen(entry.repo) + 1 + strlen(entry.tag) + 1 + strlen(entry.release) + 1);

    hub_catalog::HubRecord record{};
    snprintf(record.entry.name, sizeof record.entry.name, "%s", "Valid");
    snprintf(record.entry.pkg, sizeof record.entry.pkg, "%s", "fw/valid.fwsc");
    snprintf(record.entry.sha256, sizeof record.entry.sha256, "%s",
             "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
    record.entry.size = 10;
    record.metadata.repo_offset = 0;
    record.metadata.tag_offset = hub_catalog::NO_STRING;
    record.metadata.release_offset = hub_catalog::NO_STRING;
    record.metadata.asset_pkg_offset = hub_catalog::NO_STRING;
    record.metadata.flags = hub_catalog::META_REPO_PRESENT;
    CHECK(hub_catalog::valid_hub3_record(record, 16));
    record.metadata.repo_offset = 16;
    CHECK(!hub_catalog::valid_hub3_record(record, 16));
    return true;
}

bool complete_december_catalogue_structure() {
    struct ExternalFixtureEntry {
        const char *firmware;
        const char *name_line;
        const char *repo_line;
        const char *pkg_line;
        const char *size_line;
        const char *sha_line;
        const char *asset_line;
        const char *asset_pkg_line;
        const char *normalized_pkg;
        const char *display_name;
        const char *repository;
        uint64_t asset_id;
        uint32_t size;
        const char *sha256;
    };
    static const ExternalFixtureEntry EXTERNAL_FIXTURE_ENTRIES[] = {
        {
            "Miku-FM",
            "   \"name\": \"Miku-FM\",",
            "   \"repo\": \"MichaelAPerry/MIKU-FM1\",",
            "   \"pkg\": \"https://github.com/MichaelAPerry/MIKU-FM1/releases/download/v0.9/miku-fm-0.9.fwsc\",",
            "   \"size\": 612223,",
            "   \"sha256\": \"2b26a30b46fda4ed7aa7e1b13f33e93d9c822d6d33b39cbeb2d5375e638321b1\",",
            "   \"asset\": \"768115209 2026-11-19T15:01:15Z\",",
            "   \"assetPkg\": \"miku-fm-[\\\\d.]+\\\\.fwsc\",",
            "miku-fm-0.9.fwsc", "Miku-FM", "MichaelAPerry/MIKU-FM1",
            768115209ULL, 612223,
            "2b26a30b46fda4ed7aa7e1b13f33e93d9c822d6d33b39cbeb2d5375e638321b1",
        },
        {
            "FM-2000",
            "   \"name\": \"FM-2000\",",
            "   \"repo\": \"Disorientator/fm2000\",",
            "   \"pkg\": \"https://github.com/Disorientator/fm2000/releases/download/v1.3.2/fm-2000-1.3.2.fwsc\",",
            "   \"size\": 487988,",
            "   \"sha256\": \"c928e6830ebf7a9db25e1424bb888a52aab881ea3d1156d80b3ca13a9ba9a248\",",
            "   \"asset\": \"871877442 2026-12-12T21:35:09Z\",",
            "   \"assetPkg\": \"fm-2000-[\\\\d.]+\\\\.fwsc\",",
            "fm-2000-1.3.2.fwsc", "FM-2000", "Disorientator/fm2000",
            871877442ULL, 487988,
            "c928e6830ebf7a9db25e1424bb888a52aab881ea3d1156d80b3ca13a9ba9a248",
        },
        {
            "OG Synth",
            "   \"name\": \"OG Synth\",",
            "   \"repo\": \"mikejohnsonbeats/OG-Synth-source\",",
            "   \"pkg\": \"https://github.com/mikejohnsonbeats/OG-Synth-source/releases/download/v3.1.0/ogs-3.1.0.fwsc\",",
            "   \"size\": 693780,",
            "   \"sha256\": \"019fc7911123ed194100a2688773e455ec9286b9900bda6a151d40fbb554eafd\",",
            "   \"asset\": \"870609443 2026-12-12T15:19:37Z\",",
            "   \"assetPkg\": \"ogs-[\\\\d.]+\\\\.fwsc\",",
            "ogs-3.1.0.fwsc", "OG Synth", "mikejohnsonbeats/OG-Synth-source",
            870609443ULL, 693780,
            "019fc7911123ed194100a2688773e455ec9286b9900bda6a151d40fbb554eafd",
        },
        {
            "πToresQ",
            "   \"name\": \"πToresQ\",",
            "   \"repo\": \"timomacquis/piToresQ-FM1-Public\",",
            "   \"pkg\": \"https://github.com/timomacquis/piToresQ-FM1-Public/releases/download/v0.1.2/toresq-0.1.2-public-skin-clair.fwsc\",",
            "   \"size\": 616059,",
            "   \"sha256\": \"a5ae2276a7a1f61c0827225df998ec19b728202089002a9d9f14b44349e283cf\",",
            "   \"asset\": \"865928028 2026-12-11T15:14:49Z\",",
            "   \"assetPkg\": \"toresq-[\\\\d.]+[\\\\w.-]*\\\\.fwsc\",",
            "toresq-0.1.2-public-skin-clair.fwsc", "  ToresQ",
            "timomacquis/piToresQ-FM1-Public", 865928028ULL, 616059,
            "a5ae2276a7a1f61c0827225df998ec19b728202089002a9d9f14b44349e283cf",
        },
    };
    static constexpr uint8_t ALL_EXTERNAL_FIELDS = 0x3F;

    std::ifstream input("tests/fixtures/fwh-catalog.json");
    CHECK(input.good());
    hub_catalog::Parser parser;
    parser.reset();
    ParseStats stats;
    std::string line;
    char error[128] = {};
    uint8_t external_fields[sizeof EXTERNAL_FIXTURE_ENTRIES / sizeof EXTERNAL_FIXTURE_ENTRIES[0]] = {};
    bool external_emitted[sizeof EXTERNAL_FIXTURE_ENTRIES / sizeof EXTERNAL_FIXTURE_ENTRIES[0]] = {};
    int current_external = -1;
    while (std::getline(input, line)) {
        if (line == "  {") current_external = -1;
        for (size_t i = 0; i < sizeof EXTERNAL_FIXTURE_ENTRIES / sizeof EXTERNAL_FIXTURE_ENTRIES[0]; ++i) {
            const ExternalFixtureEntry &expected = EXTERNAL_FIXTURE_ENTRIES[i];
            if (line == expected.name_line) current_external = static_cast<int>(i);
        }
        if (current_external >= 0) {
            const ExternalFixtureEntry &expected = EXTERNAL_FIXTURE_ENTRIES[current_external];
            if (line == expected.repo_line) external_fields[current_external] |= 1u << 0;
            else if (line == expected.pkg_line) external_fields[current_external] |= 1u << 1;
            else if (line == expected.size_line) external_fields[current_external] |= 1u << 2;
            else if (line == expected.sha_line) external_fields[current_external] |= 1u << 3;
            else if (line == expected.asset_line) external_fields[current_external] |= 1u << 4;
            else if (line == expected.asset_pkg_line) external_fields[current_external] |= 1u << 5;
        }

        hub_catalog::ParsedEntry entry;
        const hub_catalog::ConsumeResult result = parser.consume_line(line.c_str(), &entry, error, sizeof error);
        CHECK(result != hub_catalog::CONSUME_ERROR);
        if (result != hub_catalog::CONSUME_ENTRY) continue;
        for (size_t i = 0; i < sizeof EXTERNAL_FIXTURE_ENTRIES / sizeof EXTERNAL_FIXTURE_ENTRIES[0]; ++i) {
            const ExternalFixtureEntry &expected = EXTERNAL_FIXTURE_ENTRIES[i];
            if (strcmp(entry.record.entry.pkg, expected.normalized_pkg) != 0) continue;
            external_emitted[i] = true;
            if (strcmp(entry.record.entry.name, expected.display_name) != 0 ||
                strcmp(entry.repo, expected.repository) != 0 ||
                entry.record.metadata.asset_id != expected.asset_id ||
                entry.record.entry.size != expected.size ||
                strcmp(entry.record.entry.sha256, expected.sha256) != 0) {
                fprintf(stderr,
                        "FAIL restored firmware %s emitted with unexpected metadata: "
                        "name='%s' repo='%s' asset=%llu size=%lu sha256='%s'\n",
                        expected.firmware, entry.record.entry.name, entry.repo,
                        static_cast<unsigned long long>(entry.record.metadata.asset_id),
                        static_cast<unsigned long>(entry.record.entry.size),
                        entry.record.entry.sha256);
                return false;
            }
        }
        ++stats.entries;
        if ((entry.record.metadata.flags & hub_catalog::META_RELEASE_PRESENT) &&
            hub_catalog::canonical_release(entry.repo, entry.tag, entry.release))
            entry.record.metadata.flags |= hub_catalog::META_RELEASE_DERIVED;
        stats.normalized_bytes += static_cast<uint32_t>(strlen(entry.repo) + strlen(entry.tag));
        if (!(entry.record.metadata.flags & hub_catalog::META_RELEASE_DERIVED))
            stats.normalized_bytes += static_cast<uint32_t>(strlen(entry.release));
        stats.normalized_bytes += static_cast<uint32_t>(strlen(entry.asset_pkg));
        stats.stored_bytes += static_cast<uint32_t>(hub_catalog::stored_string_bytes(entry));
        const bool tag_only = (entry.record.metadata.flags & hub_catalog::META_TAG_PRESENT) &&
                              !(entry.record.metadata.flags & hub_catalog::META_ASSET_VALID);
        if (tag_only && !(entry.record.metadata.flags & hub_catalog::META_ASSET_PKG_PRESENT))
            ++stats.tag_only_without_asset_pkg;
    }
    CHECK(parser.finish(error, sizeof error));
    for (size_t i = 0; i < sizeof EXTERNAL_FIXTURE_ENTRIES / sizeof EXTERNAL_FIXTURE_ENTRIES[0]; ++i) {
        if (external_fields[i] != ALL_EXTERNAL_FIELDS) {
            fprintf(stderr, "FAIL restored firmware %s fixture fields: got 0x%02x expected 0x%02x\n",
                    EXTERNAL_FIXTURE_ENTRIES[i].firmware, external_fields[i], ALL_EXTERNAL_FIELDS);
            return false;
        }
        if (!external_emitted[i]) {
            fprintf(stderr,
                    "FAIL restored firmware %s was not emitted as normalized package '%s'\n",
                    EXTERNAL_FIXTURE_ENTRIES[i].firmware,
                    EXTERNAL_FIXTURE_ENTRIES[i].normalized_pkg);
            return false;
        }
    }
    CHECK(stats.entries == 474);
    CHECK(stats.normalized_bytes == 22158);
    CHECK(stats.stored_bytes >= stats.normalized_bytes);
    CHECK(stats.stored_bytes <= stats.normalized_bytes + 4 * stats.entries);
    CHECK(stats.tag_only_without_asset_pkg == 6);
    return true;
}

bool complete_hub3_creation_offsets_and_validation() {
    struct BufferedPositionModel {
        uint32_t logical_position = 0;
        uint32_t persisted_size = 0;
        void write(size_t bytes) { logical_position += static_cast<uint32_t>(bytes); }
    } buffered;
    buffered.write(strlen("owner/repository") + 1);
    CHECK(buffered.persisted_size == 0);
    CHECK(buffered.logical_position == strlen("owner/repository") + 1);

    std::vector<uint8_t> image;
    std::vector<hub_catalog::HubRecord> records;
    std::vector<uint8_t> strings;
    CHECK(build_fixture_hub3(&image, &records, &strings));
    CHECK(records.size() == 474);
    CHECK(valid_hub3_image(image));

    hub_catalog::Hub3Header header{};
    memcpy(&header, image.data(), sizeof header);
    CHECK(header.count == records.size());
    CHECK(header.strings_size == strings.size());
    CHECK(image.size() == sizeof header + records.size() * sizeof(records[0]) + strings.size());
    CHECK(hub_catalog::valid_hub3_record(records[255], header.strings_size));
    CHECK(hub_catalog::valid_hub3_record(records[256], header.strings_size));
    std::vector<uint8_t> browse_index(records.size());
    struct ImageFile {
        const std::vector<uint8_t> &data;
        size_t cursor = 0;
        size_t reads = 0;
        bool seek(uint32_t position) {
            if (position > data.size()) return false;
            cursor = position;
            return true;
        }
        size_t read(uint8_t *out, size_t count) {
            ++reads;
            if (count > data.size() - cursor) return 0;
            memcpy(out, data.data() + cursor, count);
            cursor += count;
            return count;
        }
    } file{image}, previous_file{image};
    hub_availability::RepositoryWindow<1024> repositories;
    hub_availability::RepositoryWindow<> previous_window;
    unsigned direct_count = 0, tag_count = 0, creator_count = 0;
    const char *tag_names[] = {"sloopDX", "OberVave", "Shine On", "PIGEON", "KAWA", "K-WASUB"};
    bool tag_found[6]{};
    for (size_t index = 0; index < records.size(); ++index) {
        const hub_catalog::HubEntry &entry = records[index].entry;
        uint8_t category = 5;
        if (strcmp(entry.kind, "synth") == 0) category = 1;
        else if (strcmp(entry.kind, "groove") == 0) category = 2;
        else if (strcmp(entry.kind, "drums") == 0) category = 3;
        else if (strcmp(entry.kind, "tracker") == 0) category = 4;
        const auto &metadata = records[index].metadata;
        char repo[97]{}, tag[97]{};
        const uint32_t resume = sizeof header + (index + 1) * sizeof(records[0]);
        CHECK(file.seek(resume));
        if (hub_availability::needs_repository(entry, metadata)) {
            CHECK(repositories.read(file, hub_catalog::hub3_records_end(header),
                                    header.strings_size, metadata.repo_offset, resume, repo));
            CHECK(file.cursor == resume);
            char previous_repo[97]{};
            CHECK(previous_file.seek(resume));
            CHECK(previous_window.read(previous_file, hub_catalog::hub3_records_end(header),
                                       header.strings_size, metadata.repo_offset, resume, previous_repo));
            CHECK(previous_file.cursor == resume);
            CHECK(strcmp(repo, previous_repo) == 0);
            CHECK(strcmp(repo, reinterpret_cast<const char *>(strings.data() + metadata.repo_offset)) == 0);
        }
        if (hub_availability::has_tag_metadata(metadata)) {
            CHECK(repositories.read(file, hub_catalog::hub3_records_end(header),
                                    header.strings_size, metadata.tag_offset, resume, tag));
            CHECK(previous_window.read(previous_file, hub_catalog::hub3_records_end(header),
                                        header.strings_size, metadata.tag_offset, resume, tag));
            CHECK(file.cursor == resume && previous_file.cursor == resume);
            CHECK(strcmp(tag, reinterpret_cast<const char *>(strings.data() + metadata.tag_offset)) == 0);
            if (hub_availability::direct_download(entry, metadata, repo, tag)) {
                ++tag_count;
                for (size_t n = 0; n < 6; ++n)
                    if (strcmp(entry.name, tag_names[n]) == 0) tag_found[n] = true;
            }
        }
        const bool direct = hub_availability::direct_download(entry, metadata, repo, tag);
        if (hub_availability::creator_route(entry, metadata, repo)) {
            CHECK(direct);
            ++creator_count;
        }
        if (direct) ++direct_count;
        else CHECK(strcmp(entry.name, "JIANT FM") == 0 || strcmp(entry.name, "FMDj") == 0 ||
                   strcmp(entry.name, "InfeKt-FM1") == 0);
        browse_index[index] = hub_browse_index::base_flags(category, direct);
    }
    CHECK(browse_index.size() == 474);
    CHECK(direct_count == 471);
    CHECK(creator_count == 19);
    CHECK(tag_count == 6);
    for (bool found : tag_found) CHECK(found);
    CHECK(file.reads < previous_file.reads);
    CHECK(file.reads * 2 < previous_file.reads);
    printf("Repository window reads: %zu -> %zu (same fixture and repository values)\n",
           previous_file.reads, file.reads);
    for (uint8_t flags : browse_index)
        CHECK((flags & hub_browse_index::CATEGORY_MASK) >= 1 &&
              (flags & hub_browse_index::CATEGORY_MASK) <= 5);

    const char *const expected_names[] = {"JamesOS", "ABYSS", "FM-2000", "OG Synth"};
    bool found[sizeof expected_names / sizeof expected_names[0]] = {};
    for (const hub_catalog::HubRecord &record : records) {
        for (size_t index = 0; index < sizeof expected_names / sizeof expected_names[0]; ++index)
            if (strcmp(record.entry.name, expected_names[index]) == 0) found[index] = true;
    }
    for (bool present : found) CHECK(present);

    std::vector<uint8_t> corrupt = image;
    hub_catalog::HubRecord corrupted_record{};
    memcpy(&corrupted_record, corrupt.data() + sizeof header, sizeof corrupted_record);
    corrupted_record.metadata.repo_offset = static_cast<uint16_t>(header.strings_size);
    corrupted_record.metadata.flags |= hub_catalog::META_REPO_PRESENT;
    memcpy(corrupt.data() + sizeof header, &corrupted_record, sizeof corrupted_record);
    CHECK(!valid_hub3_image(corrupt));
    return true;
}

bool safe_hub3_promotion_and_rollback() {
    PromotionFilesystem filesystem;
    filesystem.files["/active"] = {true, false, 1};
    filesystem.files["/temp"] = {false, true, 2};
    CHECK(!hub_cache_promotion::promote(
        filesystem, "/temp", "/active", "/backup"));
    CHECK(filesystem.files["/active"].identity == 1);

    filesystem.files["/temp"] = {true, true, 2};
    CHECK(hub_cache_promotion::promote(
        filesystem, "/temp", "/active", "/backup"));
    CHECK(filesystem.files["/active"].identity == 2);
    CHECK(!filesystem.exists("/backup"));

    filesystem.files["/temp"] = {true, true, 3};
    filesystem.fail_install_rename = true;
    CHECK(!hub_cache_promotion::promote(
        filesystem, "/temp", "/active", "/backup"));
    CHECK(filesystem.files["/active"].identity == 2);
    CHECK(filesystem.files["/temp"].identity == 3);
    CHECK(!filesystem.exists("/backup"));

    filesystem.fail_install_rename = false;
    filesystem.corrupt_after_install = true;
    CHECK(!hub_cache_promotion::promote(
        filesystem, "/temp", "/active", "/backup"));
    CHECK(filesystem.files["/active"].identity == 2);
    CHECK(filesystem.files["/active"].valid);
    CHECK(!filesystem.exists("/backup"));
    return true;
}

bool validated_cache_session_reuse_and_invalidation() {
    struct SessionInfo {
        uint32_t count = 0;
        uint32_t strings_size = 0;
    };

    hub_cache_session::Session<SessionInfo> session;
    const char *path = nullptr;
    SessionInfo info;
    CHECK(!session.get(1, &path, &info));

    const SessionInfo validated{474, 24054};
    session.establish("/fm1/hub_index.dat", validated, 7);
    for (int redraw = 0; redraw < 100; ++redraw) {
        path = nullptr;
        info = SessionInfo{};
        CHECK(session.get(7, &path, &info));
        CHECK(strcmp(path, "/fm1/hub_index.dat") == 0);
        CHECK(info.count == 474);
        CHECK(info.strings_size == 24054);
    }

    CHECK(!session.get(8, &path, &info));
    CHECK(!session.get(8, &path, &info));
    session.establish("/fm1/hub_index.bak", SessionInfo{470, 22000}, 8);
    CHECK(session.get(8, &path, &info));
    CHECK(strcmp(path, "/fm1/hub_index.bak") == 0);
    session.invalidate();
    CHECK(!session.get(8, &path, &info));
    return true;
}

bool buffered_string_pool_validation() {
    struct BufferFile {
        const std::vector<uint8_t> *bytes = nullptr;
        size_t position = 0;
        size_t maximum_read = std::numeric_limits<size_t>::max();
        unsigned seeks = 0;
        unsigned reads = 0;

        bool seek(uint32_t offset) {
            ++seeks;
            if (!bytes || offset > bytes->size()) return false;
            position = offset;
            return true;
        }
        size_t read(uint8_t *output, size_t length) {
            ++reads;
            if (!bytes || position > bytes->size()) return 0;
            const size_t available = bytes->size() - position;
            const size_t count = std::min(length, std::min(available, maximum_read));
            if (count) memcpy(output, bytes->data() + position, count);
            position += count;
            return count;
        }
    };

    std::vector<uint8_t> pool(700, 'x');
    pool[0] = 0;
    pool[17] = 0;
    pool[511] = 0;
    pool[699] = 0;
    BufferFile file{&pool};
    hub_cache_validation::StringPoolSummary summary;
    unsigned service_calls = 0;
    CHECK(hub_cache_validation::scan_string_pool(file, 0, pool.size(), &summary,
        [](void *context) { ++*static_cast<unsigned *>(context); }, &service_calls));
    CHECK(service_calls == 3);
    CHECK(file.seeks == 1);
    CHECK(file.reads == 3);
    CHECK(summary.has_nul);
    CHECK(summary.final_nul == 699);
    for (uint32_t offset = 0; offset <= UINT16_MAX; ++offset) {
        const bool expected = offset == hub_catalog::NO_STRING || offset <= 699;
        CHECK(hub_cache_validation::valid_string_offset(
                  static_cast<uint16_t>(offset), hub_catalog::NO_STRING,
                  pool.size(), summary) == expected);
    }

    std::vector<uint8_t> malformed(32, 'x');
    BufferFile malformed_file{&malformed};
    CHECK(hub_cache_validation::scan_string_pool(
        malformed_file, 0, malformed.size(), &summary));
    CHECK(!summary.has_nul);
    CHECK(!hub_cache_validation::valid_string_offset(
        0, hub_catalog::NO_STRING, malformed.size(), summary));
    CHECK(hub_cache_validation::valid_string_offset(
        hub_catalog::NO_STRING, hub_catalog::NO_STRING, malformed.size(), summary));

    BufferFile short_file{&pool};
    short_file.maximum_read = 100;
    service_calls = 0;
    CHECK(!hub_cache_validation::scan_string_pool(
        short_file, 0, pool.size(), &summary,
        [](void *context) { ++*static_cast<unsigned *>(context); }, &service_calls));
    CHECK(service_calls == 0);
    return true;
}

bool bounded_browse_index_category_switching() {
    uint8_t index[hub_catalog::MAX_ENTRIES] = {};
    for (uint16_t i = 0; i < hub_catalog::MAX_ENTRIES; ++i) {
        const uint8_t category = static_cast<uint8_t>(1 + i % 5);
        index[i] = hub_browse_index::base_flags(category, i % 7 == 0);
        hub_browse_index::set_search_match(&index[i], i % 3 == 0);
    }

    auto count = [&](uint8_t category, bool installable_only, bool search_active) {
        uint16_t result = 0;
        for (uint16_t i = 0; i < hub_catalog::MAX_ENTRIES; ++i) {
            if (hub_browse_index::included(
                    index[i], category, installable_only, search_active)) ++result;
        }
        return result;
    };

    CHECK(sizeof index == 1024);
    CHECK(count(0, false, false) == hub_catalog::MAX_ENTRIES);
    CHECK(count(1, false, false) + count(2, false, false) +
              count(3, false, false) + count(4, false, false) +
              count(5, false, false) == hub_catalog::MAX_ENTRIES);
    CHECK(count(0, true, false) == (hub_catalog::MAX_ENTRIES + 6) / 7);
    hub_browse_index::set_available(&index[1], true);
    CHECK(count(0, true, false) == (hub_catalog::MAX_ENTRIES + 6) / 7 + 1);
    hub_browse_index::set_available(&index[1], false);
    CHECK(count(0, true, false) == (hub_catalog::MAX_ENTRIES + 6) / 7);
    CHECK(count(0, false, true) < count(0, false, false));
    CHECK(count(3, true, true) <= count(3, false, true));
    // Favourites are orthogonal to category, search and acquisition.
    uint8_t flags = hub_browse_index::base_flags(2, true, true);
    CHECK(!hub_browse_index::included(flags, 0, false, false, true));
    hub_browse_index::set_favourite(&flags, true);
    CHECK(hub_browse_index::included(flags, 2, true, true, true));
    CHECK(!hub_browse_index::included(flags, 3, false, false, true));
    hub_browse_index::set_search_match(&flags, false);
    CHECK(!hub_browse_index::included(flags, 2, false, true, true));
    hub_browse_index::set_acquisition(&flags, false, false);
    CHECK(hub_browse_index::favourite(flags) && !hub_browse_index::on_sd(flags));
    CHECK(!hub_browse_index::included(flags, 2, true, false, true));
    CHECK(hub_browse_index::included(flags, 2, false, false, true));
    hub_browse_index::set_favourite(&flags, false);
    CHECK(!hub_browse_index::included(flags, 2, false, false, true));
    return true;
}

bool installable_only_policy() {
    CHECK(hub_availability::DEFAULT_INSTALLABLE_ONLY);
    hub_catalog::HubEntry entry{};
    snprintf(entry.pkg, sizeof entry.pkg, "fw/example.fwsc");
    hub_catalog::HubMetadata metadata{};
    metadata.flags = hub_catalog::META_REPO_PRESENT | hub_catalog::META_ASSET_PRESENT |
                     hub_catalog::META_ASSET_VALID;
    metadata.repo_offset = 0;
    metadata.asset_id = 123;
    CHECK(hub_availability::direct_download(entry, metadata, "owner/repository"));
    CHECK(!hub_availability::direct_download(entry, metadata, "https://example.com"));
    metadata.asset_id = 0;
    CHECK(!hub_availability::direct_download(entry, metadata, "owner/repository"));
    metadata.asset_id = 123;
    metadata.repo_offset = hub_catalog::NO_STRING;
    CHECK(!hub_availability::direct_download(entry, metadata, "owner/repository"));
    char path[128];
    CHECK(hub_availability::local_path(entry, path, sizeof path));
    CHECK(strcmp(path, "/fm1/firmware/example.fwsc") == 0);
    char small[8];
    CHECK(!hub_availability::local_path(entry, small, sizeof small));
    snprintf(entry.pkg, sizeof entry.pkg, "../example.fwsc");
    CHECK(!hub_availability::local_path(entry, path, sizeof path));
    metadata.repo_offset = 0;
    CHECK(!hub_availability::direct_download(entry, metadata, "owner/repository"));
    uint8_t flags = hub_browse_index::base_flags(1, false);
    CHECK(!hub_browse_index::included(flags, 0, true, false));
    CHECK(hub_browse_index::included(flags, 0, false, false));
    hub_browse_index::set_available(&flags, true);
    CHECK(hub_browse_index::included(flags, 0, true, false));
    hub_browse_index::set_search_match(&flags, false);
    CHECK(!hub_browse_index::included(flags, 0, true, true));
    return true;
}

bool audited_creator_routes() {
    size_t count = 0;
    const auto *routes = hub_origin::routes(&count);
    CHECK(count == 19);
    unsigned releases = 0;
    for (size_t i = 0; i < count; ++i) {
        const auto &route = routes[i];
        hub_catalog::HubEntry entry{};
        snprintf(entry.pkg, sizeof entry.pkg, "fw/expected.fwsc");
        snprintf(entry.sha256, sizeof entry.sha256, "%s", route.sha256);
        entry.size = route.size;
        hub_catalog::HubMetadata metadata{};
        metadata.flags = hub_catalog::META_REPO_PRESENT;
        metadata.repo_offset = 0;
        CHECK(hub_availability::needs_repository(entry, metadata));
        CHECK(hub_availability::creator_route(entry, metadata, route.repository) == &route);
        CHECK(hub_availability::direct_download(entry, metadata, route.repository));
        CHECK(!hub_availability::direct_download(entry, metadata, "unrelated/repository"));
        CHECK(!hub_availability::direct_download(entry, metadata, ""));
        metadata.repo_offset = hub_catalog::NO_STRING;
        CHECK(!hub_availability::direct_download(entry, metadata, route.repository));
        metadata.repo_offset = 0;
        metadata.flags |= hub_catalog::META_ASSET_PRESENT;
        CHECK(!hub_availability::direct_download(entry, metadata, route.repository));
        metadata.flags |= hub_catalog::META_ASSET_VALID;
        metadata.asset_id = 123;
        CHECK(hub_availability::direct_download(entry, metadata, route.repository));
        CHECK(hub_availability::creator_route(entry, metadata, route.repository) == &route);
        metadata.flags = hub_catalog::META_REPO_PRESENT;
        char current_url[hub_origin::URL_CAPACITY];
        CHECK(hub_origin::url_for(route, entry, current_url, sizeof current_url));
        CHECK(strcmp(current_url, route.url) == 0);
        CHECK(!hub_origin::url_for(route, entry, current_url, 8));
        entry.size = 0;
        CHECK(!hub_availability::direct_download(entry, metadata, route.repository));
        entry.size = route.size;
        entry.sha256[0] = 'z';
        CHECK(!hub_availability::direct_download(entry, metadata, route.repository));
        snprintf(entry.sha256, sizeof entry.sha256, "%s", route.sha256);
        snprintf(entry.pkg, sizeof entry.pkg, "../unsafe.fwsc");
        CHECK(!hub_availability::direct_download(entry, metadata, route.repository));
        char redirected[hub_security::MAX_GITHUB_URL + 1];
        const char *asset = "https://release-assets.githubusercontent.com/file.fwsc?sig=a%2Bb";
        CHECK(hub_origin::redirect(route, route.url, route.url, asset, redirected, sizeof redirected) == route.release);
        if (route.release) {
            ++releases;
            CHECK(strcmp(redirected, asset) == 0);
            CHECK(hub_origin::redirect(route, route.url, asset, "/next.fwsc?sig=x", redirected, sizeof redirected));
            CHECK(strcmp(redirected, "https://release-assets.githubusercontent.com/next.fwsc?sig=x") == 0);
        }
        CHECK(!hub_origin::redirect(route, route.url, route.url, "https://api.github.com/repos/a/b", redirected, sizeof redirected));
        CHECK(!hub_origin::redirect(route, route.url, route.url, "https://release-assets.githubusercontent.com.evil.test/file", redirected, sizeof redirected));
        CHECK(!hub_origin::redirect(route, route.url, route.url, "http://release-assets.githubusercontent.com/file", redirected, sizeof redirected));
        CHECK(!hub_origin::redirect(route, route.url, route.url, "//release-assets.githubusercontent.com/file", redirected, sizeof redirected));
        CHECK(!hub_origin::redirect(route, route.url, route.url, "https://release-assets.githubusercontent.com:443/file", redirected, sizeof redirected));
        CHECK(!hub_origin::redirect(route, route.url, "https://unrelated.test/file", asset, redirected, sizeof redirected));
        CHECK(!hub_origin::redirect(route, route.url, route.url, asset, redirected, 8));
    }
    CHECK(releases == 7);
    return true;
}

bool future_creator_versions() {
    // Synthetic later releases, not assertions that these URLs currently exist.
    // All 19 audited layouts must use the new catalogue's size and digest.
    struct Example { const char *repo, *version, *pkg, *url, *tag; };
    static constexpr Example examples[] = {
        {"zvenson/zp12", "3.1", "zp12-3.1.fwsc", "https://raw.githubusercontent.com/zvenson/zp12/HEAD/docs/install/firmware/zp12-3.1.fwsc", ""},
        {"joshbartlettband-web/felucca-rainbow", "1.1.6-rb10", "rainbow-1.1.6-rb10.fwsc", "https://github.com/joshbartlettband-web/felucca-rainbow/releases/download/rainbow-10/rainbow-mode-10.fwsc", "rainbow-10"},
        {"hericdk/winampFM", "0.13", "winampfm-0.13.fwsc", "https://raw.githubusercontent.com/hericdk/winampFM/v0.13/release/winampfm-0.13.fwsc", ""},
        {"apiel/fm1-tribe", "0.4-beta", "tribe-0.4-beta.fwsc", "https://github.com/apiel/fm1-tribe/releases/download/v0.4-beta/tribe-0.4-beta.fwsc", "v0.4-beta"},
        {"twochannels/CS-1", "2027.01.01", "cs1-new.fwsc", "https://raw.githubusercontent.com/twochannels/CS-1/main/web/site/firmware/cs1.fwsc", ""},
        {"RustyPawz/fm1-HYP1", "1.5.84", "hyp1-1.5.84.fwsc", "https://rustypawz.github.io/fm1-HYP1/firmware/hyp1-1.5.84.fwsc", ""},
        {"nzimas/tonitor", "2027.01.01", "tonitor-new.fwsc", "https://raw.githubusercontent.com/nzimas/tonitor/main/docs/firmware/tonitor.fwsc", ""},
        {"nzimas/bigorna", "2027.01.01", "bigorna-new.fwsc", "https://raw.githubusercontent.com/nzimas/bigorna/main/docs/firmware/bigorna.fwsc", ""},
        {"genkigenki/Vector37", "0.3.3", "vector37-0.3.3.fwsc", "https://github.com/genkigenki/Vector37/releases/download/v0.3.3/vector37-fm1-0.3.3.fwsc", "v0.3.3"},
        {"delirioux/tuna", "1.3-abcdef0", "tuna-1.3.fwsc", "https://delirioux.github.io/tuna/firmware/tuna-1.3-abcdef0.fwsc", ""},
        {"hericdk/nomanskyFM", "1.0", "nmsfm-1.0.fwsc", "https://raw.githubusercontent.com/hericdk/nomanskyFM/main/firmware/nomanskyfm-1.0.fwsc", ""},
        {"benbadio/morpheus-fm1", "1.0.1", "morpheus-1.0.1.fwsc", "https://benbadio.github.io/morpheus-fm1/firmware/morpheus.fwsc", ""},
        {"delirioux/flyfish", "1.2.0-abcdef0", "flyfish-1.2.0+1234567.fwsc", "https://github.com/delirioux/flyfish/releases/download/v1.2.0/flyfish-1.2.0+1234567.fwsc", "v1.2.0"},
        {"OwenKirby/carnac-os", "0.9.7", "carnac-0.9.7.fwsc", "https://github.com/OwenKirby/carnac-os/releases/download/v0.9.7/carnac-0.9.7.fwsc", "v0.9.7"},
        {"hitosu/ptfm", "0.27", "ptfm-0.27.fwsc", "https://raw.githubusercontent.com/hitosu/ptfm/v0.27/dist/firmware/ptfm.fwsc", ""},
        {"delirioux/daurade", "1.0.2-abcdef0", "daurade-1.0.2-abcd123.fwsc", "https://github.com/delirioux/daurade/releases/download/v1.0.2/daurade-1.0.2-abcd123.fwsc", "v1.0.2"},
        {"delirioux/sill", "1.0.5-abcdef0", "sill-1.0.5-abcd123.fwsc", "https://github.com/delirioux/sill/releases/download/v1.0.5/sill-1.0.5-abcd123.fwsc", "v1.0.5"},
        {"646timur-cell/pulhra_main", "1.5.2", "pulhra-1.5.2.fwsc", "https://raw.githubusercontent.com/646timur-cell/pulhra_main/HEAD/build/pulhra-1.5.2.fwsc", ""},
        {"orbitator/LUXR", "2027.01.01", "luxr-2027.01.01.fwsc", "https://orbitator.github.io/LUXR/luxr.fwsc", ""},
    };
    hub_catalog::HubMetadata metadata{};
    metadata.flags = hub_catalog::META_REPO_PRESENT;
    metadata.repo_offset = 0;
    for (const auto &ex : examples) {
        hub_catalog::HubEntry entry{};
        snprintf(entry.version, sizeof entry.version, "%s", ex.version);
        snprintf(entry.pkg, sizeof entry.pkg, "fw/%s", ex.pkg);
        memset(entry.sha256, 'a', 64);
        entry.size = 620001;
        CHECK(hub_availability::needs_repository(entry, metadata));
        CHECK(hub_availability::direct_download(entry, metadata, ex.repo));
        const auto *route = hub_availability::creator_route(entry, metadata, ex.repo);
        CHECK(route);
        char url[hub_origin::URL_CAPACITY], tag[32];
        CHECK(hub_origin::url_for(*route, entry, url, sizeof url));
        CHECK(strcmp(url, ex.url) == 0);
        CHECK(hub_origin::inferred_tag(*route, entry, tag, sizeof tag) == (*ex.tag != 0));
        if (*ex.tag) CHECK(strcmp(tag, ex.tag) == 0);
        char redirected[hub_security::MAX_GITHUB_URL + 1];
        CHECK(hub_origin::redirect(*route, url, url,
              "https://release-assets.githubusercontent.com/file?sig=x", redirected, sizeof redirected) == route->release);
        CHECK(!hub_origin::redirect(*route, "https://evil.test/file", "https://evil.test/file",
              "https://release-assets.githubusercontent.com/file", redirected, sizeof redirected));
        CHECK(!hub_availability::direct_download(entry, metadata, "unknown/creator"));
        for (const char *repo : {"juanjiant-bit/JIANT", "DeadActive/FMDj", "j0kerpack/InfeKt-FM1"})
            CHECK(!hub_availability::direct_download(entry, metadata, repo));
        snprintf(entry.version, sizeof entry.version, "../bad?version");
        if (route->mode != hub_origin::Route::FIXED)
            CHECK(!hub_availability::direct_download(entry, metadata, ex.repo));
        snprintf(entry.pkg, sizeof entry.pkg, "fw/../bad.fwsc");
        CHECK(!hub_availability::direct_download(entry, metadata, ex.repo));
    }
    return true;
}

bool creator_fallback_order() {
    using namespace hub_origin;
    std::vector<std::string> calls;
    Attempt a = ATTEMPT_NEXT, t = ATTEMPT_SUCCESS, c = ATTEMPT_NEXT;
    uint64_t tag_asset = 22;
    auto fetch = [&](uint64_t id) {
        calls.push_back("asset:" + std::to_string(id));
        return a;
    };
    auto resolve = [&](const char *tag, uint64_t *id) {
        calls.push_back(std::string("tag:") + tag);
        *id = tag_asset;
        return t;
    };
    auto creator = [&]() { calls.push_back("creator"); return c; };
    CHECK(acquire(11, "v2", true, "v3", fetch, resolve, creator) == ATTEMPT_NEXT);
    CHECK((calls == std::vector<std::string>{"asset:11", "tag:v2", "asset:22", "creator", "tag:v3"}));
    calls.clear(); a = ATTEMPT_SUCCESS;
    CHECK(acquire(11, "v2", true, "v3", fetch, resolve, creator) == ATTEMPT_SUCCESS);
    CHECK((calls == std::vector<std::string>{"asset:11"}));
    calls.clear(); a = ATTEMPT_STOP;
    CHECK(acquire(11, "v2", true, "v3", fetch, resolve, creator) == ATTEMPT_STOP);
    CHECK((calls == std::vector<std::string>{"asset:11"}));
    calls.clear(); a = ATTEMPT_NEXT; t = ATTEMPT_STOP;
    CHECK(acquire(11, "v2", true, "v3", fetch, resolve, creator) == ATTEMPT_STOP);
    CHECK((calls == std::vector<std::string>{"asset:11", "tag:v2"}));
    calls.clear(); t = ATTEMPT_NEXT; c = ATTEMPT_SUCCESS;
    CHECK(acquire(11, "v2", true, "v3", fetch, resolve, creator) == ATTEMPT_SUCCESS);
    CHECK((calls == std::vector<std::string>{"asset:11", "tag:v2", "creator"}));
    calls.clear(); t = ATTEMPT_SUCCESS; c = ATTEMPT_STOP; tag_asset = 11;
    CHECK(acquire(11, "v2", true, "v3", fetch, resolve, creator) == ATTEMPT_STOP);
    CHECK((calls == std::vector<std::string>{"asset:11", "tag:v2", "creator"}));
    calls.clear(); c = ATTEMPT_NEXT;
    CHECK(acquire(11, "v2", true, "v2", fetch, resolve, creator) == ATTEMPT_NEXT);
    CHECK((calls == std::vector<std::string>{"asset:11", "tag:v2", "creator"}));
    calls.clear(); a = ATTEMPT_SUCCESS;
    CHECK(acquire(0, "", true, "v3", fetch, resolve, creator) == ATTEMPT_SUCCESS);
    CHECK((calls == std::vector<std::string>{"creator", "tag:v3", "asset:11"}));
    calls.clear();
    CHECK(acquire(0, "", false, "v3", fetch, resolve, creator) == ATTEMPT_NEXT);
    CHECK(calls.empty());
    CHECK(unavailable(404) && unavailable(410));
    for (int code : {200, 301, 403, 429, 500, -1, -8}) CHECK(!unavailable(code));
    return true;
}

bool local_sd_indicator_policy() {
    using namespace hub_browse_index;
    using namespace hub_availability;
    static_assert(sizeof(LocalSizeFilter) == 128, "Local size filter must remain bounded");
    LocalSizeFilter sizes;
    CHECK(!sizes.may_contain(610132));
    sizes.add(0);
    sizes.add(UINT64_C(0x100000000));
    CHECK(!sizes.may_contain(0));
    CHECK(!sizes.may_contain(610132));
    sizes.add(610132);
    sizes.add(612223);
    CHECK(sizes.may_contain(610132));
    CHECK(sizes.may_contain(612223));
    hub_catalog::HubEntry entry{};
    entry.size = 610132;
    snprintf(entry.pkg, sizeof entry.pkg, "fw/fomajam-0.1.12.fwsc");
    CHECK(local_size_matches(entry, 610132, false));
    CHECK(!local_size_matches(entry, 610131, false));
    CHECK(!local_size_matches(entry, 610132, true));
    CHECK(!local_size_matches(entry, UINT64_C(0x100000000) + 610132, false));
    char path[128];
    CHECK(local_path(entry, path, sizeof path));
    CHECK(strcmp(path, "/fm1/firmware/fomajam-0.1.12.fwsc") == 0);
    // The prefilter never grants availability; exact filename/size still decides.
    uint8_t flags = base_flags(2, true, false);
    CHECK(available(flags) && !on_sd(flags));
    CHECK(included(flags, 2, true, true));
    set_search_match(&flags, false);
    set_acquisition(&flags, true, true);  // Successful cache hit or new download.
    CHECK(available(flags) && on_sd(flags));
    CHECK((flags & CATEGORY_MASK) == 2);
    CHECK(!included(flags, 2, true, true));
    CHECK(included(flags, 2, true, false));
    set_acquisition(&flags, true, false); // Failed acquisition; can still download.
    CHECK(available(flags) && !on_sd(flags));
    flags = base_flags(1, false, true);   // Local-only/HUB2 candidate.
    CHECK(available(flags) && on_sd(flags));
    set_acquisition(&flags, false, false); // Local hash failed.
    CHECK(!available(flags) && !on_sd(flags));
    CHECK(!included(flags, 1, true, false));
    CHECK(included(flags, 1, false, false));
    flags = base_flags(1, false, false); // No-SD informational entry.
    CHECK(!available(flags) && !on_sd(flags));
    return true;
}

bool sort_keys_and_missing_values() {
    using namespace hub_sort;
    hub_catalog::HubRecord records[5]{};
    const char *names[] = {"zeta", "Beta", "alpha", "ALPHA", "  ToresQ"};
    for (uint16_t i = 0; i < 5; ++i)
        snprintf(records[i].entry.name, sizeof records[i].entry.name, "%s", names[i]);
    records[0].metadata.installs = UINT32_MAX;  // absent, despite stored value
    records[1].metadata.flags = hub_catalog::META_INSTALLS_PRESENT;
    records[2].metadata.flags = hub_catalog::META_INSTALLS_PRESENT;
    records[2].metadata.installs = UINT32_MAX;
    records[3].metadata.flags = hub_catalog::META_INSTALLS_PRESENT;
    records[3].metadata.installs = UINT32_MAX;
    records[4].metadata.flags = hub_catalog::META_INSTALLS_PRESENT;
    records[4].metadata.installs = 7;
    Order order;
    uint16_t reads = 0;
    auto reader = [&](uint16_t index, hub_catalog::HubRecord *out) {
        if (index != reads++) return false;
        *out = records[index];
        return true;
    };
    CHECK(order.build(MOST_INSTALLED, 5, reader) == BUILT);
    CHECK(reads == 5 && order.valid(MOST_INSTALLED, 5));
    const uint16_t expected[] = {2, 3, 4, 1, 0};
    for (uint16_t i = 0; i < 5; ++i) CHECK(order.at(i) == expected[i]);
    CHECK(!order.valid(TRENDING, 5) && !order.valid(MOST_INSTALLED, 4));
    // An incomplete replacement must leave the previous order intact.
    CHECK(order.build(TRENDING, 5, [&](uint16_t i, hub_catalog::HubRecord *out) {
        *out = records[i]; return i < 2;
    }) == READ_FAILED);
    CHECK(order.valid(MOST_INSTALLED, 5));
    for (uint16_t i = 0; i < 5; ++i) CHECK(order.at(i) == expected[i]);
    reads = 0;
    CHECK(order.build(ALPHABETICAL, 5, reader) == BUILT);
    const uint16_t alphabetical[] = {2, 3, 1, 4, 0};
    for (uint16_t i = 0; i < 5; ++i) CHECK(order.at(i) == alphabetical[i]);
    reads = 0;
    CHECK(order.build(RECENTLY_UPDATED, 5, reader) == BUILT);  // all dates absent
    for (uint16_t i = 0; i < 5; ++i) CHECK(order.at(i) == i);
    hub_catalog::HubMetadata metadata{};
    metadata.flags = hub_catalog::META_PUBLISHED_PRESENT | hub_catalog::META_ADDED_PRESENT |
                     hub_catalog::META_INSTALLS7_PRESENT;
    metadata.published_utc = 1700000000;
    metadata.added_days = 20000;
    metadata.installs7 = 42;
    CHECK(numeric_key(RECENTLY_UPDATED, metadata) == ((uint64_t{1} << 32) | 1700000000u));
    CHECK(numeric_key(NEW_TO_HUB, metadata) == ((uint64_t{1} << 32) | 20000u));
    CHECK(numeric_key(TRENDING, metadata) == ((uint64_t{1} << 32) | 42u));
    CHECK(numeric_key(MOST_INSTALLED, metadata) == 0);
    order.invalidate();
    CHECK(!order.valid(RECENTLY_UPDATED, 5));
    CHECK(order.build(RECENTLY_UPDATED, 0, reader) == BUILT);
    CHECK(order.valid(RECENTLY_UPDATED, 0));
    CHECK(order.build(RECENTLY_UPDATED, 1025, reader) == READ_FAILED);
    return true;
}

bool sort_complete_fixture_and_capacity() {
    using namespace hub_sort;
    std::vector<uint8_t> image, strings;
    std::vector<hub_catalog::HubRecord> records;
    CHECK(build_fixture_hub3(&image, &records, &strings));
    CHECK(records.size() == 474);
    Order order;
    const uint16_t count = static_cast<uint16_t>(records.size());
    // Independent counts from the original JSON fixture, not inferred from
    // the sort comparator. In particular, unknown popularity is not zero.
    uint16_t published = 0, installed = 0, trending = 0, added = 0;
    for (const auto &record : records) {
        published += !!(record.metadata.flags & hub_catalog::META_PUBLISHED_PRESENT);
        installed += !!(record.metadata.flags & hub_catalog::META_INSTALLS_PRESENT);
        trending += !!(record.metadata.flags & hub_catalog::META_INSTALLS7_PRESENT);
        added += !!(record.metadata.flags & hub_catalog::META_ADDED_PRESENT);
    }
    CHECK(published == 474 && installed == 410 && trending == 285 && added == 474);
    for (uint8_t m = 0; m < MODE_COUNT; ++m) {
        const Mode mode = preference(m);
        uint16_t reads = 0;
        CHECK(order.build(mode, count, [&](uint16_t i, hub_catalog::HubRecord *out) {
            if (i != reads++) return false;
            *out = records[i]; return true;
        }) == BUILT);
        CHECK(order.valid(mode, count) && reads == count);
        const auto &first = records[order.at(0)];
        if (mode == RECENTLY_UPDATED) CHECK(strcmp(first.entry.name, "fm1-dock") == 0);
        if (mode == MOST_INSTALLED) CHECK(first.metadata.installs == 21226);
        if (mode == TRENDING) CHECK(first.metadata.installs7 == 2483);
        if (mode == ALPHABETICAL) CHECK(strcmp(first.entry.name, "386DX") == 0);
        bool seen[hub_catalog::MAX_ENTRIES]{};
        uint16_t filtered = 0;
        uint16_t filtered_expected = 0;
        for (uint16_t i = 0; i < count; ++i) {
            if (i % 3 == 0 && i % 7 == 0) ++filtered_expected;
            const uint16_t raw = order.at(i);
            CHECK(raw < count && !seen[raw]);
            seen[raw] = true;
            const uint8_t flags = hub_browse_index::base_flags(1 + raw % 5, raw % 3 == 0);
            uint8_t search_flags = flags;
            hub_browse_index::set_search_match(&search_flags, raw % 7 == 0);
            if (hub_browse_index::included(search_flags, 0, true, true)) ++filtered;
            if (!i) continue;
            const uint16_t before = order.at(i - 1);
            if (mode == ALPHABETICAL) {
                NameKey a{}, b{};
                name_key(records[before].entry, &a);
                name_key(records[raw].entry, &b);
                CHECK(strcmp(a.text, b.text) < 0 ||
                      (strcmp(a.text, b.text) == 0 && before < raw));
            } else {
                const auto a = numeric_key(mode, records[before].metadata);
                const auto b = numeric_key(mode, records[raw].metadata);
                CHECK(a > b || (a == b && before < raw));
            }
        }
        CHECK(filtered == filtered_expected);
    }
    // Maximum capacity, including records above the former 256 boundary.
    CHECK(order.build(MOST_INSTALLED, hub_catalog::MAX_ENTRIES,
        [](uint16_t i, hub_catalog::HubRecord *out) {
            out->metadata.flags = hub_catalog::META_INSTALLS_PRESENT;
            out->metadata.installs = i;
            return true;
        }) == BUILT);
    for (uint16_t i = 0; i < hub_catalog::MAX_ENTRIES; ++i)
        CHECK(order.at(i) == hub_catalog::MAX_ENTRIES - 1 - i);
    return true;
}

bool sd_category_hints_are_bounded_and_unambiguous() {
    using namespace ui_present;
    struct Files {
        bool extra = false;
        sdreadonly::DirectoryStatus scan_directory(const char *root, sdreadonly::DirectoryVisitor visitor, void *context) {
            using namespace sdreadonly;
            if (strcmp(root, "/") != 0) return DirectoryStatus::NOT_FOUND;
            visitor(context, DirectoryEntry{"alpha.fwsc", 100, false, true});
            visitor(context, DirectoryEntry{"beta.fwsc", 200, false, true});
            visitor(context, DirectoryEntry{"unknown.fwsc", 100, false, true});
            if (extra) visitor(context, DirectoryEntry{"new.fwsc", 300, false, true});
            return DirectoryStatus::OK;
        }
    } files;
    sdreadonly::FirmwareCatalog catalog;
    catalog.scan(files);
    CHECK(catalog.count() == 3);
    firmware_category_ui::SdHints hints;
    ListIcon icons[sdreadonly::MAX_CATALOG_ENTRIES] = {};
    CHECK(!hints.copy(catalog, 1, icons));
    hints.prepare(catalog, 1);
    hub_catalog::HubEntry item{};
    strcpy(item.pkg, "releases/ALPHA.FWSC");
    strcpy(item.kind, "synth");
    item.size = 100;
    hints.observe(item);
    strcpy(item.pkg, "releases/beta.fwsc");
    strcpy(item.kind, "groove");
    item.size = 200;
    hints.observe(item);
    hints.observe(item); // Duplicate same category is not ambiguous.
    strcpy(item.kind, "drums");
    hints.observe(item); // Conflicting metadata falls back to chip.
    strcpy(item.pkg, "releases/unknown.fwsc");
    item.size = 999; // Correct filename, wrong file size.
    hints.observe(item);
    strcpy(item.pkg, "../unknown.fwsc");
    item.size = 100; // Unsafe path is not an eligible match.
    hints.observe(item);
    hints.finish(true);
    CHECK(hints.copy(catalog, 1, icons));
    CHECK(icons[0] == ICON_SYNTH && icons[1] == ICON_CATEGORY_CHIP && icons[2] == ICON_CATEGORY_CHIP);
    CHECK(!hints.copy(catalog, 2, icons));
    files.extra = true;
    catalog.scan(files);
    CHECK(!hints.copy(catalog, 1, icons));
    hints.prepare(catalog, 1);
    strcpy(item.pkg, "new.fwsc");
    item.size = 300;
    hints.observe(item);
    hints.finish(false); // A short/corrupt catalogue must not expose partial results.
    CHECK(hints.copy(catalog, 1, icons));
    for (uint16_t j = 0; j < catalog.count(); ++j) CHECK(icons[j] == ICON_CATEGORY_CHIP);
    hints.invalidate();
    CHECK(!hints.copy(catalog, 1, icons));
    return true;
}

void run(const char *name, bool (*test)()) {
    if (test()) { ++passed; printf("PASS %s\n", name); }
    else { ++failed; printf("FAIL %s\n", name); }
}

}  // namespace

int main() {
    run("sort keys, missing values and stable ties", sort_keys_and_missing_values);
    run("all five orders on full fixture and capacity", sort_complete_fixture_and_capacity);
    run("installable-only availability policy", installable_only_policy);
    run("audited creator routes and restricted redirects", audited_creator_routes);
    run("future creator versions and bounded URL patterns", future_creator_versions);
    run("bounded fallback sequence and terminal failures", creator_fallback_order);
    run("local SD indicator, bounded prefilter and acquisition updates", local_sd_indicator_policy);
    run("fixed layout and memory bounds", fixed_layout_and_memory_bounds);
    run("checked asset and date parsing", checked_asset_and_date_parsing);
    run("actual structure ignores nested duplicates", actual_structure_ignores_nested_duplicates);
    run("FM-1 filtering and incomplete rejection", filters_non_fm1_and_rejects_incomplete_updates);
    run("external package filtering and package bounds", filters_external_packages_without_relaxing_package_bounds);
    run("cache headers offsets and legacy layout", cache_headers_offsets_and_legacy_layout);
    run("complete 13 December catalogue structure", complete_december_catalogue_structure);
    run("complete HUB3 creation offsets and validation", complete_hub3_creation_offsets_and_validation);
    run("safe HUB3 promotion and rollback", safe_hub3_promotion_and_rollback);
    run("validated cache session reuse and invalidation", validated_cache_session_reuse_and_invalidation);
    run("buffered string pool validation", buffered_string_pool_validation);
    run("bounded browse index category switching", bounded_browse_index_category_switching);
    run("SD category hints and ambiguity fallback", sd_category_hints_are_bounded_and_unambiguous);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}