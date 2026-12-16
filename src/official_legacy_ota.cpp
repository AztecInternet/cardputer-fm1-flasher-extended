#include "official_legacy_ota.h"

#include <stdio.h>
#include <string.h>

namespace official_legacy_ota {
namespace {

constexpr uint32_t MAX_REQUEST = 512;
constexpr uint32_t QUERY_MS = 1500;
constexpr uint32_t IDENTITY_QUERY_MS = 750;
constexpr uint8_t IDENTITY_ATTEMPTS = 3;
constexpr uint8_t FINAL_IDENTITY_ATTEMPTS = 16;
constexpr uint8_t VENDOR_LOADER_SHA256[32] = {
    0xef,0x1f,0x2d,0xb8,0x9b,0x01,0x1f,0xa5,0x3e,0x71,0xdf,0x36,0x3f,0x01,0x22,0xde,
    0x0e,0xa8,0x96,0x61,0x8c,0x53,0xfb,0x53,0xe8,0xda,0x67,0x63,0x22,0x00,0x45,0x41,
};

uint16_t le16(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
uint32_t le24(const uint8_t *p) { return p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16); }
uint32_t le32(const uint8_t *p) { return le24(p) | ((uint32_t)p[3] << 24); }
bool before(uint32_t now, uint32_t deadline) { return (int32_t)(now - deadline) < 0; }
bool elapsed(uint32_t now, uint32_t since, uint32_t duration) { return now - since >= duration; }
void copy_text(char *out, size_t capacity, const char *text) {
    if (out && capacity) snprintf(out, capacity, "%s", text ? text : "");
}
bool printable(const char *s) {
    if (!s || !s[0] || strlen(s) >= IDENTITY_SIZE) return false;
    for (; *s; ++s) if ((uint8_t)*s < 0x20 || (uint8_t)*s > 0x7e) return false;
    return true;
}
bool digits(const char *s) {
    if (!s || !*s) return false;
    for (; *s; ++s) if (*s < '0' || *s > '9') return false;
    return true;
}
bool open_identity(const char *s) {
    if (!s) return false;
    // Do not infer Open firmware from FM-1_<digits>; community releases use
    // that version-encoded identity form too.
    if (strcmp(s, "FM1_OFFICIAL_OPEN") == 0) return true;
    if (strncmp(s, "FM1_COMMUNITY_", 14) == 0) return digits(s + 14);
    return false;
}
bool community_identity(const char *s) {
    return s && strncmp(s, "FM-1_", 5) == 0 && digits(s + 5);
}
bool loader_identity(const char *s) {
    return s && (s[0] == 'o' || s[0] == 'O') && (s[1] == 't' || s[1] == 'T') &&
           (s[2] == 'a' || s[2] == 'A') && s[3] == '-';
}
bool community_loader(const char *s) {
    return s && strlen(s) == 12 && loader_identity(s) &&
           strncmp(s + 3, "-FM-1_9", 7) == 0 && digits(s + 10);
}
bool parse_identity(const Packet &packet, char out[IDENTITY_SIZE]) {
    if (packet.command != 0x11 || packet.length != 27) return false;
    size_t n = 0;
    while (n < packet.length && packet.data[n]) ++n;
    if (!n || n >= IDENTITY_SIZE) return false;
    for (size_t i = 0; i < n; ++i) if (packet.data[i] < 0x20 || packet.data[i] > 0x7e) return false;
    memcpy(out, packet.data, n); out[n] = 0; return true;
}
bool parse_capability(const Packet &packet, ota_capability::Capability *out) {
    if (packet.command != 0x31 || packet.length != 47 || !out) return false;
    const uint8_t *d = packet.data;
    if (memcmp(d, "FMC1", 4) || d[4] != 1 || d[5] > 7 || d[7] != 1 ||
        le16(d + 8) != 512 || le32(d + 10) != 1048576) return false;
    out->protocol_version = d[4]; out->product_family = d[5]; out->updater_state = d[6];
    out->updater_format = d[7]; out->maximum_request_length = le16(d + 8);
    out->flash_size = le32(d + 10); memcpy(out->build_hash, d + 14, 32); out->error_status = d[46];
    return true;
}
bool same_capability(const ota_capability::Capability &a,
                     const ota_capability::Capability &b) {
    return a.protocol_version == b.protocol_version &&
           a.product_family == b.product_family &&
           a.updater_state == b.updater_state &&
           a.updater_format == b.updater_format &&
           a.maximum_request_length == b.maximum_request_length &&
           a.flash_size == b.flash_size &&
           !memcmp(a.build_hash, b.build_hash, BUILD_HASH_SIZE) &&
           a.error_status == b.error_status;
}
bool loader_matches(const Selection &selection, bool community, const char *identity) {
    return strcmp(identity, selection.loader_identity) == 0 ||
           (community && strcmp(selection.loader_identity, "ota-FM-1_9xx") == 0 &&
            community_loader(identity));
}
bool find_community_loader(const fm1_fwsc_package::Package &package, char out[IDENTITY_SIZE]) {
    constexpr char prefix[] = "ota-FM-1_";
    uint8_t buf[512]; char tail[16] = {}; size_t tail_n = 0;
    char found[IDENTITY_SIZE] = {}; unsigned count = 0;
    for (uint32_t done = 0; done < package.loader_size;) {
        size_t take = package.loader_size - done < sizeof buf ? package.loader_size - done : sizeof buf;
        if (!package.read(package.loader_offset + done, buf, take)) return false;
        uint8_t scan[sizeof buf + sizeof tail]; memcpy(scan, tail, tail_n); memcpy(scan + tail_n, buf, take);
        size_t n = tail_n + take;
        for (size_t i = 0; i + sizeof prefix - 1 < n; ++i) {
            if (memcmp(scan + i, prefix, sizeof prefix - 1)) continue;
            size_t j = i + sizeof prefix - 1;
            while (j < n && scan[j] >= '0' && scan[j] <= '9') ++j;
            if (j == i + sizeof prefix - 1 || j == n || j - i >= IDENTITY_SIZE) continue;
            char candidate[IDENTITY_SIZE] = {}; memcpy(candidate, scan + i, j - i);
            if (!found[0] || strcmp(found, candidate)) {
                copy_text(found, sizeof found, candidate); if (++count > 1) return false;
            }
        }
        tail_n = n < sizeof tail ? n : sizeof tail; memcpy(tail, scan + n - tail_n, tail_n);
        done += (uint32_t)take;
    }
    if (count != 1) return false;
    copy_text(out, IDENTITY_SIZE, found); return true;
}
bool derive_loader(const fm1_fwsc_package::Package &package, const SessionConfig &config,
                   char out[IDENTITY_SIZE]) {
    if (!memcmp(package.loader_sha256.bytes, VENDOR_LOADER_SHA256, 32)) {
        copy_text(out, IDENTITY_SIZE, "ota-FM-1_015");
    } else if (package.package_class == fm1_fwsc_package::PACKAGE_CLASS_STOCK) {
        snprintf(out, IDENTITY_SIZE, "ota-%s", package.product);
    } else if (package.package_class == fm1_fwsc_package::PACKAGE_CLASS_COMMUNITY) {
        if (!find_community_loader(package, out)) copy_text(out, IDENTITY_SIZE, "ota-FM-1_9xx");
    } else {
        if (!config.has_build_hash) return false;
        char hex[17] = {};
        for (size_t i = 0; i < 8; ++i) snprintf(hex + i * 2, sizeof hex - i * 2, "%02x", config.build_hash[i]);
        snprintf(out, IDENTITY_SIZE, "ota-FM1C_%s", hex);
    }
    return true;
}
bool migration_compatible(const fm1_fwsc_package::Package &package,
                          const TargetObservation &target, Selection *selection) {
    if (target.updater_restriction == UPDATER_RESTRICTION_UNKNOWN ||
        target.updater_restriction == UPDATER_ACCEPTS_ANY) return true;
    bool official = false; uint16_t head = 0;
    if (!package_uses_official_loader(package, &official) || !package_flash_head(package, &head)) {
        copy_text(selection->reason, sizeof selection->reason, "package compatibility evidence could not be read");
        return false;
    }
    if (target.updater_restriction == UPDATER_REQUIRES_OFFICIAL_MATCHING_HEAD && !official) {
        copy_text(selection->reason, sizeof selection->reason, "running updater requires the official loader");
        return false;
    }
    if (!target.current_flash_head_known) {
        copy_text(selection->reason, sizeof selection->reason, "running updater requires a known current flash head");
        return false;
    }
    if (target.current_flash_head != head) {
        copy_text(selection->reason, sizeof selection->reason, "running updater requires the current flash head");
        return false;
    }
    return true;
}

}  // namespace

bool package_uses_official_loader(const fm1_fwsc_package::Package &package, bool *official) {
    if (!official || package.loader_size < 12) return false;
    uint8_t b[12]; if (!package.read(package.loader_offset, b, sizeof b)) return false;
    *official = le16(b) == 0xEBAA && le16(b + 2) == 0x5881 && le32(b + 8) == 0x4DE1;
    return true;
}

bool package_flash_head(const fm1_fwsc_package::Package &package, uint16_t *crc) {
    if (!crc || package.application_size < FLASH_HEAD_SIZE) return false;
    uint8_t buf[512]; uint16_t value = 0;
    for (uint32_t at = 0; at < FLASH_HEAD_SIZE; at += sizeof buf) {
        if (!package.read(package.application_offset + at, buf, sizeof buf)) return false;
        value = fw::crc16_update(value, buf, sizeof buf);
    }
    *crc = value; return true;
}

bool select_mode(const fm1_fwsc_package::Package &package, const SessionConfig &config,
                 const TargetObservation &target, Selection *out) {
    char target_identity[IDENTITY_SIZE] = {};
    if (printable(target.identity)) copy_text(target_identity, sizeof target_identity, target.identity);
    if (out) *out = Selection{};
    if (!out || !package.source || !target_identity[0] ||
        package.package_class == fm1_fwsc_package::PACKAGE_CLASS_UNSUPPORTED ||
        !derive_loader(package, config, out->loader_identity)) {
        if (out) copy_text(out->reason, sizeof out->reason, "invalid package or target evidence");
        return false;
    }
    copy_text(out->target_identity, sizeof out->target_identity, target_identity);
    bool community = package.package_class == fm1_fwsc_package::PACKAGE_CLASS_COMMUNITY;

    // Rescue identification must never fall back to generic loader matching.
    const bool rescue_identity =
        strcmp(target_identity, "ota-FM-1_900") == 0;
    const bool rescue_capability =
        target.capability_status == CAPABILITY_RESCUE_LOADER;

    if (rescue_identity || rescue_capability || target.rescue_loader) {
        if (!community || !rescue_identity ||
            !rescue_capability || !target.rescue_loader) {
            copy_text(out->reason, sizeof out->reason,
                      "rescue bootloader identification not verified");
            return false;
        }
    }

    out->community_timing = community ||
                            (community_identity(target_identity) && strcmp(target_identity, "FM-1_015"));
    if (!loader_identity(target_identity) &&
        target.capability_status != CAPABILITY_VALID &&
        target.capability_status != CAPABILITY_TIMED_OUT) {
        copy_text(out->reason, sizeof out->reason,
                  "capability response was malformed, unsupported, or transport-failed");
        return false;
    }
    if (community) {
        if (loader_identity(target_identity)) {
            if (target.rescue_loader && strcmp(target_identity, "ota-FM-1_900") == 0 &&
                target.capability_status == CAPABILITY_RESCUE_LOADER) {
                out->mode = MODE_LOADER;
            } else if (!loader_matches(*out, true, target_identity)) {
                copy_text(out->reason, sizeof out->reason, "device is in another firmware's loader"); return false;
            } else {
                out->mode = MODE_LOADER;
            }
        } else if (community_identity(target_identity) && strcmp(target_identity, "FM-1_015")) {
            out->mode = MODE_COMMUNITY;
        } else if (!target.force_confirmed) {
            out->mode = MODE_MIGRATION; out->confirmation_required = true;
        } else {
            out->mode = MODE_COMMUNITY; out->confirmation_required = true;
        }
    } else if (strcmp(target_identity, out->loader_identity) == 0 ||
               (target.force_confirmed && loader_identity(target_identity))) {
        out->mode = MODE_LOADER;
    } else if (!target.force_confirmed && strcmp(target_identity, package.product) &&
               !open_identity(target_identity)) {
        out->mode = MODE_MIGRATION; out->confirmation_required = true;
    } else if (target.force_confirmed && strcmp(target_identity, "FM-1_015") == 0) {
        out->mode = MODE_LEGACY; out->confirmation_required = true;
    } else if (target.capability_status == CAPABILITY_TIMED_OUT) {
        out->mode = target.force_confirmed ? MODE_LEGACY : MODE_MIGRATION;
        out->confirmation_required = true;
    } else if (target.capability_status == CAPABILITY_VALID) {
        if (!target.force_confirmed && target.capability.product_family != config.family) {
            out->mode = MODE_MIGRATION; out->confirmation_required = true;
        } else if (target.capability.updater_state != 0) {
            copy_text(out->reason, sizeof out->reason, "device is busy with another update"); return false;
        } else if (!config.has_build_hash) {
            copy_text(out->reason, sizeof out->reason, "tagged mode requires a build identifier"); return false;
        } else {
            out->mode = MODE_TAGGED; out->family = target.capability.product_family;
            out->capability = target.capability;
            out->same_build = !memcmp(target.capability.build_hash, config.build_hash, 32);
        }
    } else {
        copy_text(out->reason, sizeof out->reason,
                  "capability response was malformed, unsupported, or transport-failed");
        return false;
    }
    if ((out->mode == MODE_MIGRATION || out->confirmation_required) &&
        !migration_compatible(package, target, out)) { out->mode = MODE_BLOCKED; return false; }
    copy_text(out->reason, sizeof out->reason,
              out->mode == MODE_MIGRATION ? "migration confirmation required" : "reference protocol selected");
    return true;
}

bool parse_frame(const uint8_t *sysex, size_t length, Packet *out) {
    if (out) *out = Packet{};
    if (!sysex || !out || length < 10 || length > MAX_SYSEX || sysex[0] != 0xF0 || sysex[length - 1] != 0xF7)
        return false;
    uint8_t raw[MAX_PAYLOAD + 7]; size_t raw_n = 0; uint32_t value = 0; unsigned bits = 0;
    for (size_t i = 1; i + 1 < length; ++i) {
        if (sysex[i] > 0x7f) return false;
        value |= (uint32_t)sysex[i] << bits; bits += 7;
        if (bits >= 8) { if (raw_n >= sizeof raw) return false; raw[raw_n++] = value & 0xff; value >>= 8; bits -= 8; }
    }
    if (bits >= 7 || value || raw_n < 7 || raw[0] || raw[1] != 89) return false;
    uint32_t payload_n = le24(raw + 3);
    if (payload_n > MAX_PAYLOAD || payload_n != raw_n - 7) return false;
    uint8_t sum = 0; for (size_t i = 6; i < raw_n; ++i) sum = (uint8_t)(sum + raw[i]);
    if (sum != 0xff) return false;
    out->command = raw[2]; out->length = (uint16_t)payload_n; memcpy(out->data, raw + 6, payload_n); return true;
}

bool make_frame(uint8_t command, const uint8_t *payload, size_t payload_length,
                uint8_t *out, size_t capacity, size_t *out_length) {
    if (out_length) *out_length = 0;
    if (!out || !out_length || payload_length > MAX_PAYLOAD || (!payload && payload_length)) return false;
    uint8_t raw[MAX_PAYLOAD + 7]; raw[0] = 0; raw[1] = 89; raw[2] = command;
    raw[3] = payload_length & 0xff; raw[4] = (payload_length >> 8) & 0xff; raw[5] = 0;
    if (payload_length) memcpy(raw + 6, payload, payload_length);
    uint8_t sum = 0; for (size_t i = 0; i < payload_length; ++i) sum = (uint8_t)(sum + payload[i]);
    raw[6 + payload_length] = (uint8_t)~sum;
    size_t used = 1; uint32_t value = 0; unsigned bits = 0; out[0] = 0xf0;
    for (size_t i = 0; i < payload_length + 7; ++i) {
        value |= (uint32_t)raw[i] << bits; bits += 8;
        while (bits >= 7) { if (used + 1 >= capacity) return false; out[used++] = value & 0x7f; value >>= 7; bits -= 7; }
    }
    if (bits) { if (used + 1 >= capacity) return false; out[used++] = value & 0x7f; }
    out[used++] = 0xf7; *out_length = used; return true;
}

bool Session::begin(const fm1_fwsc_package::Package &package, const SessionConfig &config,
                    const Selection &selection, uint32_t now_ms, Action *action,
                    ProgressCallback progress, void *progress_context) {
    if (action) *action = Action{};
    if (!action || !package.source || selection.mode == MODE_BLOCKED || selection.mode == MODE_MIGRATION ||
        !printable(selection.target_identity) || !printable(selection.loader_identity) ||
        !config.loader_idle_ms || !config.application_idle_ms || !config.reconnect_ms)
        return fail(FAILURE_INVALID_ARGUMENT, action);
    package_ = package; config_ = config; selection_ = selection; progress_ = progress;
    progress_context_ = progress_context; state_ = STATE_PRECHECK_IDENTITY; failure_ = FAILURE_NONE;
    activated_ = false; identity_attempts_ = 1; progress_percent_ = 0;
    final_capability_valid_ = false; final_identity_[0] = 0;
    final_capability_ = ota_capability::Capability{};
    covered_blocks_ = 0; memset(covered_, 0, sizeof covered_);
    begin_wait(now_ms, IDENTITY_QUERY_MS); report(STAGE_IDENTIFY, 0); return emit_query(0x11, action);
}

bool Session::receive(const uint8_t *sysex, size_t length, uint32_t now_ms, Action *action) {
    if (action) *action = Action{};
    if (!action || state_ == STATE_IDLE || state_ == STATE_COMPLETE || state_ == STATE_FAILED)
        return fail(FAILURE_INVALID_ARGUMENT, action);
    Packet packet; if (!parse_frame(sysex, length, &packet)) return fail(FAILURE_MALFORMED_FRAME, action);
    if (state_ == STATE_PRECHECK_IDENTITY || state_ == STATE_LOADER_IDENTITY ||
        state_ == STATE_LOADER_TRANSFER_IDENTITY ||
        state_ == STATE_APPLICATION_TRANSFER_IDENTITY || state_ == STATE_FINAL_IDENTITY)
        return handle_identity(packet, now_ms, action);
    if (state_ == STATE_RECHECK_CAPABILITY) {
        if (packet.command != 0x31) return true;
        ota_capability::Capability cap;
        if (!parse_capability(packet, &cap) || !same_capability(cap, selection_.capability))
            return fail(FAILURE_CAPABILITY_CHANGED, action);
        return emit_arm(now_ms, action);
    }
    if (state_ == STATE_ARM_ACK) {
        if (packet.command != 0x32) return true;
        if (packet.length != 1 || packet.data[0]) return fail(FAILURE_AUTHORIZATION_REFUSED, action);
        return start_loader(now_ms, action);
    }
    if (state_ == STATE_LOADER_TRANSFER || state_ == STATE_APPLICATION_TRANSFER ||
        state_ == STATE_LOADER_SETTLE || state_ == STATE_APPLICATION_SETTLE)
        return handle_transfer(packet, now_ms, action);
    if (state_ == STATE_FINAL_CAPABILITY) {
        if (packet.command != 0x31) return true;
        ota_capability::Capability cap;
        if (!parse_capability(packet, &cap) || cap.product_family != config_.family || cap.updater_state ||
            memcmp(cap.build_hash, config_.build_hash, 32)) return fail(FAILURE_FINAL_VERIFICATION, action);
        final_capability_ = cap; final_capability_valid_ = true;
        state_ = STATE_COMPLETE; report(STAGE_DONE, 100); action->type = ACTION_COMPLETE; return true;
    }
    return true;
}

bool Session::tick(uint32_t now_ms, Action *action) {
    if (action) *action = Action{}; if (!action) return false;
    if ((state_ == STATE_PRECHECK_IDENTITY || state_ == STATE_LOADER_IDENTITY ||
         state_ == STATE_LOADER_TRANSFER_IDENTITY ||
         state_ == STATE_APPLICATION_TRANSFER_IDENTITY || state_ == STATE_FINAL_IDENTITY) &&
        !before(now_ms, deadline_)) {
        const uint8_t maximum_attempts = state_ == STATE_FINAL_IDENTITY
                                             ? FINAL_IDENTITY_ATTEMPTS
                                             : IDENTITY_ATTEMPTS;
        if (identity_attempts_ < maximum_attempts) {
            ++identity_attempts_;
            begin_wait(now_ms, IDENTITY_QUERY_MS);
            return emit_query(0x11, action);
        }
        return fail(FAILURE_IDENTITY_TIMEOUT, action);
    }
    if ((state_ == STATE_RECHECK_CAPABILITY || state_ == STATE_ARM_ACK || state_ == STATE_FINAL_CAPABILITY) &&
        !before(now_ms, deadline_)) return fail(FAILURE_FINAL_VERIFICATION, action);
    if ((state_ == STATE_LOADER_TRANSFER || state_ == STATE_APPLICATION_TRANSFER) &&
        (elapsed(now_ms, transfer_last_request_, transfer_idle()) ||
         elapsed(now_ms, transfer_started_, transfer_idle() * 3 > 120000 ? transfer_idle() * 3 : 120000)))
        return fail(FAILURE_TRANSFER_TIMEOUT, action);
    if ((state_ == STATE_LOADER_SETTLE || state_ == STATE_APPLICATION_SETTLE) && !before(now_ms, deadline_)) {
        const bool loader = state_ == STATE_LOADER_SETTLE;
        begin_reconnect(loader ? STATE_LOADER_RECONNECT : STATE_APPLICATION_RECONNECT,
                        loader ? STAGE_RECONNECT_LOADER : STAGE_RECONNECT_APPLICATION,
                        loader ? 0 : 99, now_ms, action);
        return true;
    }
    if ((state_ == STATE_LOADER_RECONNECT || state_ == STATE_APPLICATION_RECONNECT ||
         state_ == STATE_LOADER_TRANSFER_RECONNECT ||
         state_ == STATE_APPLICATION_TRANSFER_RECONNECT) && !before(now_ms, deadline_))
        return fail(FAILURE_RECONNECT_TIMEOUT, action);
    return true;
}

bool Session::disconnected(uint32_t now_ms, Action *action) {
    if (action) *action = Action{}; if (!action) return false;
    if (state_ == STATE_LOADER_RECONNECT || state_ == STATE_APPLICATION_RECONNECT ||
        state_ == STATE_LOADER_TRANSFER_RECONNECT ||
        state_ == STATE_APPLICATION_TRANSFER_RECONNECT) return true;
    if (state_ == STATE_LOADER_TRANSFER) {
        begin_reconnect(STATE_LOADER_TRANSFER_RECONNECT, STAGE_RECONNECT_LOADER,
                        progress_percent_, now_ms, action);
        return true;
    }
    if (state_ == STATE_APPLICATION_TRANSFER) {
        begin_reconnect(STATE_APPLICATION_TRANSFER_RECONNECT,
                        STAGE_RECONNECT_APPLICATION, progress_percent_, now_ms, action);
        return true;
    }
    if (state_ == STATE_LOADER_SETTLE || state_ == STATE_APPLICATION_SETTLE) {
        const bool loader = state_ == STATE_LOADER_SETTLE;
        begin_reconnect(loader ? STATE_LOADER_RECONNECT : STATE_APPLICATION_RECONNECT,
                        loader ? STAGE_RECONNECT_LOADER : STAGE_RECONNECT_APPLICATION,
                        loader ? 0 : 99, now_ms, action);
        return true;
    }
    return fail(FAILURE_UNEXPECTED_DISCONNECT, action);
}

bool Session::reconnected(uint32_t now_ms, Action *action) {
    if (action) *action = Action{}; if (!action) return false;
    if (state_ == STATE_LOADER_RECONNECT) { state_ = STATE_LOADER_IDENTITY; }
    else if (state_ == STATE_APPLICATION_RECONNECT) { state_ = STATE_FINAL_IDENTITY; report(STAGE_VERIFY, 99); }
    else if (state_ == STATE_LOADER_TRANSFER_RECONNECT) { state_ = STATE_LOADER_TRANSFER_IDENTITY; }
    else if (state_ == STATE_APPLICATION_TRANSFER_RECONNECT) { state_ = STATE_APPLICATION_TRANSFER_IDENTITY; }
    else return fail(FAILURE_UNEXPECTED_DISCONNECT, action);
    identity_attempts_ = 1; begin_wait(now_ms, IDENTITY_QUERY_MS); return emit_query(0x11, action);
}

bool Session::emit_query(uint8_t command, Action *action) {
    size_t n = 0; if (!make_frame(command, nullptr, 0, action->bytes, sizeof action->bytes, &n)) return fail(FAILURE_INVALID_ARGUMENT, action);
    action->type = ACTION_SEND_FRAME; action->length = (uint16_t)n; return true;
}
bool Session::emit_arm(uint32_t now_ms, Action *action) {
    uint8_t payload[38] = {1, selection_.family, (uint8_t)package_.logical_size,
        (uint8_t)(package_.logical_size >> 8), (uint8_t)(package_.logical_size >> 16),
        (uint8_t)(package_.logical_size >> 24)};
    memcpy(payload + 6, config_.build_hash, 32); size_t n = 0;
    if (!make_frame(0x32, payload, sizeof payload, action->bytes, sizeof action->bytes, &n)) return fail(FAILURE_INVALID_ARGUMENT, action);
    state_ = STATE_ARM_ACK; begin_wait(now_ms, QUERY_MS); report(STAGE_AUTHORIZE, 0);
    action->type = ACTION_SEND_FRAME; action->length = (uint16_t)n; return true;
}
bool Session::start_loader(uint32_t now_ms, Action *action) {
    state_ = STATE_LOADER_TRANSFER; transfer_started_ = transfer_last_request_ = now_ms;
    covered_blocks_ = 0; memset(covered_, 0, sizeof covered_);
    activated_ = true; report(STAGE_LOADER, 0); return emit_activation(now_ms, action);
}
bool Session::start_application(uint32_t now_ms, Action *action) {
    state_ = STATE_APPLICATION_TRANSFER; transfer_started_ = transfer_last_request_ = now_ms;
    covered_blocks_ = 0; memset(covered_, 0, sizeof covered_);
    activated_ = true; report(STAGE_APPLICATION, 0); return emit_activation(now_ms, action);
}
bool Session::resume_transfer(State state, uint32_t now_ms, Action *action) {
    state_ = state;
    transfer_started_ = transfer_last_request_ = now_ms;
    report(state == STATE_LOADER_TRANSFER ? STAGE_LOADER : STAGE_APPLICATION,
           progress_percent_);
    *action = Action{};
    return true;
}
bool Session::emit_activation(uint32_t, Action *action) {
    constexpr uint8_t kick[] = {0xf0,34,36,53,127,0xf7}; memcpy(action->bytes, kick, sizeof kick);
    action->type = ACTION_SEND_FRAME; action->length = sizeof kick;
    action->post_send_delay_ms = selection_.community_timing ? config_.community_kick_wait_ms : 0;
    transfer_last_request_ += action->post_send_delay_ms;
    return true;
}
bool Session::emit_transfer_response(const Packet &packet, uint32_t address, uint32_t length,
                                     uint32_t now_ms, Action *action) {
    uint8_t payload[MAX_PAYLOAD]; memcpy(payload, packet.data, 8);
    if (address == LOADER_FINISH || address == APPLICATION_FINISH) {
        constexpr uint8_t success[] = {'s','u','c','c','e','s','s',0}; memcpy(payload + 8, success, 8); length = 8;
    } else if (!package_.read(address, payload + 8, length)) return fail(FAILURE_PACKAGE_READ, action);
    size_t n = 0; if (!make_frame(0x30, payload, 8 + length, action->bytes, sizeof action->bytes, &n)) return fail(FAILURE_INVALID_ARGUMENT, action);
    action->type = ACTION_SEND_FRAME; action->length = (uint16_t)n;
    action->pre_send_delay_ms = selection_.community_timing ? config_.community_pace_ms : 0;
    if (address != LOADER_FINISH && address != APPLICATION_FINISH) {
        transfer_last_request_ = now_ms;
        if (state_ == STATE_LOADER_TRANSFER || state_ == STATE_APPLICATION_TRANSFER)
            mark_progress(address, length);
    }
    return true;
}
bool Session::handle_identity(const Packet &packet, uint32_t now_ms, Action *action) {
    if (packet.command != 0x11) return true;
    char identity[IDENTITY_SIZE]; if (!parse_identity(packet, identity)) return fail(FAILURE_MALFORMED_FRAME, action);
    if (state_ == STATE_PRECHECK_IDENTITY) {
        if (strcmp(identity, selection_.target_identity)) return fail(FAILURE_IDENTITY_CHANGED, action);
        if (selection_.mode == MODE_LOADER) return start_application(now_ms, action);
        if (selection_.mode == MODE_TAGGED) { state_ = STATE_RECHECK_CAPABILITY; begin_wait(now_ms, QUERY_MS); return emit_query(0x31, action); }
        return start_loader(now_ms, action);
    }
    if (state_ == STATE_LOADER_IDENTITY) {
        bool community = package_.package_class == fm1_fwsc_package::PACKAGE_CLASS_COMMUNITY;
        if (!loader_matches(selection_, community, identity) &&
            !((selection_.mode == MODE_LEGACY || package_.package_class == fm1_fwsc_package::PACKAGE_CLASS_STOCK) && loader_identity(identity)))
            return fail(FAILURE_UNEXPECTED_IDENTITY, action);
        return start_application(now_ms, action);
    }
    if (state_ == STATE_LOADER_TRANSFER_IDENTITY) {
        bool community = package_.package_class == fm1_fwsc_package::PACKAGE_CLASS_COMMUNITY;
        if (strcmp(identity, selection_.target_identity) == 0)
            return resume_transfer(STATE_LOADER_TRANSFER, now_ms, action);
        if (loader_matches(selection_, community, identity) ||
            ((selection_.mode == MODE_LEGACY ||
              package_.package_class == fm1_fwsc_package::PACKAGE_CLASS_STOCK) &&
             loader_identity(identity)))
            return start_application(now_ms, action);
        return fail(FAILURE_RECONNECT_IDENTITY, action);
    }
    if (state_ == STATE_APPLICATION_TRANSFER_IDENTITY) {
        bool community = package_.package_class == fm1_fwsc_package::PACKAGE_CLASS_COMMUNITY;
        if (loader_matches(selection_, community, identity) ||
            ((selection_.mode == MODE_LEGACY ||
              package_.package_class == fm1_fwsc_package::PACKAGE_CLASS_STOCK) &&
             loader_identity(identity)))
            return resume_transfer(STATE_APPLICATION_TRANSFER, now_ms, action);
        if (strcmp(identity, package_.product))
            return fail(FAILURE_RECONNECT_IDENTITY, action);
        return finish_application_identity(identity, now_ms, action);
    }
    return finish_application_identity(identity, now_ms, action);
}
bool Session::finish_application_identity(const char *identity, uint32_t now_ms,
                                          Action *action) {
    copy_text(final_identity_, sizeof final_identity_, identity);
    if (strcmp(identity, package_.product)) return fail(FAILURE_UNEXPECTED_IDENTITY, action);
    if (package_.package_class == fm1_fwsc_package::PACKAGE_CLASS_COMMUNITY) {
        state_ = STATE_COMPLETE; report(STAGE_DONE, 100); action->type = ACTION_COMPLETE; return true;
    }
    if (package_.package_class == fm1_fwsc_package::PACKAGE_CLASS_STOCK) {
        state_ = STATE_COMPLETE; report(STAGE_DONE, 100); action->type = ACTION_STOCK_RESTORE_REQUIRED; return true;
    }
    state_ = STATE_FINAL_CAPABILITY; report(STAGE_VERIFY, 99); begin_wait(now_ms, QUERY_MS); return emit_query(0x31, action);
}
bool Session::handle_transfer(const Packet &packet, uint32_t now_ms, Action *action) {
    if (packet.command != 0x30) return true;
    if (packet.length != 8) return fail(FAILURE_REQUEST_LENGTH, action);
    uint32_t address = le32(packet.data + 1), length = le24(packet.data + 5);
    if (!length || length > MAX_REQUEST) return fail(FAILURE_REQUEST_LENGTH, action);
    bool settling = state_ == STATE_LOADER_SETTLE || state_ == STATE_APPLICATION_SETTLE;
    uint32_t expected = transfer_finish();
    if (address == LOADER_FINISH || address == APPLICATION_FINISH) {
        if (package_.package_class == fm1_fwsc_package::PACKAGE_CLASS_COMMUNITY && address != expected)
            return emit_transfer_response(packet, address, length, now_ms, action);
        if (address != expected || length != 8) return fail(FAILURE_STAGE_MISMATCH, action);
        if (!emit_transfer_response(packet, address, length, now_ms, action)) return false;
        if (!settling) { state_ = address == LOADER_FINISH ? STATE_LOADER_SETTLE : STATE_APPLICATION_SETTLE; begin_wait(now_ms, config_.settle_ms); }
        return true;
    }
    if (address > package_.logical_size || length > package_.logical_size - address) return fail(FAILURE_REQUEST_RANGE, action);
    return emit_transfer_response(packet, address, length, now_ms, action);
}
bool Session::fail(Failure failure, Action *action) {
    failure_ = failure; state_ = STATE_FAILED; if (action) action->type = ACTION_FAILED; return false;
}
void Session::begin_wait(uint32_t now_ms, uint32_t duration_ms) { deadline_ = now_ms + duration_ms; }
void Session::begin_reconnect(State state, Stage stage, uint8_t percent,
                              uint32_t now_ms, Action *action) {
    state_ = state;
    report(stage, percent);
    const uint32_t reconnect_ms = config_.reconnect_ms < MAX_RECONNECT_MS
                                      ? config_.reconnect_ms
                                      : MAX_RECONNECT_MS;
    begin_wait(now_ms, reconnect_ms);
    action->type = ACTION_CLOSE_AND_WAIT_RECONNECT;
}
void Session::report(Stage stage, uint8_t percent) {
    progress_percent_ = percent;
    if (progress_) progress_(progress_context_, stage, percent);
}
void Session::mark_progress(uint32_t address, uint32_t length) {
    uint32_t first = address >> 8, last = (address + length - 1) >> 8;
    for (uint32_t b = first; b <= last && b < sizeof covered_ * 8; ++b) {
        if (!(covered_[b >> 3] & (1u << (b & 7)))) { covered_[b >> 3] |= 1u << (b & 7); ++covered_blocks_; }
    }
    uint32_t blocks = (package_.logical_size + 255) / 256;
    report(state_ == STATE_LOADER_TRANSFER ? STAGE_LOADER : STAGE_APPLICATION,
           blocks ? (uint8_t)(covered_blocks_ * 99u / blocks) : 0);
}
uint32_t Session::transfer_idle() const { return state_ == STATE_LOADER_TRANSFER ? config_.loader_idle_ms : config_.application_idle_ms; }
uint32_t Session::transfer_finish() const {
    return state_ == STATE_LOADER_TRANSFER || state_ == STATE_LOADER_SETTLE ? LOADER_FINISH : APPLICATION_FINISH;
}
const char *Session::failure_text() const {
    switch (failure_) {
        case FAILURE_INVALID_ARGUMENT: return "invalid session argument or state";
        case FAILURE_MALFORMED_FRAME: return "malformed manufacturer SysEx frame";
        case FAILURE_IDENTITY_TIMEOUT: return "identity query timed out";
        case FAILURE_IDENTITY_CHANGED: return "device identity changed before activation";
        case FAILURE_CAPABILITY_CHANGED: return "device capability changed before activation";
        case FAILURE_AUTHORIZATION_REFUSED: return "device refused tagged authorization";
        case FAILURE_UNEXPECTED_IDENTITY: return "unexpected loader or application identity";
        case FAILURE_UNEXPECTED_DISCONNECT: return "USB disconnected in an unsafe protocol state";
        case FAILURE_RECONNECT_TIMEOUT: return "device reconnect timed out";
        case FAILURE_RECONNECT_IDENTITY: return "reconnected device does not match the expected OTA stage";
        case FAILURE_TRANSFER_TIMEOUT: return "device stopped requesting package data";
        case FAILURE_REQUEST_LENGTH: return "invalid command-0x30 request length";
        case FAILURE_REQUEST_RANGE: return "command-0x30 request is outside the package";
        case FAILURE_STAGE_MISMATCH: return "unexpected OTA stage completion marker";
        case FAILURE_PACKAGE_READ: return "validated package source changed or read failed";
        case FAILURE_FINAL_VERIFICATION: return "final firmware verification failed";
        default: return "none";
    }
}
const char *mode_name(Mode mode) {
    switch (mode) {
        case MODE_TAGGED: return "TAGGED"; case MODE_LEGACY: return "LEGACY";
        case MODE_COMMUNITY: return "COMMUNITY"; case MODE_MIGRATION: return "MIGRATION";
        case MODE_LOADER: return "LOADER"; default: return "BLOCKED";
    }
}

}  // namespace official_legacy_ota