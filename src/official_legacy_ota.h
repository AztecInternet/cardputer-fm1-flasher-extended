// Portable reference-compatible FM-1 request-driven OTA engine.
// The historical namespace is retained temporarily for Task 4.12B.2 linkage.
// This module grants no physical execution authority.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "fm1_fwsc_package.h"
#include "ota_capability.h"

namespace official_legacy_ota {

static constexpr size_t MAX_PAYLOAD = 520;
static constexpr size_t MAX_SYSEX = 608;
static constexpr size_t IDENTITY_SIZE = 64;
static constexpr size_t BUILD_HASH_SIZE = ota_capability::BUILD_HASH_SIZE;
static constexpr uint32_t LOADER_FINISH = 0xE0000000u;
static constexpr uint32_t APPLICATION_FINISH = 0xF0000000u;
static constexpr uint32_t FLASH_HEAD_SIZE = 0x4000u;
static constexpr uint32_t MAX_RECONNECT_MS = 20000u;

enum CapabilityObservation : uint8_t {
    CAPABILITY_NOT_OBSERVED = 0, CAPABILITY_VALID, CAPABILITY_TIMED_OUT,
    CAPABILITY_MALFORMED, CAPABILITY_UNSUPPORTED, CAPABILITY_TRANSPORT_FAILED,
    CAPABILITY_RESCUE_LOADER,
};

enum Mode : uint8_t {
    MODE_BLOCKED = 0, MODE_TAGGED, MODE_LEGACY, MODE_COMMUNITY,
    MODE_MIGRATION, MODE_LOADER,
};

enum UpdaterRestriction : uint8_t {
    UPDATER_RESTRICTION_UNKNOWN = 0, UPDATER_ACCEPTS_ANY,
    UPDATER_REQUIRES_MATCHING_HEAD, UPDATER_REQUIRES_OFFICIAL_MATCHING_HEAD,
};

struct TargetObservation {
    const char *identity = nullptr;
    CapabilityObservation capability_status = CAPABILITY_NOT_OBSERVED;
    ota_capability::Capability capability;
    bool force_confirmed = false;
    bool rescue_loader = false;
    UpdaterRestriction updater_restriction = UPDATER_RESTRICTION_UNKNOWN;
    bool current_flash_head_known = false;
    uint16_t current_flash_head = 0;
};

struct SessionConfig {
    bool has_build_hash = false;
    uint8_t build_hash[BUILD_HASH_SIZE] = {};
    uint8_t family = 7;
    uint32_t loader_idle_ms = 10000;
    uint32_t application_idle_ms = 180000;
    uint32_t reconnect_ms = MAX_RECONNECT_MS;
    uint32_t settle_ms = 600;
    uint32_t community_kick_wait_ms = 2000;
    uint32_t community_pace_ms = 10;
};

struct Selection {
    Mode mode = MODE_BLOCKED;
    bool confirmation_required = false;
    bool community_timing = false;
    bool same_build = false;
    uint8_t family = 0;
    ota_capability::Capability capability;
    char target_identity[IDENTITY_SIZE] = {};
    char loader_identity[IDENTITY_SIZE] = {};
    char reason[128] = {};
};

bool select_mode(const fm1_fwsc_package::Package &package,
                 const SessionConfig &config, const TargetObservation &target,
                 Selection *out);
bool package_uses_official_loader(const fm1_fwsc_package::Package &package, bool *official);
bool package_flash_head(const fm1_fwsc_package::Package &package, uint16_t *crc);

struct Packet {
    uint8_t command = 0;
    uint16_t length = 0;
    uint8_t data[MAX_PAYLOAD] = {};
};

bool parse_frame(const uint8_t *sysex, size_t length, Packet *out);
bool make_frame(uint8_t command, const uint8_t *payload, size_t payload_length,
                uint8_t *out, size_t capacity, size_t *out_length);

enum Stage : uint8_t {
    STAGE_IDENTIFY = 0, STAGE_AUTHORIZE, STAGE_LOADER, STAGE_RECONNECT_LOADER,
    STAGE_APPLICATION, STAGE_RECONNECT_APPLICATION, STAGE_VERIFY, STAGE_DONE,
};
using ProgressCallback = void (*)(void *context, Stage stage, uint8_t percent);

enum ActionType : uint8_t {
    ACTION_NONE = 0, ACTION_SEND_FRAME, ACTION_CLOSE_AND_WAIT_RECONNECT,
    ACTION_COMPLETE, ACTION_STOCK_RESTORE_REQUIRED, ACTION_FAILED,
};
struct Action {
    ActionType type = ACTION_NONE;
    uint16_t length = 0;
    // Reference community timing waits after the activation kick but before
    // each command-0x30 response. Keep those two phases explicit.
    uint32_t pre_send_delay_ms = 0;
    uint32_t post_send_delay_ms = 0;
    uint8_t bytes[MAX_SYSEX] = {};
};

enum State : uint8_t {
    STATE_IDLE = 0, STATE_PRECHECK_IDENTITY, STATE_RECHECK_CAPABILITY,
    STATE_ARM_ACK, STATE_LOADER_TRANSFER, STATE_LOADER_SETTLE,
    STATE_LOADER_RECONNECT, STATE_LOADER_IDENTITY, STATE_LOADER_TRANSFER_RECONNECT,
    STATE_LOADER_TRANSFER_IDENTITY, STATE_APPLICATION_TRANSFER,
    STATE_APPLICATION_SETTLE, STATE_APPLICATION_RECONNECT,
    STATE_APPLICATION_TRANSFER_RECONNECT, STATE_APPLICATION_TRANSFER_IDENTITY,
    STATE_FINAL_IDENTITY, STATE_FINAL_CAPABILITY, STATE_COMPLETE, STATE_FAILED,
};

enum Failure : uint8_t {
    FAILURE_NONE = 0, FAILURE_INVALID_ARGUMENT, FAILURE_MALFORMED_FRAME,
    FAILURE_IDENTITY_TIMEOUT, FAILURE_IDENTITY_CHANGED, FAILURE_CAPABILITY_CHANGED,
    FAILURE_AUTHORIZATION_REFUSED, FAILURE_UNEXPECTED_IDENTITY,
    FAILURE_UNEXPECTED_DISCONNECT, FAILURE_RECONNECT_TIMEOUT,
    FAILURE_RECONNECT_IDENTITY,
    FAILURE_TRANSFER_TIMEOUT, FAILURE_REQUEST_LENGTH, FAILURE_REQUEST_RANGE,
    FAILURE_STAGE_MISMATCH, FAILURE_PACKAGE_READ, FAILURE_FINAL_VERIFICATION,
};

class Session {
public:
    bool begin(const fm1_fwsc_package::Package &package, const SessionConfig &config,
               const Selection &selection, uint32_t now_ms, Action *action,
               ProgressCallback progress = nullptr, void *progress_context = nullptr);
    bool receive(const uint8_t *sysex, size_t length, uint32_t now_ms, Action *action);
    bool tick(uint32_t now_ms, Action *action);
    bool disconnected(uint32_t now_ms, Action *action);
    bool reconnected(uint32_t now_ms, Action *action);
    State state() const { return state_; }
    Failure failure() const { return failure_; }
    Mode mode() const { return selection_.mode; }
    bool activated() const { return activated_; }
    const char *expected_identity() const { return package_.product; }
    bool final_identity_valid() const { return final_identity_[0] != 0; }
    const char *final_identity() const { return final_identity_; }
    bool final_capability_valid() const { return final_capability_valid_; }
    const ota_capability::Capability &final_capability() const { return final_capability_; }
    const char *failure_text() const;

private:
    bool emit_query(uint8_t command, Action *action);
    bool emit_activation(uint32_t now_ms, Action *action);
    bool emit_arm(uint32_t now_ms, Action *action);
    bool emit_transfer_response(const Packet &packet, uint32_t address,
                                uint32_t length, uint32_t now_ms, Action *action);
    bool handle_identity(const Packet &packet, uint32_t now_ms, Action *action);
    bool handle_transfer(const Packet &packet, uint32_t now_ms, Action *action);
    bool start_loader(uint32_t now_ms, Action *action);
    bool start_application(uint32_t now_ms, Action *action);
    bool resume_transfer(State state, uint32_t now_ms, Action *action);
    bool finish_application_identity(const char *identity, uint32_t now_ms,
                                     Action *action);
    bool fail(Failure failure, Action *action);
    void begin_reconnect(State state, Stage stage, uint8_t percent,
                         uint32_t now_ms, Action *action);
    void begin_wait(uint32_t now_ms, uint32_t duration_ms);
    void report(Stage stage, uint8_t percent);
    void mark_progress(uint32_t address, uint32_t length);
    uint32_t transfer_idle() const;
    uint32_t transfer_finish() const;

    fm1_fwsc_package::Package package_;
    SessionConfig config_;
    Selection selection_;
    State state_ = STATE_IDLE;
    Failure failure_ = FAILURE_NONE;
    bool activated_ = false;
    bool final_capability_valid_ = false;
    char final_identity_[IDENTITY_SIZE] = {};
    ota_capability::Capability final_capability_;
    uint8_t identity_attempts_ = 0;
    uint8_t progress_percent_ = 0;
    uint32_t deadline_ = 0;
    uint32_t transfer_started_ = 0;
    uint32_t transfer_last_request_ = 0;
    uint8_t covered_[1024] = {};
    uint16_t covered_blocks_ = 0;
    ProgressCallback progress_ = nullptr;
    void *progress_context_ = nullptr;
};

const char *mode_name(Mode mode);

}  // namespace official_legacy_ota