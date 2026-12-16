#include "official_legacy_ota.h"
#include "official_legacy_ota_hardware.h"
#include "official_legacy_ota_transport.h"

#include <stdio.h>
#include <string.h>
#include <utility>
#include <vector>

namespace {
namespace ota = official_legacy_ota;
namespace transport = official_legacy_ota_transport;

static int passed;
static int failed;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return false; } } while (0)

struct MemoryStream : fw::Stream {
    std::vector<uint8_t> data;
    uint32_t revision = 1;
    bool fail_reads = false;
    explicit MemoryStream(std::vector<uint8_t> bytes) : data(std::move(bytes)) { size = (uint32_t)data.size(); }
    bool read_at(uint32_t offset, uint8_t *out, size_t length) override {
        if (fail_reads || offset > data.size() || length > data.size() - offset) return false;
        memcpy(out, data.data() + offset, length); return true;
    }
    uint32_t source_revision() const override { return revision; }
};

struct Component { const char *name; uint16_t type; std::vector<uint8_t> data; };
void put16(std::vector<uint8_t> &b, size_t at, uint16_t v) { b[at] = v; b[at + 1] = v >> 8; }
void put32(std::vector<uint8_t> &b, size_t at, uint32_t v) {
    b[at] = v; b[at + 1] = v >> 8; b[at + 2] = v >> 16; b[at + 3] = v >> 24;
}
std::vector<uint8_t> bytes(size_t n, uint8_t seed) {
    std::vector<uint8_t> out(n); for (size_t i = 0; i < n; ++i) out[i] = (uint8_t)(seed + i * 29); return out;
}
std::vector<uint8_t> make_fwsc(const char *identity, std::vector<Component> components,
                               bool official_loader = false) {
    if (official_loader) {
        components[1].data.resize(777, 0);
        put16(components[1].data, 0, 0xEBAA); put16(components[1].data, 2, 0x5881);
        put32(components[1].data, 8, 0x4DE1);
    }
    size_t logical_n = 64 + components.size() * 80;
    for (const auto &c : components) logical_n += c.data.size();
    std::vector<uint8_t> logical(logical_n, 0xff), table(components.size() * 80, 0);
    size_t at = 64 + table.size();
    for (size_t i = 0; i < components.size(); ++i) {
        std::vector<uint8_t> e(80, 0); const auto &c = components[i];
        put16(e, 0, c.type); put16(e, 2, (uint16_t)i);
        put16(e, 4, fw::crc16_update(0, c.data.data(), c.data.size()));
        put32(e, 8, (uint32_t)at); put32(e, 12, (uint32_t)c.data.size()); put32(e, 16, (uint32_t)c.data.size());
        memcpy(e.data() + 64, c.name, strlen(c.name) < 16 ? strlen(c.name) : 16);
        fw::enc(e.data(), e.size(), 0xffff); memcpy(table.data() + i * 80, e.data(), e.size());
        memcpy(logical.data() + at, c.data.data(), c.data.size()); at += c.data.size();
    }
    memcpy(logical.data() + 64, table.data(), table.size());
    std::vector<uint8_t> h(64, 0); put16(h, 2, fw::crc16_update(0, table.data(), table.size()));
    put32(h, 4, (uint32_t)logical.size()); put16(h, 8, (uint16_t)components.size()); memcpy(h.data() + 16, "AC791N", 6);
    put16(h, 0, fw::crc16_update(0, h.data() + 2, 62)); fw::enc(h.data(), h.size(), 0xffff); memcpy(logical.data(), h.data(), h.size());
    std::vector<uint8_t> physical(logical.size() + 20, 0xff); size_t id_n = strlen(identity);
    for (size_t i = 0; i < 20; ++i) {
        memcpy(physical.data() + i * 48, logical.data() + i * 47, 47);
        physical[i * 48 + 47] = i < id_n ? (uint8_t)(identity[i] + i + 1) : 125;
    }
    memcpy(physical.data() + 960, logical.data() + 940, logical.size() - 940); return physical;
}

std::vector<uint8_t> fixture_loader(const char *identity) {
    auto data = bytes(777, 5);
    if (identity) {
        memcpy(data.data() + 64, identity, strlen(identity) + 1);
    }
    return data;
}

struct Fixture {
    MemoryStream stream;
    fm1_fwsc_package::Workspace workspace;
    fm1_fwsc_package::Package package;
    ota::SessionConfig config;
    explicit Fixture(const char *identity = "FM1_OFFICIAL_OPEN", bool type101 = true,
                     bool official_loader = false, const char *loader_identity = nullptr)
        : stream(make_fwsc(identity, {{"flash.bin",0,bytes(0x4000,3)},
                                     {"ota.bin",100,fixture_loader(loader_identity)},
                                     {"opaque.bin",101,type101 ? bytes(733,9) : std::vector<uint8_t>{}}},
                           official_loader)) {
        char error[128] = {};
        if (!fm1_fwsc_package::prepare(stream, &package, &workspace, {}, error, sizeof error))
            fprintf(stderr, "fixture prepare: %s\n", error);
        config.has_build_hash = true; config.loader_idle_ms = 1000; config.application_idle_ms = 2000;
        config.reconnect_ms = 3000; config.settle_ms = 10; config.community_kick_wait_ms = 2; config.community_pace_ms = 1;
        for (size_t i = 0; i < 32; ++i) config.build_hash[i] = (uint8_t)(0x80 + i);
    }
};

std::vector<uint8_t> frame(uint8_t cmd, const std::vector<uint8_t> &payload = {}) {
    std::vector<uint8_t> out(ota::MAX_SYSEX); size_t n = 0;
    if (!ota::make_frame(cmd, payload.data(), payload.size(), out.data(), out.size(), &n)) return {};
    out.resize(n); return out;
}
std::vector<uint8_t> identity(const char *s) { std::vector<uint8_t> p(27, 0); memcpy(p.data(), s, strlen(s)); return frame(0x11, p); }
std::vector<uint8_t> request(uint8_t seq, uint32_t address, uint32_t n) {
    std::vector<uint8_t> p(8, 0); p[0] = seq; put32(p, 1, address); p[5] = n; p[6] = n >> 8; p[7] = n >> 16; return frame(0x30, p);
}
std::vector<uint8_t> capability(const ota::SessionConfig &c, bool good = true) {
    std::vector<uint8_t> p(47, 0); memcpy(p.data(), "FMC1", 4); p[4] = 1; p[5] = c.family; p[7] = 1;
    p[9] = 2; put32(p, 10, 1048576); memcpy(p.data() + 14, c.build_hash, 32); if (!good) p[14] ^= 1; return frame(0x31, p);
}
std::vector<uint8_t> arm_ack(bool ok = true) { return frame(0x32, {(uint8_t)(ok ? 0 : 1)}); }
bool action_packet(const ota::Action &a, ota::Packet *p) { return a.type == ota::ACTION_SEND_FRAME && ota::parse_frame(a.bytes, a.length, p); }

const char *capability_name(ota::CapabilityObservation observation) {
    switch (observation) {
        case ota::CAPABILITY_VALID: return "VALID";
        case ota::CAPABILITY_TIMED_OUT: return "TIMED_OUT";
        case ota::CAPABILITY_MALFORMED: return "MALFORMED";
        case ota::CAPABILITY_UNSUPPORTED: return "UNSUPPORTED";
        case ota::CAPABILITY_TRANSPORT_FAILED: return "TRANSPORT_FAILED";
        case ota::CAPABILITY_RESCUE_LOADER: return "RESCUE_LOADER";
        default: return "NOT_OBSERVED";
    }
}

bool expect_mode(const fm1_fwsc_package::Package &package,
                 const ota::SessionConfig &config, const ota::TargetObservation &target,
                 ota::Mode expected, ota::Selection *selection) {
    ota::Selection actual;
    const bool accepted = ota::select_mode(package, config, target, &actual);
    if (!accepted || actual.mode != expected) {
        fprintf(stderr,
                "MODE SELECTION FAILED package=%s target=%s capability=%s expected=%s actual=%s reason=%s\n",
                fm1_fwsc_package::package_class_name(package.package_class),
                target.identity ? target.identity : "(null)", capability_name(target.capability_status),
                ota::mode_name(expected), accepted ? ota::mode_name(actual.mode) : "REJECTED",
                actual.reason[0] ? actual.reason : "(none)");
        return false;
    }
    if (selection) *selection = actual;
    return true;
}

ota::Selection selection(Fixture &f, const char *running, ota::CapabilityObservation cap,
                         bool force = false) {
    ota::TargetObservation target; target.identity = running; target.capability_status = cap; target.force_confirmed = force;
    target.capability.protocol_version = 1; target.capability.product_family = f.config.family;
    target.capability.updater_state = 0; target.capability.updater_format = 1;
    target.capability.maximum_request_length = 512; target.capability.flash_size = 1048576;
    memcpy(target.capability.build_hash, f.config.build_hash, 32);
    ota::Selection out; ota::select_mode(f.package, f.config, target, &out); return out;
}

bool framing_vectors_and_maximum_response() {
    const uint8_t expected[] = {0xf0,0x00,0x32,0x49,0x09,0x00,0x00,0x00,0x00,0x7f,0x01,0xf7};
    std::vector<uint8_t> f = frame(0x32, {0}); CHECK(f.size() == sizeof expected); CHECK(!memcmp(f.data(), expected, sizeof expected));
    std::vector<uint8_t> payload(520); for (size_t i = 0; i < payload.size(); ++i) payload[i] = (uint8_t)i;
    f = frame(0x30, payload); CHECK(!f.empty() && f.size() <= ota::MAX_SYSEX); ota::Packet packet;
    CHECK(ota::parse_frame(f.data(), f.size(), &packet)); CHECK(packet.length == 520); CHECK(!memcmp(packet.data, payload.data(), payload.size()));
    std::vector<uint8_t> usb(transport::MAX_USB_MIDI_BYTES); size_t usb_n = 0;
    CHECK(transport::packetize(f.data(), f.size(), usb.data(), usb.size(), &usb_n));
    CHECK(usb_n == ((f.size() + 2) / 3) * 4 && usb_n <= transport::MAX_USB_MIDI_BYTES);
    return true;
}

std::vector<uint8_t> midi_configuration(uint8_t iface, uint8_t in_ep, uint8_t out_ep,
                                        uint16_t mps = 64, bool midi = true,
                                        bool bulk = true) {
    std::vector<uint8_t> descriptor = {
        9, 2, 32, 0, 1, 1, 0, 0x80, 50,
        9, 4, iface, 0, 2, static_cast<uint8_t>(midi ? 1 : 3),
        static_cast<uint8_t>(midi ? 3 : 0), 0, 0,
        7, 5, out_ep, static_cast<uint8_t>(bulk ? 2 : 3),
        static_cast<uint8_t>(mps), static_cast<uint8_t>(mps >> 8), 0,
        7, 5, in_ep, static_cast<uint8_t>(bulk ? 2 : 3),
        static_cast<uint8_t>(mps), static_cast<uint8_t>(mps >> 8), 0,
    };
    return descriptor;
}

bool midi_discovery_and_reenumeration_generation() {
    transport::MidiInterface midi;
    auto first = midi_configuration(2, 0x81, 0x02);
    CHECK(transport::discover_midi_interface(first.data(), first.size(), &midi));
    CHECK(midi.interface_number == 2 && midi.in_endpoint == 0x81 &&
          midi.out_endpoint == 0x02 && midi.in_max_packet_size == 64);
    auto changed = midi_configuration(5, 0x84, 0x06, 32);
    CHECK(transport::discover_midi_interface(changed.data(), changed.size(), &midi));
    CHECK(midi.interface_number == 5 && midi.in_endpoint == 0x84 &&
          midi.out_endpoint == 0x06 && midi.in_max_packet_size == 32);
    auto unrelated = midi_configuration(1, 0x81, 0x01, 64, false);
    CHECK(!transport::discover_midi_interface(unrelated.data(), unrelated.size(), &midi));
    auto interrupt = midi_configuration(1, 0x81, 0x01, 64, true, false);
    CHECK(!transport::discover_midi_interface(interrupt.data(), interrupt.size(), &midi));
    first[0] = 0;
    CHECK(!transport::discover_midi_interface(first.data(), first.size(), &midi));

    transport::ConnectionGeneration generation;
    const uint32_t application = generation.attached(); generation.opened();
    CHECK(application != 0 && generation.current());
    generation.detached(); CHECK(!generation.current());
    const uint32_t loader = generation.attached();
    CHECK(loader != application && !generation.current());
    generation.opened(); CHECK(generation.current());
    generation.closed(); CHECK(!generation.current());
    return true;
}

bool fragmented_multiple_and_unrelated_midi() {
    auto one = identity("FM1_OFFICIAL_OPEN");
    auto two = frame(0x31, {1, 2, 3});
    std::vector<uint8_t> usb_one(transport::MAX_USB_MIDI_BYTES), usb_two(transport::MAX_USB_MIDI_BYTES);
    size_t one_n = 0, two_n = 0;
    CHECK(transport::packetize(one.data(), one.size(), usb_one.data(), usb_one.size(), &one_n));
    CHECK(transport::packetize(two.data(), two.size(), usb_two.data(), usb_two.size(), &two_n));
    transport::Decoder decoder; int frames = 0;
    const uint8_t note[4] = {0x09, 0x90, 60, 100};
    CHECK(decoder.consume(note) == transport::DECODE_MORE);
    for (size_t at = 0; at < one_n; at += 4) {
        const auto result = decoder.consume(usb_one.data() + at);
        if (result == transport::DECODE_FRAME) { ++frames; CHECK(decoder.length() == one.size()); decoder.reset(); }
        else CHECK(result == transport::DECODE_MORE);
    }
    for (size_t at = 0; at < two_n; at += 4) {
        const auto result = decoder.consume(usb_two.data() + at);
        if (result == transport::DECODE_FRAME) { ++frames; CHECK(decoder.length() == two.size()); decoder.reset(); }
        else CHECK(result == transport::DECODE_MORE);
    }
    CHECK(frames == 2);
    return true;
}

bool mode_selection_branches() {
    Fixture open; ota::TargetObservation t; t.identity = "FM-1_481"; t.capability_status = ota::CAPABILITY_TIMED_OUT;
    ota::Selection s; CHECK(expect_mode(open.package, open.config, t, ota::MODE_MIGRATION, &s));
    t.force_confirmed = true; CHECK(expect_mode(open.package, open.config, t, ota::MODE_LEGACY, &s));
    t.identity = "FM1_OFFICIAL_OPEN"; t.capability_status = ota::CAPABILITY_VALID;
    t.capability.protocol_version = 1; t.capability.product_family = 7; t.capability.updater_format = 1;
    t.capability.maximum_request_length = 512; t.capability.flash_size = 1048576;
    t.force_confirmed = false;
    CHECK(expect_mode(open.package, open.config, t, ota::MODE_TAGGED, &s)); CHECK(s.same_build == false);
    char selected_loader[ota::IDENTITY_SIZE] = {}; snprintf(selected_loader, sizeof selected_loader, "%s", s.loader_identity);
    t.identity = selected_loader; CHECK(expect_mode(open.package, open.config, t, ota::MODE_LOADER, &s));
    t.identity = "FM-1_8010602"; t.capability_status = ota::CAPABILITY_VALID;
    CHECK(expect_mode(open.package, open.config, t, ota::MODE_MIGRATION, &s));
    t.identity = "FM-1_8000500";
    CHECK(expect_mode(open.package, open.config, t, ota::MODE_MIGRATION, &s));
    t.identity = "FM1_OFFICIAL_OPEN";
    t.capability_status = ota::CAPABILITY_MALFORMED; CHECK(!ota::select_mode(open.package, open.config, t, &s));
    Fixture community("FM-1_901"); t = {}; t.identity = "FM-1_481"; t.capability_status = ota::CAPABILITY_TIMED_OUT;
    CHECK(expect_mode(community.package, community.config, t, ota::MODE_COMMUNITY, &s));
    t.force_confirmed = true; CHECK(expect_mode(community.package, community.config, t, ota::MODE_COMMUNITY, &s));
    t.identity = "FM-1_722"; t.force_confirmed = false; CHECK(expect_mode(community.package, community.config, t, ota::MODE_COMMUNITY, &s));
    t.capability_status = ota::CAPABILITY_TRANSPORT_FAILED; CHECK(!ota::select_mode(community.package, community.config, t, &s));
    t = {}; t.identity = "ota-FM-1_900"; t.capability_status = ota::CAPABILITY_RESCUE_LOADER;
    t.rescue_loader = true;
    CHECK(expect_mode(community.package, community.config, t, ota::MODE_LOADER, &s));
    t.rescue_loader = false;
    CHECK(!ota::select_mode(community.package, community.config, t, &s));

    t.force_confirmed = true;
    CHECK(!ota::select_mode(community.package, community.config, t, &s));
    t.force_confirmed = false;

    t.capability_status = ota::CAPABILITY_TIMED_OUT;
    CHECK(!ota::select_mode(community.package, community.config, t, &s));

    t.capability_status = ota::CAPABILITY_MALFORMED;
    CHECK(!ota::select_mode(community.package, community.config, t, &s));

    t.rescue_loader = true;
    t.capability_status = ota::CAPABILITY_TIMED_OUT;
    CHECK(!ota::select_mode(community.package, community.config, t, &s));

    t.capability_status = ota::CAPABILITY_RESCUE_LOADER;
    t.identity = "ota-FM-1_901";
    CHECK(!ota::select_mode(community.package, community.config, t, &s));

    t.identity = "ota-FM-1_900";
    CHECK(!ota::select_mode(open.package, open.config, t, &s));

    t = {};
    t.identity = "ota-FM-1_901";
    t.capability_status = ota::CAPABILITY_TIMED_OUT;
    CHECK(expect_mode(community.package, community.config, t, ota::MODE_LOADER, &s));
    return true;
}

bool rescue_loader_starts_application_without_package_loader_stage() {
    Fixture f("FM-1_901");
    ota::TargetObservation target;
    target.identity = "ota-FM-1_900";
    target.capability_status = ota::CAPABILITY_RESCUE_LOADER;
    target.rescue_loader = true;
    ota::Selection selection;
    CHECK(ota::select_mode(f.package, f.config, target, &selection));
    CHECK(selection.mode == ota::MODE_LOADER);
    ota::Session session;
    ota::Action action;
    CHECK(session.begin(f.package, f.config, selection, 0, &action));
    auto id = identity("ota-FM-1_900");
    CHECK(session.receive(id.data(), id.size(), 1, &action));
    CHECK(session.state() == ota::STATE_APPLICATION_TRANSFER);
    CHECK(action.type == ota::ACTION_SEND_FRAME && action.length == 6);
    auto request_bytes = request(1, 0, 32);
    CHECK(session.receive(request_bytes.data(), request_bytes.size(), 2, &action));
    ota::Packet response;
    CHECK(action_packet(action, &response));
    CHECK(response.command == 0x30 && response.length == 40);
    return true;
}

bool migration_restrictions() {
    Fixture nonofficial; ota::TargetObservation t; t.identity = "FM-1_003"; t.capability_status = ota::CAPABILITY_TIMED_OUT;
    t.updater_restriction = ota::UPDATER_REQUIRES_OFFICIAL_MATCHING_HEAD; ota::Selection s;
    CHECK(!ota::select_mode(nonofficial.package, nonofficial.config, t, &s));
    Fixture official("FM1_OFFICIAL_OPEN", true, true); uint16_t head = 0; CHECK(ota::package_flash_head(official.package, &head));
    CHECK(!ota::select_mode(official.package, official.config, t, &s));
    t.current_flash_head_known = true; t.current_flash_head = head; CHECK(ota::select_mode(official.package, official.config, t, &s));
    t.current_flash_head ^= 1; CHECK(!ota::select_mode(official.package, official.config, t, &s));
    return true;
}

bool tagged_complete_sequence_and_opaque_read() {
    Fixture f; ota::Selection s = selection(f, "FM1_OFFICIAL_OPEN", ota::CAPABILITY_VALID); CHECK(s.mode == ota::MODE_TAGGED);
    ota::Session session; ota::Action a; ota::Packet p; CHECK(session.begin(f.package, f.config, s, 0, &a));
    auto id = identity("FM1_OFFICIAL_OPEN"); CHECK(session.receive(id.data(), id.size(), 1, &a)); CHECK(action_packet(a, &p) && p.command == 0x31);
    auto cap = capability(f.config); CHECK(session.receive(cap.data(), cap.size(), 2, &a)); CHECK(action_packet(a, &p) && p.command == 0x32 && p.length == 38);
    auto ack = arm_ack(); CHECK(session.receive(ack.data(), ack.size(), 3, &a)); CHECK(session.state() == ota::STATE_LOADER_TRANSFER);
    const auto &opaque = f.package.components[2]; auto req = request(4, opaque.logical_offset, 512);
    CHECK(session.receive(req.data(), req.size(), 4, &a)); CHECK(action_packet(a, &p) && p.length == 520); CHECK(p.data[8] == 9);
    CHECK(session.receive(req.data(), req.size(), 5, &a)); CHECK(action_packet(a, &p));
    auto finish = request(5, ota::LOADER_FINISH, 8); CHECK(session.receive(finish.data(), finish.size(), 6, &a));
    CHECK(session.receive(req.data(), req.size(), 7, &a)); CHECK(action_packet(a, &p) && p.length == 520);
    CHECK(session.receive(finish.data(), finish.size(), 8, &a)); CHECK(action_packet(a, &p));
    CHECK(session.tick(16, &a)); CHECK(a.type == ota::ACTION_CLOSE_AND_WAIT_RECONNECT); CHECK(session.reconnected(17, &a));
    auto loader = identity(s.loader_identity); CHECK(session.receive(loader.data(), loader.size(), 18, &a)); CHECK(session.state() == ota::STATE_APPLICATION_TRANSFER);
    finish = request(6, ota::APPLICATION_FINISH, 8); CHECK(session.receive(finish.data(), finish.size(), 19, &a)); CHECK(session.disconnected(20, &a));
    CHECK(session.reconnected(21, &a)); CHECK(session.receive(id.data(), id.size(), 22, &a)); CHECK(action_packet(a, &p) && p.command == 0x31);
    CHECK(session.receive(cap.data(), cap.size(), 23, &a)); CHECK(a.type == ota::ACTION_COMPLETE); return true;
}

bool community_completion_wrong_loader_and_source_failures() {
    Fixture f("FM-1_901"); ota::Selection s = selection(f, "FM-1_722", ota::CAPABILITY_TIMED_OUT); CHECK(s.mode == ota::MODE_COMMUNITY);
    ota::Session session; ota::Action a; auto id = identity("FM-1_722"); CHECK(session.begin(f.package, f.config, s, 0, &a));
    CHECK(session.receive(id.data(), id.size(), 1, &a));
    CHECK(a.pre_send_delay_ms == 0);
    CHECK(a.post_send_delay_ms == f.config.community_kick_wait_ms);
    auto other_finish = request(1, ota::APPLICATION_FINISH, 8); CHECK(session.receive(other_finish.data(), other_finish.size(), 2, &a));
    CHECK(a.pre_send_delay_ms == f.config.community_pace_ms);
    CHECK(a.post_send_delay_ms == 0);
    CHECK(session.state() == ota::STATE_LOADER_TRANSFER);
    auto finish = request(2, ota::LOADER_FINISH, 8); CHECK(session.receive(finish.data(), finish.size(), 3, &a)); CHECK(session.disconnected(4, &a));
    CHECK(session.reconnected(5, &a)); auto wrong = identity("ota-FM-1_700"); CHECK(!session.receive(wrong.data(), wrong.size(), 6, &a));
    CHECK(session.failure() == ota::FAILURE_UNEXPECTED_IDENTITY);
    ota::Session changed; CHECK(changed.begin(f.package, f.config, s, 0, &a)); CHECK(changed.receive(id.data(), id.size(), 1, &a));
    f.stream.revision++; auto req = request(1, 0, 32); CHECK(!changed.receive(req.data(), req.size(), 2, &a)); CHECK(changed.failure() == ota::FAILURE_PACKAGE_READ);
    return true;
}

bool community_activation_wait_follows_kick_and_bounds_first_request() {
    Fixture shrub("FM-1_901", true, false, "ota-FM-1_901");
    shrub.config.community_kick_wait_ms = 2000;
    shrub.config.loader_idle_ms = 1000;
    ota::Selection s = selection(shrub, "FM-1_9673539", ota::CAPABILITY_TIMED_OUT);
    CHECK(s.mode == ota::MODE_COMMUNITY);

    ota::Session session;
    ota::Action action;
    CHECK(session.begin(shrub.package, shrub.config, s, 0, &action));
    auto james = identity("FM-1_9673539");
    CHECK(session.receive(james.data(), james.size(), 1, &action));
    static const uint8_t kick[] = {0xf0, 34, 36, 53, 127, 0xf7};
    CHECK(action.type == ota::ACTION_SEND_FRAME);
    CHECK(action.length == sizeof kick && !memcmp(action.bytes, kick, sizeof kick));
    CHECK(action.pre_send_delay_ms == 0);
    CHECK(action.post_send_delay_ms == shrub.config.community_kick_wait_ms);

    CHECK(session.tick(3000, &action));
    CHECK(session.state() == ota::STATE_LOADER_TRANSFER);
    CHECK(!session.tick(3001, &action));
    CHECK(session.failure() == ota::FAILURE_TRANSFER_TIMEOUT);
    return true;
}

bool invalid_requests_reconnect_timeout_and_final_build() {
    Fixture f; ota::Selection s = selection(f, "FM1_OFFICIAL_OPEN", ota::CAPABILITY_VALID); ota::Action a; auto id = identity("FM1_OFFICIAL_OPEN");
    ota::Session oversized; CHECK(oversized.begin(f.package, f.config, s, 0, &a)); CHECK(oversized.receive(id.data(), id.size(), 1, &a));
    auto cap = capability(f.config); CHECK(oversized.receive(cap.data(), cap.size(), 2, &a)); auto ack = arm_ack(); CHECK(oversized.receive(ack.data(), ack.size(), 3, &a));
    auto wrong_stage = request(1, ota::APPLICATION_FINISH, 8); CHECK(!oversized.receive(wrong_stage.data(), wrong_stage.size(), 4, &a)); CHECK(oversized.failure() == ota::FAILURE_STAGE_MISMATCH);
    CHECK(oversized.begin(f.package, f.config, s, 5, &a)); CHECK(oversized.receive(id.data(), id.size(), 6, &a)); CHECK(oversized.receive(cap.data(), cap.size(), 7, &a)); CHECK(oversized.receive(ack.data(), ack.size(), 8, &a));
    auto bad = request(1, 0, 513); CHECK(!oversized.receive(bad.data(), bad.size(), 9, &a)); CHECK(oversized.failure() == ota::FAILURE_REQUEST_LENGTH);
    ota::Session changed_capability; CHECK(changed_capability.begin(f.package, f.config, s, 0, &a)); CHECK(changed_capability.receive(id.data(), id.size(), 1, &a));
    auto changed = capability(f.config, false); CHECK(!changed_capability.receive(changed.data(), changed.size(), 2, &a)); CHECK(changed_capability.failure() == ota::FAILURE_CAPABILITY_CHANGED);
    ota::Session outside; CHECK(outside.begin(f.package, f.config, s, 0, &a)); CHECK(outside.receive(id.data(), id.size(), 1, &a)); CHECK(outside.receive(cap.data(), cap.size(), 2, &a)); CHECK(outside.receive(ack.data(), ack.size(), 3, &a));
    bad = request(1, f.package.logical_size - 1, 2); CHECK(!outside.receive(bad.data(), bad.size(), 4, &a)); CHECK(outside.failure() == ota::FAILURE_REQUEST_RANGE);
    ota::Session reconnect; CHECK(reconnect.begin(f.package, f.config, s, 0, &a)); CHECK(reconnect.receive(id.data(), id.size(), 1, &a)); CHECK(reconnect.receive(cap.data(), cap.size(), 2, &a)); CHECK(reconnect.receive(ack.data(), ack.size(), 3, &a));
    auto finish = request(1, ota::LOADER_FINISH, 8); CHECK(reconnect.receive(finish.data(), finish.size(), 4, &a)); CHECK(reconnect.disconnected(5, &a)); CHECK(!reconnect.tick(3005, &a)); CHECK(reconnect.failure() == ota::FAILURE_RECONNECT_TIMEOUT);
    ota::Session verify; CHECK(verify.begin(f.package, f.config, s, 0, &a)); CHECK(verify.receive(id.data(), id.size(), 1, &a)); CHECK(verify.receive(cap.data(), cap.size(), 2, &a)); CHECK(verify.receive(ack.data(), ack.size(), 3, &a));
    finish = request(1, ota::LOADER_FINISH, 8); CHECK(verify.receive(finish.data(), finish.size(), 4, &a)); CHECK(verify.disconnected(5, &a)); CHECK(verify.reconnected(6, &a)); auto loader = identity(s.loader_identity); CHECK(verify.receive(loader.data(), loader.size(), 7, &a));
    finish = request(2, ota::APPLICATION_FINISH, 8); CHECK(verify.receive(finish.data(), finish.size(), 8, &a)); CHECK(verify.disconnected(9, &a)); CHECK(verify.reconnected(10, &a)); CHECK(verify.receive(id.data(), id.size(), 11, &a));
    auto wrong_build = capability(f.config, false); CHECK(!verify.receive(wrong_build.data(), wrong_build.size(), 12, &a)); CHECK(verify.failure() == ota::FAILURE_FINAL_VERIFICATION);
    return true;
}

bool final_identity_readiness_window_is_extended_only_after_application_reconnect() {
    Fixture f("FM-1_901");
    ota::Selection s = selection(f, "FM-1_481", ota::CAPABILITY_TIMED_OUT);
    ota::Action action;
    ota::Packet packet;
    auto running = identity("FM-1_481");
    auto loader = identity(s.loader_identity);
    auto finish_loader = request(1, ota::LOADER_FINISH, 8);
    auto finish_application = request(2, ota::APPLICATION_FINISH, 8);

    ota::Session delayed;
    CHECK(delayed.begin(f.package, f.config, s, 0, &action));
    CHECK(delayed.receive(running.data(), running.size(), 1, &action));
    CHECK(delayed.receive(finish_loader.data(), finish_loader.size(), 2, &action));
    CHECK(delayed.disconnected(3, &action));
    CHECK(delayed.reconnected(4, &action));
    CHECK(delayed.receive(loader.data(), loader.size(), 5, &action));
    CHECK(delayed.receive(finish_application.data(), finish_application.size(), 6, &action));
    CHECK(delayed.disconnected(7, &action));
    CHECK(delayed.reconnected(10, &action));
    CHECK(delayed.state() == ota::STATE_FINAL_IDENTITY);
    CHECK(action_packet(action, &packet) && packet.command == 0x11);
    for (uint32_t attempt = 2; attempt <= 6; ++attempt) {
        CHECK(delayed.tick(10 + (attempt - 1) * 750, &action));
        CHECK(action_packet(action, &packet) && packet.command == 0x11);
        CHECK(delayed.state() == ota::STATE_FINAL_IDENTITY);
    }
    auto installed = identity("FM-1_901");
    CHECK(delayed.receive(installed.data(), installed.size(), 3761, &action));
    CHECK(action.type == ota::ACTION_COMPLETE);
    CHECK(delayed.state() == ota::STATE_COMPLETE);
    CHECK(delayed.failure() == ota::FAILURE_NONE);
    CHECK(delayed.final_identity_valid());
    CHECK(strcmp(delayed.final_identity(), "FM-1_901") == 0);

    ota::Session silent;
    CHECK(silent.begin(f.package, f.config, s, 0, &action));
    CHECK(silent.receive(running.data(), running.size(), 1, &action));
    CHECK(silent.receive(finish_loader.data(), finish_loader.size(), 2, &action));
    CHECK(silent.disconnected(3, &action));
    CHECK(silent.reconnected(4, &action));
    CHECK(silent.receive(loader.data(), loader.size(), 5, &action));
    CHECK(silent.receive(finish_application.data(), finish_application.size(), 6, &action));
    CHECK(silent.disconnected(7, &action));
    CHECK(silent.reconnected(10, &action));
    for (uint32_t attempt = 2; attempt <= 16; ++attempt) {
        CHECK(silent.tick(10 + (attempt - 1) * 750, &action));
        CHECK(action_packet(action, &packet) && packet.command == 0x11);
    }
    CHECK(!silent.tick(10 + 16 * 750, &action));
    CHECK(silent.failure() == ota::FAILURE_IDENTITY_TIMEOUT);
    CHECK(silent.state() == ota::STATE_FAILED);
    CHECK(!silent.final_identity_valid());

    ota::Session mismatch;
    CHECK(mismatch.begin(f.package, f.config, s, 0, &action));
    CHECK(mismatch.receive(running.data(), running.size(), 1, &action));
    CHECK(mismatch.receive(finish_loader.data(), finish_loader.size(), 2, &action));
    CHECK(mismatch.disconnected(3, &action));
    CHECK(mismatch.reconnected(4, &action));
    CHECK(mismatch.receive(loader.data(), loader.size(), 5, &action));
    CHECK(mismatch.receive(finish_application.data(), finish_application.size(), 6, &action));
    CHECK(mismatch.disconnected(7, &action));
    CHECK(mismatch.reconnected(10, &action));
    auto wrong = identity("FM-1_777");
    CHECK(!mismatch.receive(wrong.data(), wrong.size(), 11, &action));
    CHECK(mismatch.failure() == ota::FAILURE_UNEXPECTED_IDENTITY);
    CHECK(strcmp(mismatch.expected_identity(), "FM-1_901") == 0);
    CHECK(mismatch.final_identity_valid());
    CHECK(strcmp(mismatch.final_identity(), "FM-1_777") == 0);

    ota::Session precheck;
    CHECK(precheck.begin(f.package, f.config, s, 0, &action));
    CHECK(precheck.tick(750, &action));
    CHECK(action_packet(action, &packet) && packet.command == 0x11);
    CHECK(precheck.tick(1500, &action));
    CHECK(action_packet(action, &packet) && packet.command == 0x11);
    CHECK(!precheck.tick(2250, &action));
    CHECK(precheck.failure() == ota::FAILURE_IDENTITY_TIMEOUT);

    ota::Session loader_silent;
    CHECK(loader_silent.begin(f.package, f.config, s, 0, &action));
    CHECK(loader_silent.receive(running.data(), running.size(), 1, &action));
    CHECK(loader_silent.receive(finish_loader.data(), finish_loader.size(), 2, &action));
    CHECK(loader_silent.disconnected(3, &action));
    CHECK(loader_silent.reconnected(10, &action));
    CHECK(loader_silent.state() == ota::STATE_LOADER_IDENTITY);
    CHECK(loader_silent.tick(760, &action));
    CHECK(action_packet(action, &packet) && packet.command == 0x11);
    CHECK(loader_silent.tick(1510, &action));
    CHECK(action_packet(action, &packet) && packet.command == 0x11);
    CHECK(!loader_silent.tick(2260, &action));
    CHECK(loader_silent.failure() == ota::FAILURE_IDENTITY_TIMEOUT);
    return true;
}

bool explicit_authorization_refusal_and_transfer_idle_boundary() {
    Fixture f;
    ota::Selection s = selection(f, "FM1_OFFICIAL_OPEN", ota::CAPABILITY_VALID);
    ota::Action action;
    auto id = identity("FM1_OFFICIAL_OPEN");
    auto cap = capability(f.config);

    ota::Session refused;
    CHECK(refused.begin(f.package, f.config, s, 0, &action));
    CHECK(refused.receive(id.data(), id.size(), 1, &action));
    CHECK(refused.receive(cap.data(), cap.size(), 2, &action));
    auto rejected = arm_ack(false);
    CHECK(!refused.receive(rejected.data(), rejected.size(), 3, &action));
    CHECK(refused.failure() == ota::FAILURE_AUTHORIZATION_REFUSED);
    CHECK(action.type == ota::ACTION_FAILED);

    s.mode = ota::MODE_LOADER;
    snprintf(s.target_identity, sizeof s.target_identity, "%s", s.loader_identity);
    ota::Session idle;
    CHECK(idle.begin(f.package, f.config, s, 0, &action));
    auto loader = identity(s.loader_identity);
    CHECK(idle.receive(loader.data(), loader.size(), 1, &action));
    CHECK(idle.state() == ota::STATE_APPLICATION_TRANSFER);
    CHECK(idle.tick(2000, &action));
    CHECK(idle.state() == ota::STATE_APPLICATION_TRANSFER);
    CHECK(!idle.tick(2001, &action));
    CHECK(idle.failure() == ota::FAILURE_TRANSFER_TIMEOUT);
    CHECK(action.type == ota::ACTION_FAILED);
    return true;
}

bool active_transfer_disconnects_resume_by_validated_identity() {
    Fixture f("FM-1_901");
    ota::Selection s = selection(f, "FM-1_481", ota::CAPABILITY_TIMED_OUT);
    ota::Session session;
    ota::Action action;
    ota::Packet packet;
    auto running = identity("FM-1_481");
    CHECK(session.begin(f.package, f.config, s, 0, &action));
    CHECK(session.receive(running.data(), running.size(), 1, &action));
    auto req = request(1, 0, 32);
    CHECK(session.receive(req.data(), req.size(), 2, &action));
    CHECK(action_packet(action, &packet));

    CHECK(session.disconnected(3, &action));
    CHECK(session.state() == ota::STATE_LOADER_TRANSFER_RECONNECT);
    CHECK(action.type == ota::ACTION_CLOSE_AND_WAIT_RECONNECT);
    CHECK(session.reconnected(4, &action));
    CHECK(action_packet(action, &packet) && packet.command == 0x11);
    CHECK(session.receive(running.data(), running.size(), 5, &action));
    CHECK(session.state() == ota::STATE_LOADER_TRANSFER);
    CHECK(action.type == ota::ACTION_NONE);
    CHECK(session.receive(req.data(), req.size(), 6, &action));
    CHECK(action_packet(action, &packet));

    CHECK(session.disconnected(7, &action));
    CHECK(session.reconnected(8, &action));
    auto loader = identity(s.loader_identity);
    CHECK(session.receive(loader.data(), loader.size(), 9, &action));
    CHECK(session.state() == ota::STATE_APPLICATION_TRANSFER);
    CHECK(action.type == ota::ACTION_SEND_FRAME && action.length == 6);

    CHECK(session.disconnected(10, &action));
    CHECK(session.state() == ota::STATE_APPLICATION_TRANSFER_RECONNECT);
    CHECK(session.reconnected(11, &action));
    CHECK(session.receive(loader.data(), loader.size(), 12, &action));
    CHECK(session.state() == ota::STATE_APPLICATION_TRANSFER);
    CHECK(action.type == ota::ACTION_NONE);
    CHECK(session.receive(req.data(), req.size(), 13, &action));
    CHECK(action_packet(action, &packet));
    return true;
}

bool active_transfer_reconnect_is_bounded_and_fails_closed() {
    Fixture f("FM-1_901");
    f.config.reconnect_ms = 40000;
    ota::Selection s = selection(f, "FM-1_481", ota::CAPABILITY_TIMED_OUT);
    ota::Session timeout;
    ota::Action action;
    auto running = identity("FM-1_481");
    CHECK(timeout.begin(f.package, f.config, s, 0, &action));
    CHECK(timeout.receive(running.data(), running.size(), 1, &action));
    CHECK(timeout.disconnected(10, &action));
    CHECK(timeout.tick(20009, &action));
    CHECK(!timeout.tick(20010, &action));
    CHECK(timeout.failure() == ota::FAILURE_RECONNECT_TIMEOUT);

    ota::Session wrong;
    CHECK(wrong.begin(f.package, f.config, s, 0, &action));
    CHECK(wrong.receive(running.data(), running.size(), 1, &action));
    CHECK(wrong.disconnected(2, &action));
    CHECK(wrong.reconnected(3, &action));
    auto unrelated = identity("FM-1_777");
    CHECK(!wrong.receive(unrelated.data(), unrelated.size(), 4, &action));
    CHECK(wrong.failure() == ota::FAILURE_RECONNECT_IDENTITY);
    CHECK(strstr(wrong.failure_text(), "expected OTA stage") != nullptr);
    return true;
}

class FakeLink : public transport::Link {
public:
    bool connected_value = false, cancelled_value = false; uint32_t now = 0; int closes = 0, opens = 0;
    size_t maximum_write = 0; transport::IoResult read_result = transport::IO_TIMED_OUT;
    transport::IoResult open(uint32_t) override { connected_value = true; ++opens; return transport::IO_OK; }
    void close() override { connected_value = false; ++closes; }
    bool connected() const override { return connected_value; }
    transport::IoResult write(const uint8_t *, size_t length, uint32_t, size_t *moved) override {
        *moved = maximum_write && maximum_write < length ? maximum_write : length;
        return transport::IO_OK;
    }
    transport::IoResult read(uint8_t *, size_t, uint32_t timeout, size_t *received) override {
        *received = 0; now += timeout; connected_value = read_result != transport::IO_DISCONNECTED;
        return read_result;
    }
    uint32_t now_ms() const override { return now; }
    bool cancelled() const override { return cancelled_value; }
    transport::IoResult delay_ms(uint32_t duration) override { now += duration; return cancelled_value ? transport::IO_CANCELLED : transport::IO_OK; }
};

class ActiveDisconnectLink : public transport::Link {
public:
    std::vector<std::vector<uint8_t>> replies;
    size_t next_reply = 0;
    uint32_t now = 0;
    int opens = 0;
    int writes = 0;
    bool connected_value = false;
    std::vector<uint8_t> usb_reply;
    size_t usb_reply_at = 0;

    transport::IoResult open(uint32_t timeout) override {
        ++opens;
        if (opens == 1) {
            connected_value = true;
            return transport::IO_OK;
        }
        now += timeout;
        return transport::IO_TIMED_OUT;
    }
    void close() override { connected_value = false; }
    bool connected() const override { return connected_value; }
    transport::IoResult write(const uint8_t *, size_t length, uint32_t, size_t *moved) override {
        ++writes;
        *moved = 0;
        if (writes == 5) {
            connected_value = false;
            return transport::IO_DISCONNECTED;
        }
        *moved = length;
        return transport::IO_OK;
    }
    transport::IoResult read(uint8_t *out, size_t capacity, uint32_t timeout,
                             size_t *received) override {
        if (usb_reply_at >= usb_reply.size() && next_reply >= replies.size()) {
            now += timeout;
            *received = 0;
            return transport::IO_TIMED_OUT;
        }
        if (usb_reply_at >= usb_reply.size()) {
            usb_reply.assign(transport::MAX_USB_MIDI_BYTES, 0);
            size_t usb_n = 0;
            if (!transport::packetize(replies[next_reply].data(), replies[next_reply].size(),
                                      usb_reply.data(), usb_reply.size(), &usb_n))
                return transport::IO_FAILED;
            usb_reply.resize(usb_n);
            usb_reply_at = 0;
            ++next_reply;
        }
        size_t take = usb_reply.size() - usb_reply_at;
        if (take > capacity) take = capacity - capacity % 4;
        if (!take) return transport::IO_FAILED;
        memcpy(out, usb_reply.data() + usb_reply_at, take);
        usb_reply_at += take;
        *received = take;
        return transport::IO_OK;
    }
    uint32_t now_ms() const override { return now; }
    bool cancelled() const override { return false; }
    transport::IoResult delay_ms(uint32_t duration) override {
        now += duration;
        return transport::IO_OK;
    }
};

class CommunityHandoverLink : public transport::Link {
public:
    explicit CommunityHandoverLink(bool detach_after_failure)
        : detach_after_failure_(detach_after_failure) {}

    std::vector<std::vector<uint8_t>> replies;
    size_t next_reply = 0;
    std::vector<uint8_t> usb_reply;
    size_t usb_reply_at = 0;
    uint32_t now = 0;
    int opens = 0;
    int writes = 0;
    int disconnects = 0;
    unsigned final_identity_writes = 0;
    uint32_t final_identity_delay_ms = 0;
    uint32_t final_identity_waited_ms = 0;
    bool connected_value = false;

    transport::IoResult open(uint32_t) override {
        ++opens;
        connected_value = true;
        return transport::IO_OK;
    }
    void close() override { connected_value = false; }
    bool connected() const override { return connected_value; }
    transport::IoResult write(const uint8_t *, size_t length, uint32_t, size_t *moved) override {
        ++writes;
        if (opens >= 3) ++final_identity_writes;
        if (writes == 3) {
            *moved = 0;
            return transport::IO_FAILED;
        }
        *moved = length;
        return transport::IO_OK;
    }
    transport::IoResult read(uint8_t *out, size_t capacity, uint32_t timeout,
                             size_t *received) override {
        if (opens >= 3 && next_reply + 1 == replies.size() &&
            usb_reply_at >= usb_reply.size() &&
            final_identity_waited_ms < final_identity_delay_ms) {
            final_identity_waited_ms += timeout;
            now += timeout;
            *received = 0;
            return transport::IO_TIMED_OUT;
        }
        if (detach_after_failure_ &&
            usb_reply_at >= usb_reply.size() &&
            next_reply + 1 == replies.size() && opens < 3) {
            now += timeout;
            *received = 0;
            return transport::IO_TIMED_OUT;
        }
        if (usb_reply_at >= usb_reply.size() && next_reply >= replies.size()) {
            now += timeout;
            *received = 0;
            return transport::IO_TIMED_OUT;
        }
        if (usb_reply_at >= usb_reply.size()) {
            usb_reply.assign(transport::MAX_USB_MIDI_BYTES, 0);
            size_t usb_n = 0;
            if (!transport::packetize(replies[next_reply].data(), replies[next_reply].size(),
                                      usb_reply.data(), usb_reply.size(), &usb_n))
                return transport::IO_FAILED;
            usb_reply.resize(usb_n);
            usb_reply_at = 0;
            ++next_reply;
        }
        size_t take = usb_reply.size() - usb_reply_at;
        if (take > capacity) take = capacity - capacity % 4;
        if (!take) return transport::IO_FAILED;
        memcpy(out, usb_reply.data() + usb_reply_at, take);
        usb_reply_at += take;
        *received = take;
        return transport::IO_OK;
    }
    uint32_t now_ms() const override { return now; }
    bool cancelled() const override { return false; }
    transport::IoResult delay_ms(uint32_t duration) override {
        now += duration;
        if (writes == 3 && detach_after_failure_ && connected_value) {
            connected_value = false;
            ++disconnects;
        }
        return transport::IO_OK;
    }

private:
    bool detach_after_failure_;
};

class ActivationOrderLink : public transport::Link {
public:
    std::vector<uint8_t> identity_reply;
    std::vector<uint8_t> usb_reply;
    size_t usb_reply_at = 0;
    uint32_t now = 0;
    int writes = 0;
    bool connected_value = false;
    bool identity_sent = false;
    bool kick_written = false;
    bool kick_wait_after_write = false;
    bool stop_after_wait = false;

    transport::IoResult open(uint32_t) override {
        connected_value = true;
        return transport::IO_OK;
    }
    void close() override { connected_value = false; }
    bool connected() const override { return connected_value; }
    transport::IoResult write(const uint8_t *, size_t length, uint32_t, size_t *moved) override {
        ++writes;
        *moved = length;
        if (writes == 2) kick_written = true;
        return transport::IO_OK;
    }
    transport::IoResult read(uint8_t *out, size_t capacity, uint32_t timeout,
                             size_t *received) override {
        if (!identity_sent) {
            usb_reply.assign(transport::MAX_USB_MIDI_BYTES, 0);
            size_t usb_n = 0;
            if (!transport::packetize(identity_reply.data(), identity_reply.size(),
                                      usb_reply.data(), usb_reply.size(), &usb_n))
                return transport::IO_FAILED;
            usb_reply.resize(usb_n);
            identity_sent = true;
        } else if (usb_reply_at >= usb_reply.size()) {
            now += timeout;
            *received = 0;
            return transport::IO_TIMED_OUT;
        }
        size_t take = usb_reply.size() - usb_reply_at;
        if (take > capacity) take = capacity - capacity % 4;
        memcpy(out, usb_reply.data() + usb_reply_at, take);
        usb_reply_at += take;
        *received = take;
        return transport::IO_OK;
    }
    uint32_t now_ms() const override { return now; }
    bool cancelled() const override { return stop_after_wait; }
    transport::IoResult delay_ms(uint32_t duration) override {
        kick_wait_after_write = kick_written;
        now += duration;
        stop_after_wait = true;
        return transport::IO_OK;
    }
};

bool jamesos_to_shrub_kick_is_sent_before_reference_wait() {
    Fixture shrub("FM-1_901", true, false, "ota-FM-1_901");
    ota::Selection s = selection(shrub, "FM-1_9673539", ota::CAPABILITY_TIMED_OUT);
    CHECK(s.mode == ota::MODE_COMMUNITY);

    ActivationOrderLink link;
    link.identity_reply = identity("FM-1_9673539");
    ota::Session session;
    transport::Adapter adapter(link);
    CHECK(adapter.start(&session, shrub.package, shrub.config, s, 1000) ==
          transport::RESULT_INTERRUPTED_ACTIVE_UPDATE);
    CHECK(link.writes == 2);
    CHECK(link.kick_written);
    CHECK(link.kick_wait_after_write);
    CHECK(link.now == shrub.config.community_kick_wait_ms);
    return true;
}

class NoisyApplicationLink : public transport::Link {
public:
    std::vector<uint8_t> identity_reply;
    std::vector<uint8_t> usb_reply;
    size_t usb_reply_at = 0;
    uint32_t now = 0;
    unsigned cancellation_polls = 0;
    unsigned noise_reads = 0;
    bool connected_value = false;
    bool identity_sent = false;

    transport::IoResult open(uint32_t) override {
        connected_value = true;
        return transport::IO_OK;
    }
    void close() override { connected_value = false; }
    bool connected() const override { return connected_value; }
    transport::IoResult write(const uint8_t *, size_t length, uint32_t, size_t *moved) override {
        *moved = length;
        return transport::IO_OK;
    }
    transport::IoResult read(uint8_t *out, size_t capacity, uint32_t timeout,
                             size_t *received) override {
        now += timeout;
        if (!identity_sent) {
            usb_reply.assign(transport::MAX_USB_MIDI_BYTES, 0);
            size_t usb_n = 0;
            if (!transport::packetize(identity_reply.data(), identity_reply.size(),
                                      usb_reply.data(), usb_reply.size(), &usb_n))
                return transport::IO_FAILED;
            usb_reply.resize(usb_n);
            identity_sent = true;
        } else if (usb_reply_at >= usb_reply.size()) {
            if ((noise_reads++ & 1u) == 0) {
                usb_reply = {0x09, 0x90, 60, 100};
            } else {
                const auto ignored = frame(0x31);
                usb_reply.assign(transport::MAX_USB_MIDI_BYTES, 0);
                size_t usb_n = 0;
                if (!transport::packetize(ignored.data(), ignored.size(), usb_reply.data(),
                                          usb_reply.size(), &usb_n))
                    return transport::IO_FAILED;
                usb_reply.resize(usb_n);
            }
            usb_reply_at = 0;
        }
        size_t take = usb_reply.size() - usb_reply_at;
        if (take > capacity) take = capacity - capacity % 4;
        if (!take) return transport::IO_FAILED;
        memcpy(out, usb_reply.data() + usb_reply_at, take);
        usb_reply_at += take;
        *received = take;
        return transport::IO_OK;
    }
    uint32_t now_ms() const override { return now; }
    bool cancelled() const override {
        ++const_cast<NoisyApplicationLink *>(this)->cancellation_polls;
        return false;
    }
    transport::IoResult delay_ms(uint32_t duration) override {
        now += duration;
        return transport::IO_OK;
    }
};

bool unrelated_midi_and_ui_polling_do_not_extend_transfer_deadline() {
    Fixture f;
    ota::Selection s = selection(f, "FM1_OFFICIAL_OPEN", ota::CAPABILITY_VALID);
    s.mode = ota::MODE_LOADER;
    snprintf(s.target_identity, sizeof s.target_identity, "%s", s.loader_identity);
    NoisyApplicationLink link;
    link.identity_reply = identity(s.loader_identity);
    ota::Session session;
    transport::Adapter adapter(link);
    CHECK(adapter.start(&session, f.package, f.config, s, 1000) ==
          transport::RESULT_SESSION_FAILED);
    CHECK(session.failure() == ota::FAILURE_TRANSFER_TIMEOUT);
    CHECK(link.now >= f.config.application_idle_ms);
    CHECK(link.cancellation_polls > 1);
    CHECK(link.noise_reads > 1);
    CHECK(!link.connected());
    return true;
}

bool write_side_disconnect_enters_reconnect_wait() {
    Fixture f;
    ota::Selection s = selection(f, "FM1_OFFICIAL_OPEN", ota::CAPABILITY_VALID);
    ActiveDisconnectLink link;
    link.replies.push_back(identity("FM1_OFFICIAL_OPEN"));
    link.replies.push_back(capability(f.config));
    link.replies.push_back(arm_ack());
    link.replies.push_back(request(1, 0, 32));
    ota::Session session;
    transport::Adapter adapter(link);
    CHECK(adapter.start(&session, f.package, f.config, s, 1000) ==
          transport::RESULT_SESSION_FAILED);
    CHECK(link.writes == 5 && link.opens > 1);
    CHECK(session.failure() == ota::FAILURE_RECONNECT_TIMEOUT);
    return true;
}

bool community_updater_io_failure_handover_continues_after_verified_reconnect() {
    Fixture f("FM-1_901", true, false, "ota-FM-1_901");
    ota::Selection s = selection(f, "FM-1_918", ota::CAPABILITY_TIMED_OUT);
    CHECK(s.mode == ota::MODE_COMMUNITY);
    CHECK(strcmp(s.loader_identity, "ota-FM-1_901") == 0);

    CommunityHandoverLink link(true);
    link.replies.push_back(identity("FM-1_918"));
    link.replies.push_back(request(1, 0, 32));
    link.replies.push_back(identity("ota-FM-1_901"));
    link.replies.push_back(request(2, 0, 32));
    link.replies.push_back(request(3, ota::APPLICATION_FINISH, 8));
    link.replies.push_back(identity("FM-1_901"));

    ota::Session session;
    transport::Adapter adapter(link);
    unsigned service_calls = 0;
    auto service = [](void *context) {
        ++*static_cast<unsigned *>(context);
    };
    CHECK(adapter.start(&session, f.package, f.config, s, 1000,
                        nullptr, nullptr, nullptr, nullptr,
                        service, &service_calls) ==
          transport::RESULT_COMPLETE);
    CHECK(session.state() == ota::STATE_COMPLETE);
    CHECK(session.failure() == ota::FAILURE_NONE);
    CHECK(link.disconnects == 1);
    CHECK(link.opens == 3);
    CHECK(link.final_identity_writes == 1);
    CHECK(link.next_reply == link.replies.size());
    CHECK(service_calls == 2);
    return true;
}

bool transport_retries_final_identity_until_delayed_application_is_ready() {
    Fixture f("FM-1_901", true, false, "ota-FM-1_901");
    ota::Selection s = selection(f, "FM-1_918", ota::CAPABILITY_TIMED_OUT);
    CommunityHandoverLink link(true);
    link.final_identity_delay_ms = 3750;
    link.replies.push_back(identity("FM-1_918"));
    link.replies.push_back(request(1, 0, 32));
    link.replies.push_back(identity("ota-FM-1_901"));
    link.replies.push_back(request(2, 0, 32));
    link.replies.push_back(request(3, ota::APPLICATION_FINISH, 8));
    link.replies.push_back(identity("FM-1_901"));

    ota::Session session;
    transport::Adapter adapter(link);
    CHECK(adapter.start(&session, f.package, f.config, s, 1000) ==
          transport::RESULT_COMPLETE);
    CHECK(link.final_identity_waited_ms == 3750);
    CHECK(link.final_identity_writes == 6);
    CHECK(session.state() == ota::STATE_COMPLETE);
    CHECK(session.failure() == ota::FAILURE_NONE);
    CHECK(session.final_identity_valid());
    CHECK(strcmp(session.final_identity(), "FM-1_901") == 0);
    return true;
}

bool persistent_write_io_failure_remains_terminal() {
    Fixture f("FM-1_901", true, false, "ota-FM-1_901");
    ota::Selection s = selection(f, "FM-1_918", ota::CAPABILITY_TIMED_OUT);
    CommunityHandoverLink link(false);
    link.replies.push_back(identity("FM-1_918"));
    link.replies.push_back(request(1, 0, 32));

    ota::Session session;
    transport::Adapter adapter(link);
    CHECK(adapter.start(&session, f.package, f.config, s, 1000) ==
          transport::RESULT_IO_FAILED);
    CHECK(link.disconnects == 0);
    CHECK(link.opens == 1);
    CHECK(link.writes == 3);
    CHECK(link.next_reply == link.replies.size());
    return true;
}

bool transport_partial_disconnect_and_repeated_cleanup() {
    Fixture f; ota::Selection s = selection(f, "FM1_OFFICIAL_OPEN", ota::CAPABILITY_VALID);
    ota::Session session; FakeLink partial; partial.maximum_write = 4;
    transport::Adapter adapter(partial);
    CHECK(adapter.start(&session, f.package, f.config, s, 1) == transport::RESULT_SESSION_FAILED);
    CHECK(partial.opens == 1 && partial.closes >= 1);

    ota::Session disconnected; FakeLink lost; lost.read_result = transport::IO_DISCONNECTED;
    transport::Adapter lost_adapter(lost);
    CHECK(lost_adapter.start(&disconnected, f.package, f.config, s, 1000) ==
          transport::RESULT_SESSION_FAILED);
    CHECK(!lost.connected() && lost.closes >= 1);

    for (int i = 0; i < 3; ++i) {
        ota::Session repeated; FakeLink link; link.cancelled_value = true;
        transport::Adapter repeated_adapter(link);
        CHECK(repeated_adapter.start(&repeated, f.package, f.config, s, 1000) ==
              transport::RESULT_CANCELLED_BEFORE_ACTIVATION);
        CHECK(!link.connected() && link.opens == 1 && link.closes >= 1);
    }
    return true;
}

bool cancellation_and_hardware_lock() {
    Fixture f; ota::Selection s = selection(f, "FM1_OFFICIAL_OPEN", ota::CAPABILITY_VALID); ota::Session session; FakeLink link; link.cancelled_value = true;
    struct Progress { ota::Stage stage = ota::STAGE_DONE; unsigned calls = 0; } progress;
    auto callback = [](void *context, ota::Stage stage, uint8_t) {
        Progress &value = *static_cast<Progress *>(context);
        value.stage = stage;
        ++value.calls;
    };
    transport::Adapter adapter(link); CHECK(adapter.start(&session, f.package, f.config, s, 1000,
                                                          callback, &progress) == transport::RESULT_CANCELLED_BEFORE_ACTIVATION);
    CHECK(progress.calls == 1 && progress.stage == ota::STAGE_IDENTIFY);
    CHECK(!official_legacy_ota_hardware::enabled()); CHECK(official_legacy_ota_hardware::run(&session, f.package, f.config, s, 1000, nullptr, nullptr) == transport::RESULT_INVALID_ARGUMENT);
    return true;
}

bool reconnect_progress_is_reported_while_waiting_and_verifying() {
    Fixture f("FM-1_901");
    ota::Selection s = selection(f, "FM-1_481", ota::CAPABILITY_TIMED_OUT);
    ota::Session session;
    ota::Action action;
    struct Progress { ota::Stage stage = ota::STAGE_DONE; unsigned calls = 0; } progress;
    auto callback = [](void *context, ota::Stage stage, uint8_t) {
        Progress &value = *static_cast<Progress *>(context);
        value.stage = stage;
        ++value.calls;
    };
    CHECK(session.begin(f.package, f.config, s, 0, &action, callback, &progress));
    auto id = identity("FM-1_481");
    CHECK(session.receive(id.data(), id.size(), 1, &action));
    auto finish = request(1, ota::LOADER_FINISH, 8);
    CHECK(session.receive(finish.data(), finish.size(), 2, &action));
    CHECK(session.disconnected(3, &action));
    CHECK(progress.stage == ota::STAGE_RECONNECT_LOADER);
    CHECK(session.reconnected(4, &action));
    auto loader = identity(s.loader_identity);
    CHECK(session.receive(loader.data(), loader.size(), 5, &action));
    finish = request(2, ota::APPLICATION_FINISH, 8);
    CHECK(session.receive(finish.data(), finish.size(), 6, &action));
    CHECK(session.disconnected(7, &action));
    CHECK(progress.stage == ota::STAGE_RECONNECT_APPLICATION);
    CHECK(session.reconnected(8, &action));
    CHECK(progress.stage == ota::STAGE_VERIFY);
    return true;
}

void run(const char *name, bool (*test)()) { if (test()) { ++passed; printf("PASS %s\n", name); } else { ++failed; printf("FAIL %s\n", name); } }
}  // namespace

int main() {
    run("reference framing and maximum response", framing_vectors_and_maximum_response);
    run("MIDI discovery and re-enumeration generation", midi_discovery_and_reenumeration_generation);
    run("fragmented multiple and unrelated MIDI", fragmented_multiple_and_unrelated_midi);
    run("mode selection branches", mode_selection_branches);
    run("rescue loader direct application sequence", rescue_loader_starts_application_without_package_loader_stage);
    run("migration restrictions", migration_restrictions);
    run("tagged complete sequence and opaque read", tagged_complete_sequence_and_opaque_read);
    run("community completion loader and source failures", community_completion_wrong_loader_and_source_failures);
    run("community activation wait follows kick", community_activation_wait_follows_kick_and_bounds_first_request);
    run("invalid requests reconnect and verification", invalid_requests_reconnect_timeout_and_final_build);
    run("final identity readiness window is application-only", final_identity_readiness_window_is_extended_only_after_application_reconnect);
    run("authorization refusal and transfer idle boundary", explicit_authorization_refusal_and_transfer_idle_boundary);
    run("active transfer disconnect identity continuation", active_transfer_disconnects_resume_by_validated_identity);
    run("active transfer reconnect bounded and fail closed", active_transfer_reconnect_is_bounded_and_fails_closed);
    run("cancellation and hardware lock", cancellation_and_hardware_lock);
    run("reconnect progress while waiting and verifying", reconnect_progress_is_reported_while_waiting_and_verifying);
    run("transport partial disconnect and repeated cleanup", transport_partial_disconnect_and_repeated_cleanup);
    run("write-side disconnect enters reconnect wait", write_side_disconnect_enters_reconnect_wait);
    run("community updater IO failure handover continues", community_updater_io_failure_handover_continues_after_verified_reconnect);
    run("transport retries delayed final identity", transport_retries_final_identity_until_delayed_application_is_ready);
    run("persistent write IO failure remains terminal", persistent_write_io_failure_remains_terminal);
    run("JamesOS to Shrub kick precedes reference wait", jamesos_to_shrub_kick_is_sent_before_reference_wait);
    run("unrelated MIDI and UI polling preserve transfer deadline", unrelated_midi_and_ui_polling_do_not_extend_transfer_deadline);
    printf("%d passed, %d failed\n", passed, failed); return failed ? 1 : 0;
}