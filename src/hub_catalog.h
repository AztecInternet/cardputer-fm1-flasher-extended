#pragma once

#include <stddef.h>
#include <stdint.h>

namespace hub_catalog {

static constexpr uint32_t HUB2_MAGIC = 0x48554232;  // "HUB2"
static constexpr uint32_t HUB3_MAGIC = 0x48554233;  // "HUB3"
static constexpr uint16_t HUB3_VERSION = 1;
static constexpr uint32_t HUB3_COMPLETE = 0x434F4D50;  // "COMP"
static constexpr uint16_t MAX_ENTRIES = 1024;
static constexpr uint16_t MAX_RAM_ENTRIES = 60;
static constexpr size_t RAM_STRING_ARENA_SIZE = 6 * 1024;
static constexpr uint16_t NO_STRING = 0xFFFF;

enum ChipCompat : uint8_t { CHIP_OLD = 0, CHIP_NEW = 1, CHIP_ANY = 2 };

struct __attribute__((packed)) HubEntry {
    char name[32];
    char author[36];
    char version[24];
    char pkg[88];
    char sha256[65];
    char kind[16];
    char what[220];
    uint32_t size;
    uint16_t stars;
    uint8_t chip;
};

enum MetadataFlag : uint16_t {
    META_REPO_PRESENT = 1u << 0,
    META_ASSET_PRESENT = 1u << 1,
    META_ASSET_VALID = 1u << 2,
    META_TAG_PRESENT = 1u << 3,
    META_RELEASE_PRESENT = 1u << 4,
    META_RELEASE_DERIVED = 1u << 5,
    META_ASSET_PKG_PRESENT = 1u << 6,
    META_INSTALLS_PRESENT = 1u << 7,
    META_INSTALLS7_PRESENT = 1u << 8,
    META_ADDED_PRESENT = 1u << 9,
    META_PUBLISHED_PRESENT = 1u << 10,
};

struct __attribute__((packed)) HubMetadata {
    uint64_t asset_id;
    uint32_t installs;
    uint32_t installs7;
    uint32_t published_utc;
    uint16_t added_days;
    uint16_t flags;
    uint16_t repo_offset;
    uint16_t tag_offset;
    uint16_t release_offset;
    uint16_t asset_pkg_offset;
};

struct __attribute__((packed)) HubRecord {
    HubEntry entry;
    HubMetadata metadata;
};

struct __attribute__((packed)) Hub2Header {
    uint32_t magic;
    uint32_t count;
};

struct __attribute__((packed)) Hub3Header {
    uint32_t magic;
    uint16_t version;
    uint16_t header_size;
    uint16_t record_size;
    uint16_t capacity;
    uint32_t count;
    uint32_t strings_size;
    uint32_t state;
    uint32_t reserved0;
    uint32_t reserved1;
};

struct ParsedEntry {
    HubRecord record{};
    char package_reference[257]{};
    char repo[97]{};
    char tag[97]{};
    char release[193]{};
    char asset_pkg[129]{};
    bool eligible = false;
};

enum ConsumeResult : uint8_t {
    CONSUME_OK = 0,
    CONSUME_ENTRY = 1,
    CONSUME_DONE = 2,
    CONSUME_ERROR = 3,
};

class Parser {
  public:
    void reset();
    ConsumeResult consume_line(const char *line, ParsedEntry *entry,
                               char *error, size_t error_size);
    bool finish(char *error, size_t error_size) const;

  private:
    enum ArrayField : uint8_t { ARRAY_NONE = 0, ARRAY_KIND, ARRAY_DEVICES };

    ParsedEntry current_{};
    bool in_firmwares_ = false;
    bool done_ = false;
    bool root_closed_ = false;
    bool in_entry_ = false;
    bool malformed_ = false;
    bool supports_fm1_ = false;
    bool package_candidate_ = false;
    bool size_present_ = false;
    bool field_error_ = false;
    uint8_t object_depth_ = 0;
    ArrayField array_field_ = ARRAY_NONE;

    void begin_entry();
    bool finish_entry(ParsedEntry *entry, char *error, size_t error_size);
};

bool parse_asset_id(const char *value, uint64_t *asset_id);
bool parse_added_date(const char *value, uint16_t *days);
bool parse_published_time(const char *value, uint32_t *utc_seconds);
bool canonical_release(const char *repo, const char *tag, const char *release);
bool github_release_asset_filename(const char *repo, const char *url,
                                   char *filename, size_t filename_size);
bool valid_sha256(const char *value);
size_t stored_string_bytes(const ParsedEntry &entry);
bool assign_string_offsets(ParsedEntry *entry, uint16_t base_offset,
                           uint16_t *end_offset);
bool valid_hub2_header(const Hub2Header &header, uint32_t file_size);
bool valid_hub3_header(const Hub3Header &header, uint32_t file_size);
bool valid_hub3_record(const HubRecord &record, uint32_t strings_size);
uint32_t hub3_records_end(const Hub3Header &header);

static_assert(sizeof(HubEntry) == 488, "HUB2 core layout changed");
static_assert(sizeof(HubMetadata) == 32, "HUB3 metadata layout changed");
static_assert(sizeof(HubRecord) == 520, "HUB3 record layout changed");
static_assert(sizeof(Hub3Header) == 32, "HUB3 header layout changed");

}  // namespace hub_catalog