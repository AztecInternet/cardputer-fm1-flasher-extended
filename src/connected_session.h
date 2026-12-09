#pragma once

#include <stdint.h>

#include "connected_device_ui.h"
#include "engine_identity.h"

namespace connected_session {

enum Method : uint8_t {
    METHOD_NONE = 0,
    METHOD_USB_KEY,
    METHOD_USB_MIDI,
};

enum Phase : uint8_t {
    PHASE_IDLE = 0,
    PHASE_PREPARING,
    PHASE_CONNECTING,
    PHASE_CONNECTED,
    PHASE_FINISHED,
};

enum EndReason : uint8_t {
    END_NONE = 0,
    END_CANCELLED,
    END_CONNECTION_FAILED,
    END_UNIDENTIFIED_DEVICE,
    END_USER_EXIT,
    END_DISCONNECTED,
    END_RESTART_SENT,
};

struct State {
    Method method = METHOD_NONE;
    Phase phase = PHASE_IDLE;
    EndReason end_reason = END_NONE;
    engine::Model model = engine::MODEL_UNKNOWN;
    bool restart_required = false;
    connected_device_ui::DetailSnapshot information_detail;
    connected_device_ui::DetailSnapshot backup_detail;
};

void begin(State *state, Method method);
bool preparation_finished(State *state, bool ready);
bool connection_finished(State *state, engine::Model model);
void finish(State *state, EndReason reason);
void cleanup(State *state);
bool connected(const State &state);
bool fm1_operations_allowed(const State &state);

}  // namespace connected_session