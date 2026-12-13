// Bounded USB-MIDI transport adapter for the portable official legacy OTA
// session engine. This layer contains no ESP-IDF or UI dependency.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "official_legacy_ota.h"

namespace official_legacy_ota_transport {

static constexpr size_t MAX_USB_MIDI_BYTES =
    ((official_legacy_ota::MAX_SYSEX + 2) / 3) * 4;
static constexpr size_t READ_BUFFER_SIZE = 256;

struct MidiInterface {
    uint8_t interface_number = 0;
    uint8_t in_endpoint = 0;
    uint8_t out_endpoint = 0;
    uint16_t in_max_packet_size = 0;
};

// Finds the first USB Audio/MIDI Streaming interface with bulk IN and OUT
// endpoints. The descriptor bytes are copied from the active configuration so
// host tests can exercise discovery without depending on ESP-IDF types.
bool discover_midi_interface(const uint8_t *configuration, size_t length,
                             MidiInterface *out);

// A monotonically increasing enumeration generation prevents a link opened for
// one USB device address from being treated as valid after detach/reconnect.
class ConnectionGeneration {
public:
    uint32_t attached();
    void detached();
    void opened();
    void closed();
    bool current() const;
    uint32_t generation() const { return generation_; }

private:
    uint32_t generation_ = 0;
    uint32_t opened_generation_ = 0;
    bool present_ = false;
    bool open_ = false;
};

enum IoResult : uint8_t {
    IO_OK = 0,
    IO_TIMED_OUT,
    IO_DISCONNECTED,
    IO_CANCELLED,
    IO_FAILED,
};

class Link {
public:
    virtual ~Link() = default;
    virtual IoResult open(uint32_t timeout_ms) = 0;
    virtual void close() = 0;
    virtual bool connected() const = 0;
    virtual IoResult write(const uint8_t *bytes, size_t length, uint32_t timeout_ms,
                           size_t *moved) = 0;
    virtual IoResult read(uint8_t *bytes, size_t capacity, uint32_t timeout_ms,
                          size_t *received) = 0;
    virtual uint32_t now_ms() const = 0;
    virtual bool cancelled() const = 0;
    virtual IoResult delay_ms(uint32_t duration_ms) = 0;
};

// Converts one complete F0...F7 SysEx message to USB-MIDI event packets on
// cable zero. The output length is always a multiple of four.
bool packetize(const uint8_t *sysex, size_t length, uint8_t *out,
               size_t capacity, size_t *out_length);

enum DecodeResult : uint8_t {
    DECODE_MORE = 0,
    DECODE_FRAME,
    DECODE_MALFORMED,
    DECODE_OVERSIZED,
};

class Decoder {
public:
    DecodeResult consume(const uint8_t event[4]);
    const uint8_t *frame() const { return frame_; }
    size_t length() const { return length_; }
    bool collecting() const { return collecting_; }
    void reset();

private:
    uint8_t frame_[official_legacy_ota::MAX_SYSEX] = {};
    size_t length_ = 0;
    bool collecting_ = false;
};

enum Result : uint8_t {
    RESULT_RUNNING = 0,
    RESULT_COMPLETE,
    RESULT_SESSION_FAILED,
    RESULT_TIMED_OUT,
    RESULT_CANCELLED_BEFORE_ACTIVATION,
    RESULT_INTERRUPTED_ACTIVE_UPDATE,
    RESULT_DISCONNECTED,
    RESULT_MALFORMED,
    RESULT_IO_FAILED,
    RESULT_INVALID_ARGUMENT,
};

enum Event : uint8_t {
    EVENT_USB_DISCONNECT_EXPECTED = 0,
    EVENT_USB_DISCONNECTED,
    EVENT_USB_RECONNECTED,
    EVENT_IO_TIMEOUT,
    EVENT_IO_FAILED,
    EVENT_MALFORMED_TRANSFER,
};
using EventCallback = void (*)(void *context, Event event, uint32_t now_ms);
using ServiceCallback = void (*)(void *context);

class Adapter {
public:
    explicit Adapter(Link &link) : link_(link) {}

    Result start(official_legacy_ota::Session *session,
                 const fm1_fwsc_package::Package &package,
                 const official_legacy_ota::SessionConfig &config,
                 const official_legacy_ota::Selection &selection,
                 uint32_t device_timeout_ms,
                 official_legacy_ota::ProgressCallback progress = nullptr,
                 void *progress_context = nullptr,
                 EventCallback events = nullptr,
                 void *event_context = nullptr,
                 ServiceCallback service = nullptr,
                 void *service_context = nullptr);
    void close();

private:
    Result pump();
    Result process_action();
    Result send_frame(const uint8_t *sysex, size_t length);
    Result disconnected();
    Result io_failure(IoResult result);
    void notify(Event event);

    Link &link_;
    official_legacy_ota::Session *session_ = nullptr;
    official_legacy_ota::Action action_;
    Decoder decoder_;
    bool waiting_reconnect_ = false;
    EventCallback events_ = nullptr;
    void *event_context_ = nullptr;
    ServiceCallback service_ = nullptr;
    void *service_context_ = nullptr;
};

const char *result_text(Result result);
const char *event_text(Event event);

}  // namespace official_legacy_ota_transport