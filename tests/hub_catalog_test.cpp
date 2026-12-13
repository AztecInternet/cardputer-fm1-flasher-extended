#include "hub_catalog.h"

#include <stdio.h>
#include <string.h>

#include <fstream>
#include <limits>
#include <string>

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
        const char *name_line;
        const char *pkg_line;
        const char *size_line;
        const char *sha_line;
        const char *asset_line;
        const char *asset_pkg_line;
    };
    static const ExternalFixtureEntry EXTERNAL_FIXTURE_ENTRIES[] = {
        {
            "   \"name\": \"Miku-FM\",",
            "   \"pkg\": \"https://github.com/MichaelAPerry/MIKU-FM1/releases/download/v0.9/miku-fm-0.9.fwsc\",",
            "   \"size\": 612223,",
            "   \"sha256\": \"2b26a30b46fda4ed7aa7e1b13f33e93d9c822d6d33b39cbeb2d5375e638321b1\",",
            "   \"asset\": \"768115209 2026-11-19T15:01:15Z\",",
            "   \"assetPkg\": \"miku-fm-[\\\\d.]+\\\\.fwsc\",",
        },
        {
            "   \"name\": \"FM-2000\",",
            "   \"pkg\": \"https://github.com/Disorientator/fm2000/releases/download/v1.3.2/fm-2000-1.3.2.fwsc\",",
            "   \"size\": 487988,",
            "   \"sha256\": \"c928e6830ebf7a9db25e1424bb888a52aab881ea3d1156d80b3ca13a9ba9a248\",",
            "   \"asset\": \"871877442 2026-12-12T21:35:09Z\",",
            "   \"assetPkg\": \"fm-2000-[\\\\d.]+\\\\.fwsc\",",
        },
        {
            "   \"name\": \"OG Synth\",",
            "   \"pkg\": \"https://github.com/mikejohnsonbeats/OG-Synth-source/releases/download/v3.1.0/ogs-3.1.0.fwsc\",",
            "   \"size\": 693780,",
            "   \"sha256\": \"019fc7911123ed194100a2688773e455ec9286b9900bda6a151d40fbb554eafd\",",
            "   \"asset\": \"870609443 2026-12-12T15:19:37Z\",",
            "   \"assetPkg\": \"ogs-[\\\\d.]+\\\\.fwsc\",",
        },
        {
            "   \"name\": \"πToresQ\",",
            "   \"pkg\": \"https://github.com/timomacquis/piToresQ-FM1-Public/releases/download/v0.1.2/toresq-0.1.2-public-skin-clair.fwsc\",",
            "   \"size\": 616059,",
            "   \"sha256\": \"a5ae2276a7a1f61c0827225df998ec19b728202089002a9d9f14b44349e283cf\",",
            "   \"asset\": \"865928028 2026-12-11T15:14:49Z\",",
            "   \"assetPkg\": \"toresq-[\\\\d.]+[\\\\w.-]*\\\\.fwsc\",",
        },
    };
    static constexpr uint8_t ALL_EXTERNAL_FIELDS = 0x1F;

    std::ifstream input("/tmp/fwh-catalog.json");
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
            if (line == expected.pkg_line) external_fields[current_external] |= 1u << 0;
            else if (line == expected.size_line) external_fields[current_external] |= 1u << 1;
            else if (line == expected.sha_line) external_fields[current_external] |= 1u << 2;
            else if (line == expected.asset_line) external_fields[current_external] |= 1u << 3;
            else if (line == expected.asset_pkg_line) external_fields[current_external] |= 1u << 4;
        }

        hub_catalog::ParsedEntry entry;
        const hub_catalog::ConsumeResult result = parser.consume_line(line.c_str(), &entry, error, sizeof error);
        CHECK(result != hub_catalog::CONSUME_ERROR);
        if (result != hub_catalog::CONSUME_ENTRY) continue;
        for (size_t i = 0; i < sizeof EXTERNAL_FIXTURE_ENTRIES / sizeof EXTERNAL_FIXTURE_ENTRIES[0]; ++i) {
            const char *name = EXTERNAL_FIXTURE_ENTRIES[i].name_line + strlen("   \"name\": \"");
            const size_t name_length = strlen(EXTERNAL_FIXTURE_ENTRIES[i].name_line) -
                                       strlen("   \"name\": \"") - strlen("\",");
            if (strlen(entry.record.entry.name) == name_length &&
                strncmp(entry.record.entry.name, name, name_length) == 0)
                external_emitted[i] = true;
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
        CHECK(external_fields[i] == ALL_EXTERNAL_FIELDS);
        CHECK(!external_emitted[i]);
    }
    CHECK(stats.entries == 470);
    CHECK(stats.normalized_bytes == 21949);
    CHECK(stats.stored_bytes >= stats.normalized_bytes);
    CHECK(stats.stored_bytes <= stats.normalized_bytes + 4 * stats.entries);
    CHECK(stats.tag_only_without_asset_pkg == 6);
    return true;
}

void run(const char *name, bool (*test)()) {
    if (test()) { ++passed; printf("PASS %s\n", name); }
    else { ++failed; printf("FAIL %s\n", name); }
}

}  // namespace

int main() {
    run("fixed layout and memory bounds", fixed_layout_and_memory_bounds);
    run("checked asset and date parsing", checked_asset_and_date_parsing);
    run("actual structure ignores nested duplicates", actual_structure_ignores_nested_duplicates);
    run("FM-1 filtering and incomplete rejection", filters_non_fm1_and_rejects_incomplete_updates);
    run("external package filtering and package bounds", filters_external_packages_without_relaxing_package_bounds);
    run("cache headers offsets and legacy layout", cache_headers_offsets_and_legacy_layout);
    run("complete 13 December catalogue structure", complete_december_catalogue_structure);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}