#include "official_legacy_ota_transport.h"

#include <string.h>

namespace official_legacy_ota_transport {

namespace {

static constexpr uint32_t IO_SLICE_MS = 250;
static constexpr uint32_t WRITE_TIMEOUT_MS = 5000;
static constexpr uint32_t DISCONNECT_CONFIRM_MS = 20;

size_t event_count(uint8_t cin) {
    if (cin == 0x04 || cin == 0x07) return 3;
    if (cin == 0x06) return 2;
    if (cin == 0x05) return 1;
    return 0;
}

}  // namespace

bool discover_midi_interface(const uint8_t *configuration, size_t length,
                             MidiInterface *out) {
    if (!configuration || !out || length < 9) return false;
    MidiInterface current;
    bool midi = false;
    for (size_t at = 0; at + 2 <= length;) {
        const uint8_t descriptor_length = configuration[at];
        if (descriptor_length < 2 || descriptor_length > length - at) return false;
        const uint8_t descriptor_type = configuration[at + 1];
        if (descriptor_type == 0x04 && descriptor_length >= 9) {
            if (midi && current.in_endpoint && current.out_endpoint) {
                *out = current;
                return true;
            }
            midi = configuration[at + 5] == 0x01 && configuration[at + 6] == 0x03;
            current = MidiInterface{};
            if (midi) current.interface_number = configuration[at + 2];
        } else if (descriptor_type == 0x05 && descriptor_length >= 7 && midi &&
                   (configuration[at + 3] & 0x03) == 0x02) {
            const uint8_t endpoint = configuration[at + 2];
            if (endpoint & 0x80) {
                current.in_endpoint = endpoint;
                current.in_max_packet_size =
                    static_cast<uint16_t>(configuration[at + 4]) |
                    static_cast<uint16_t>(configuration[at + 5] << 8);
            } else {
                current.out_endpoint = endpoint;
            }
        }
        at += descriptor_length;
    }
    if (!midi || !current.in_endpoint || !current.out_endpoint) return false;
    *out = current;
    return true;
}

uint32_t ConnectionGeneration::attached() {
    ++generation_;
    if (!generation_) ++generation_;
    present_ = true;
    open_ = false;
    opened_generation_ = 0;
    return generation_;
}

void ConnectionGeneration::detached() {
    present_ = false;
    open_ = false;
    opened_generation_ = 0;
}

void ConnectionGeneration::opened() {
    open_ = present_;
    opened_generation_ = open_ ? generation_ : 0;
}

void ConnectionGeneration::closed() {
    open_ = false;
    opened_generation_ = 0;
}

bool ConnectionGeneration::current() const {
    return present_ && open_ && opened_generation_ == generation_;
}

bool packetize(const uint8_t *sysex, size_t length, uint8_t *out,
               size_t capacity, size_t *out_length) {
    if (out_length) *out_length = 0;
    if (!sysex || !out || !out_length || length < 2 ||
        length > official_legacy_ota::MAX_SYSEX || sysex[0] != 0xF0 ||
        sysex[length - 1] != 0xF7) return false;
    for (size_t i = 1; i + 1 < length; ++i) {
        if (sysex[i] > 0x7F) return false;
    }
    size_t at = 0;
    size_t used = 0;
    while (at < length) {
        const size_t left = length - at;
        const size_t take = left > 3 ? 3 : left;
        const uint8_t cin = left > 3 ? 0x04 : take == 1 ? 0x05 : take == 2 ? 0x06 : 0x07;
        if (used + 4 > capacity) return false;
        out[used++] = cin;
        out[used++] = sysex[at];
        out[used++] = take > 1 ? sysex[at + 1] : 0;
        out[used++] = take > 2 ? sysex[at + 2] : 0;
        at += take;
    }
    *out_length = used;
    return true;
}

void Decoder::reset() {
    length_ = 0;
    collecting_ = false;
}

DecodeResult Decoder::consume(const uint8_t event[4]) {
    if (!event) return DECODE_MALFORMED;
    const uint8_t cin = event[0] & 0x0F;
    const size_t count = event_count(cin);
    if (!count) return DECODE_MORE;  // unrelated MIDI traffic
    const bool ends = cin >= 0x05 && cin <= 0x07;

    if (!collecting_ && event[1] != 0xF0) return DECODE_MORE;
    if (collecting_ && event[1] == 0xF0) {
        reset();
        return DECODE_MALFORMED;
    }
    if (!collecting_) collecting_ = true;

    for (size_t i = 0; i < count; ++i) {
        const uint8_t byte = event[1 + i];
        const bool frame_start = length_ == 0 && i == 0 && byte == 0xF0;
        if (i != 0 && byte == 0xF0) {
            reset();
            return DECODE_MALFORMED;
        }
        if (byte == 0xF7 && (!ends || i + 1 != count)) {
            reset();
            return DECODE_MALFORMED;
        }
        if (byte > 0x7F && byte != 0xF7 && !frame_start) {
            reset();
            return DECODE_MALFORMED;
        }
        if (length_ >= sizeof frame_) {
            reset();
            return DECODE_OVERSIZED;
        }
        frame_[length_++] = byte;
    }

    if (ends) {
        if (event[count] == 0xF7) {
            collecting_ = false;
            return DECODE_FRAME;
        }
        reset();
        return DECODE_MALFORMED;
    }
    return DECODE_MORE;
}

Result Adapter::start(official_legacy_ota::Session *session,
                      const fm1_fwsc_package::Package &package,
                      const official_legacy_ota::SessionConfig &config,
                      const official_legacy_ota::Selection &selection,
                      uint32_t device_timeout_ms,
                      official_legacy_ota::ProgressCallback progress,
                      void *progress_context,
                      EventCallback events,
                      void *event_context,
                      ServiceCallback service,
                      void *service_context) {
    if (session_ || link_.connected()) close();
    else {
        action_ = official_legacy_ota::Action{};
        decoder_.reset();
        waiting_reconnect_ = false;
    }
    if (!session || device_timeout_ms == 0) return RESULT_INVALID_ARGUMENT;
    events_ = events;
    event_context_ = event_context;
    service_ = service;
    service_context_ = service_context;
    session_ = session;
    const IoResult opened = link_.open(device_timeout_ms);
    if (opened != IO_OK) return io_failure(opened);
    if (!session_->begin(package, config, selection, link_.now_ms(), &action_,
                         progress, progress_context)) {
        close();
        return RESULT_SESSION_FAILED;
    }
    return pump();
}

void Adapter::close() {
    link_.close();
    session_ = nullptr;
    action_ = official_legacy_ota::Action{};
    decoder_.reset();
    waiting_reconnect_ = false;
    events_ = nullptr;
    event_context_ = nullptr;
    service_ = nullptr;
    service_context_ = nullptr;
}

void Adapter::notify(Event event) {
    if (events_) events_(event_context_, event, link_.now_ms());
}

Result Adapter::send_frame(const uint8_t *sysex, size_t length) {
    uint8_t usb_midi[MAX_USB_MIDI_BYTES];
    size_t usb_length = 0;
    if (!packetize(sysex, length, usb_midi, sizeof usb_midi, &usb_length)) {
        notify(EVENT_MALFORMED_TRANSFER);
        return RESULT_MALFORMED;
    }
    size_t sent = 0;
    while (sent < usb_length) {
        if (link_.cancelled()) return io_failure(IO_CANCELLED);
        size_t moved = 0;
        const IoResult result = link_.write(usb_midi + sent, usb_length - sent,
                                            WRITE_TIMEOUT_MS, &moved);
        if (result == IO_DISCONNECTED) return disconnected();
        if (result != IO_OK) {
            // A firmware handover can complete the USB transfer with a generic
            // host error just before the asynchronous detach event becomes
            // visible. Only reclassify that error when the link independently
            // confirms the device has gone; a persistent I/O error remains
            // terminal and the session still decides whether this protocol
            // state is safe to reconnect.
            if (result == IO_FAILED) {
                if (link_.connected()) {
                    const IoResult observed = link_.delay_ms(DISCONNECT_CONFIRM_MS);
                    if (observed != IO_OK) return io_failure(observed);
                }
                if (!link_.connected()) return disconnected();
            }
            return io_failure(result);
        }
        if (moved == 0 || moved > usb_length - sent || moved % 4 != 0)
            return io_failure(IO_FAILED);
        sent += moved;
    }
    return RESULT_RUNNING;
}

Result Adapter::process_action() {
    switch (action_.type) {
        case official_legacy_ota::ACTION_NONE:
            return RESULT_RUNNING;
        case official_legacy_ota::ACTION_SEND_FRAME: {
            if (action_.pre_send_delay_ms) {
                const IoResult delayed = link_.delay_ms(action_.pre_send_delay_ms);
                if (delayed != IO_OK) return io_failure(delayed);
            }
            const Result sent = send_frame(action_.bytes, action_.length);
            if (sent != RESULT_RUNNING) return sent;
            if (action_.post_send_delay_ms) {
                const IoResult delayed = link_.delay_ms(action_.post_send_delay_ms);
                if (delayed != IO_OK) return io_failure(delayed);
            }
            action_ = official_legacy_ota::Action{};
            return RESULT_RUNNING;
        }
        case official_legacy_ota::ACTION_CLOSE_AND_WAIT_RECONNECT:
            notify(EVENT_USB_DISCONNECT_EXPECTED);
            link_.close();
            if (service_) service_(service_context_);
            decoder_.reset();
            waiting_reconnect_ = true;
            action_ = official_legacy_ota::Action{};
            return RESULT_RUNNING;
        case official_legacy_ota::ACTION_COMPLETE:
            close();
            return RESULT_COMPLETE;
        case official_legacy_ota::ACTION_STOCK_RESTORE_REQUIRED:
            close();
            return RESULT_SESSION_FAILED;
        case official_legacy_ota::ACTION_FAILED:
            close();
            return RESULT_SESSION_FAILED;
        default:
            close();
            return RESULT_INVALID_ARGUMENT;
    }
}

Result Adapter::pump() {
    uint8_t input[READ_BUFFER_SIZE];
    for (;;) {
        if (!session_) return RESULT_INVALID_ARGUMENT;
        if (link_.cancelled()) return io_failure(IO_CANCELLED);

        const Result action_result = process_action();
        if (action_result != RESULT_RUNNING) return action_result;

        if (waiting_reconnect_) {
            const IoResult opened = link_.open(IO_SLICE_MS);
            if (opened == IO_OK) {
                waiting_reconnect_ = false;
                notify(EVENT_USB_RECONNECTED);
                if (!session_->reconnected(link_.now_ms(), &action_)) {
                    close();
                    return RESULT_SESSION_FAILED;
                }
                continue;
            }
            if (opened != IO_TIMED_OUT) return io_failure(opened);
            if (!session_->tick(link_.now_ms(), &action_)) {
                close();
                return RESULT_SESSION_FAILED;
            }
            continue;
        }

        size_t received = 0;
        const IoResult read = link_.read(input, sizeof input, IO_SLICE_MS, &received);
        if (read == IO_TIMED_OUT) {
            if (!session_->tick(link_.now_ms(), &action_)) {
                close();
                return RESULT_SESSION_FAILED;
            }
            continue;
        }
        if (read == IO_DISCONNECTED) {
            const Result result = disconnected();
            if (result != RESULT_RUNNING) return result;
            continue;
        }
        if (read != IO_OK) return io_failure(read);
        if (received == 0 || received > sizeof input) return io_failure(IO_FAILED);
        if (received % 4 != 0) {
            notify(EVENT_MALFORMED_TRANSFER);
            close();
            return RESULT_MALFORMED;
        }

        for (size_t at = 0; at < received; at += 4) {
            const DecodeResult decoded = decoder_.consume(input + at);
            if (decoded == DECODE_MALFORMED || decoded == DECODE_OVERSIZED) {
                notify(EVENT_MALFORMED_TRANSFER);
                close();
                return RESULT_MALFORMED;
            }
            if (decoded == DECODE_FRAME) {
                if (!session_->receive(decoder_.frame(), decoder_.length(),
                                       link_.now_ms(), &action_)) {
                    decoder_.reset();
                    close();
                    return RESULT_SESSION_FAILED;
                }
                decoder_.reset();
                const Result action_result = process_action();
                if (action_result != RESULT_RUNNING) return action_result;
                if (waiting_reconnect_) break;
            }
        }
        // Successful USB reads may contain unrelated MIDI or protocol frames
        // that the current session state deliberately ignores. They must not
        // suppress transfer and reconnect deadlines. Process the complete
        // batch first so a valid request can renew its transfer idle clock,
        // then service the authoritative session timeout state.
        if (!waiting_reconnect_ && !session_->tick(link_.now_ms(), &action_)) {
            close();
            return RESULT_SESSION_FAILED;
        }
    }
}

Result Adapter::disconnected() {
    const uint32_t now_ms = link_.now_ms();
    notify(EVENT_USB_DISCONNECTED);
    link_.close();
    if (service_) service_(service_context_);
    decoder_.reset();
    action_ = official_legacy_ota::Action{};
    if (!session_ || !session_->disconnected(now_ms, &action_)) {
        close();
        return RESULT_SESSION_FAILED;
    }
    waiting_reconnect_ = true;
    action_ = official_legacy_ota::Action{};
    return RESULT_RUNNING;
}

Result Adapter::io_failure(IoResult result) {
    const bool active = session_ && session_->activated();
    if (result == IO_TIMED_OUT) notify(EVENT_IO_TIMEOUT);
    else if (result == IO_DISCONNECTED) notify(EVENT_USB_DISCONNECTED);
    else if (result == IO_FAILED) notify(EVENT_IO_FAILED);
    close();
    switch (result) {
        case IO_TIMED_OUT: return RESULT_TIMED_OUT;
        case IO_CANCELLED: return active ? RESULT_INTERRUPTED_ACTIVE_UPDATE
                                         : RESULT_CANCELLED_BEFORE_ACTIVATION;
        case IO_DISCONNECTED: return RESULT_DISCONNECTED;
        default: return RESULT_IO_FAILED;
    }
}

const char *result_text(Result result) {
    switch (result) {
        case RESULT_RUNNING: return "running";
        case RESULT_COMPLETE: return "complete";
        case RESULT_SESSION_FAILED: return "OTA session failed";
        case RESULT_TIMED_OUT: return "USB-MIDI operation timed out";
        case RESULT_CANCELLED_BEFORE_ACTIVATION: return "cancelled before OTA activation";
        case RESULT_INTERRUPTED_ACTIVE_UPDATE: return "active OTA update was interrupted";
        case RESULT_DISCONNECTED: return "USB-MIDI device disconnected";
        case RESULT_MALFORMED: return "malformed USB-MIDI SysEx transfer";
        case RESULT_IO_FAILED: return "USB-MIDI transport failed";
        default: return "invalid transport argument";
    }
}

const char *event_text(Event event) {
    switch (event) {
        case EVENT_USB_DISCONNECT_EXPECTED: return "USB disconnect requested for OTA stage transition";
        case EVENT_USB_DISCONNECTED: return "USB device disconnected";
        case EVENT_USB_RECONNECTED: return "USB device reconnected";
        case EVENT_IO_TIMEOUT: return "USB-MIDI I/O timed out";
        case EVENT_IO_FAILED: return "USB-MIDI I/O failed";
        case EVENT_MALFORMED_TRANSFER: return "malformed USB-MIDI transfer observed";
        default: return "transport event";
    }
}

}  // namespace official_legacy_ota_transport