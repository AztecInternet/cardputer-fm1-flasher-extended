#include "installation_log.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace installation_log {
namespace {

Recorder *active_recorder = nullptr;

bool present(const char *text) { return text && text[0]; }

void append_text(char *out, size_t capacity, const char *format, ...) {
    if (!out || !capacity) return;
    const size_t used = strlen(out);
    if (used >= capacity - 1) return;
    va_list args;
    va_start(args, format);
    vsnprintf(out + used, capacity - used, format, args);
    va_end(args);
}

}  // namespace

const char *source_name(Source source) {
    return source == SOURCE_FIRMWARE_HUB ? "Firmware Hub" : "SD Card";
}

void activate(Recorder *recorder) { active_recorder = recorder; }

void deactivate(Recorder *recorder) {
    if (active_recorder == recorder) active_recorder = nullptr;
}

void capture(uint32_t now_ms, const char *text) {
    if (active_recorder) active_recorder->queue(now_ms, text);
}

bool format_filename(uint32_t identifier, char *out, size_t capacity) {
    if (!out || capacity < 20 || identifier == 0) return false;
    const int written = snprintf(out, capacity, "install-%09lu.log",
                                 static_cast<unsigned long>(identifier));
    return written > 0 && static_cast<size_t>(written) < capacity;
}

bool parse_filename(const char *name, uint32_t *identifier) {
    if (identifier) *identifier = 0;
    if (!name || strncmp(name, "install-", 8) != 0) return false;
    const char *digits = name + 8;
    uint32_t value = 0;
    size_t count = 0;
    while (*digits >= '0' && *digits <= '9') {
        const uint32_t digit = static_cast<uint32_t>(*digits - '0');
        if (value > 429496729u || (value == 429496729u && digit > 5u)) return false;
        value = value * 10u + digit;
        ++digits;
        ++count;
    }
    if (!count || strcmp(digits, ".log") != 0 || value == 0) return false;
    if (identifier) *identifier = value;
    return true;
}

uint32_t next_identifier(const uint32_t *identifiers, size_t count) {
    uint32_t maximum = 0;
    for (size_t i = 0; identifiers && i < count; ++i)
        if (identifiers[i] > maximum) maximum = identifiers[i];
    return maximum == UINT32_MAX ? 0 : maximum + 1;
}

void select_newest(const uint32_t *identifiers, size_t count, uint32_t *out,
                   size_t capacity, size_t *out_count) {
    if (out_count) *out_count = 0;
    if (!out || !capacity) return;
    size_t used = 0;
    for (size_t i = 0; identifiers && i < count; ++i) {
        const uint32_t value = identifiers[i];
        if (!value) continue;
        size_t at = 0;
        while (at < used && out[at] > value) ++at;
        if (at < used && out[at] == value) continue;
        if (used < capacity) ++used;
        if (at >= capacity) continue;
        for (size_t move = used - 1; move > at; --move) out[move] = out[move - 1];
        out[at] = value;
    }
    if (out_count) *out_count = used;
}

bool retain_identifier(uint32_t identifier, const uint32_t *newest,
                       size_t newest_count) {
    for (size_t i = 0; newest && i < newest_count; ++i)
        if (newest[i] == identifier) return true;
    return false;
}

bool Recorder::write(const char *text) {
    if (!active_ || storage_failed_ || !storage_ || !present(text)) return false;
    if (storage_->append(path_, text)) return true;
    storage_failed_ = true;
    return false;
}

bool Recorder::begin(Storage *storage, const char *path, uint32_t identifier,
                     uint32_t started_ms, const Metadata &metadata) {
    *this = Recorder{};
    storage_ = storage;
    identifier_ = identifier;
    started_ms_ = started_ms;
    if (!storage || !present(path) || strlen(path) >= sizeof path_ || !identifier) return false;
    snprintf(path_, sizeof path_, "%s", path);
    char header[640] = {};
    append_text(header, sizeof header, "FM-1 operation log\n");
    append_text(header, sizeof header, "Operation ID: %09lu\n", static_cast<unsigned long>(identifier));
    append_text(header, sizeof header, "Application version: %s\n",
                present(metadata.application_version) ? metadata.application_version : "not available");
    append_text(header, sizeof header, "Operation type: %s\n",
                present(metadata.operation_type) ? metadata.operation_type : "Firmware installation");
    append_text(header, sizeof header, "Operation source: %s\n", source_name(metadata.source));
    append_text(header, sizeof header, "Input filename: %s\n",
                present(metadata.firmware_filename) ? metadata.firmware_filename : "not available");
    append_text(header, sizeof header, "Device identification: %s\n",
                present(metadata.device_identification) ? metadata.device_identification : "not available");
    if (metadata.battery.known) {
        append_text(header, sizeof header, "Initial Cardputer battery: %u%%",
                    static_cast<unsigned>(metadata.battery.percent));
        if (metadata.battery.charging_known)
            append_text(header, sizeof header, " (%s)", metadata.battery.charging ? "charging" : "not charging");
        append_text(header, sizeof header, "\n");
    } else {
        append_text(header, sizeof header, "Initial Cardputer battery: unknown\n");
    }
    append_text(header, sizeof header, "Timestamp basis: elapsed time; no reliable wall clock available\n\n");
    active_ = true;
    if (!storage_->create(path_, header)) {
        storage_failed_ = true;
        active_ = false;
        return false;
    }
    line(started_ms, "Operation", "started");
    return true;
}

void Recorder::formatted_line(uint32_t elapsed_ms, const char *label, const char *value) {
    char line_text[MAX_LINE];
    snprintf(line_text, sizeof line_text, "[+%09lums] %s: %s\n",
             static_cast<unsigned long>(elapsed_ms), present(label) ? label : "Event",
             present(value) ? value : "not available");
    write(line_text);
}

void Recorder::line(uint32_t now_ms, const char *label, const char *value) {
    formatted_line(now_ms - started_ms_, label, value);
}

void Recorder::queue(uint32_t now_ms, const char *text) {
    if (!active_ || !present(text)) return;
    if (pending_count_ >= MAX_PENDING_EVENTS) {
        pending_overflow_ = true;
        pending_overflow_elapsed_ms_ = now_ms - started_ms_;
        return;
    }
    PendingEvent &event = pending_[pending_count_++];
    event.elapsed_ms = now_ms - started_ms_;
    snprintf(event.text, sizeof event.text, "%s", text);
}

void Recorder::flush() {
    for (uint8_t i = 0; i < pending_count_; ++i)
        formatted_line(pending_[i].elapsed_ms, "Event", pending_[i].text);
    pending_count_ = 0;
    if (pending_overflow_) {
        formatted_line(pending_overflow_elapsed_ms_, "Logger",
                       "some callback events were omitted because the bounded queue was full");
        pending_overflow_ = false;
        pending_overflow_elapsed_ms_ = 0;
    }
}

void Recorder::finish(uint32_t now_ms, const char *outcome) {
    if (!active_) return;
    flush();
    line(now_ms, "Final outcome", outcome);
    char elapsed[32];
    snprintf(elapsed, sizeof elapsed, "%lums", static_cast<unsigned long>(now_ms - started_ms_));
    line(now_ms, "Total elapsed operation time", elapsed);
    active_ = false;
    deactivate(this);
}

}  // namespace installation_log