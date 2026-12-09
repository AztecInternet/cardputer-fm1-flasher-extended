#pragma once

#include <stddef.h>
#include <stdint.h>

namespace installation_log {

static constexpr size_t MAX_FILENAME = 40;
static constexpr size_t MAX_PATH = 96;
static constexpr size_t MAX_LINE = 256;
static constexpr uint8_t MAX_PENDING_EVENTS = 24;
static constexpr uint8_t RETAINED_ATTEMPTS = 20;

enum Source : uint8_t {
    SOURCE_SD_CARD = 0,
    SOURCE_FIRMWARE_HUB,
};

struct Battery {
    bool known = false;
    uint8_t percent = 0;
    bool charging_known = false;
    bool charging = false;
};

struct Metadata {
    const char *application_version = nullptr;
    const char *operation_type = nullptr;
    Source source = SOURCE_SD_CARD;
    const char *firmware_filename = nullptr;
    const char *device_identification = nullptr;
    Battery battery;
};

class Storage {
public:
    virtual ~Storage() = default;
    virtual bool create(const char *path, const char *text) = 0;
    virtual bool append(const char *path, const char *text) = 0;
};

class Recorder {
public:
    bool begin(Storage *storage, const char *path, uint32_t identifier,
               uint32_t started_ms, const Metadata &metadata);
    void line(uint32_t now_ms, const char *label, const char *value);
    void queue(uint32_t now_ms, const char *text);
    void flush();
    void finish(uint32_t now_ms, const char *outcome);

    bool active() const { return active_; }
    bool storage_failed() const { return storage_failed_; }
    uint32_t identifier() const { return identifier_; }
    const char *path() const { return path_; }

private:
    struct PendingEvent {
        uint32_t elapsed_ms = 0;
        char text[MAX_LINE] = {};
    };

    bool write(const char *text);
    void formatted_line(uint32_t elapsed_ms, const char *label, const char *value);

    Storage *storage_ = nullptr;
    char path_[MAX_PATH] = {};
    uint32_t identifier_ = 0;
    uint32_t started_ms_ = 0;
    PendingEvent pending_[MAX_PENDING_EVENTS] = {};
    uint8_t pending_count_ = 0;
    uint32_t pending_overflow_elapsed_ms_ = 0;
    bool active_ = false;
    bool storage_failed_ = false;
    bool pending_overflow_ = false;
};

const char *source_name(Source source);
void activate(Recorder *recorder);
void deactivate(Recorder *recorder);
void capture(uint32_t now_ms, const char *text);
bool format_filename(uint32_t identifier, char *out, size_t capacity);
bool parse_filename(const char *name, uint32_t *identifier);
uint32_t next_identifier(const uint32_t *identifiers, size_t count);
bool retain_identifier(uint32_t identifier, const uint32_t *newest,
                       size_t newest_count);
void select_newest(const uint32_t *identifiers, size_t count, uint32_t *out,
                   size_t capacity, size_t *out_count);

}  // namespace installation_log