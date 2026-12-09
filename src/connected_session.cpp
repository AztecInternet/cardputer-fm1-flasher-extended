#include "connected_session.h"

namespace connected_session {

void begin(State *state, Method method) {
    if (!state) return;
    *state = State{};
    if (method != METHOD_USB_KEY && method != METHOD_USB_MIDI) return;
    state->method = method;
    state->phase = PHASE_PREPARING;
    state->restart_required = true;
}

bool preparation_finished(State *state, bool ready) {
    if (!state || state->phase != PHASE_PREPARING) return false;
    if (!ready) {
        finish(state, END_CANCELLED);
        return false;
    }
    state->phase = PHASE_CONNECTING;
    return true;
}

bool connection_finished(State *state, engine::Model model) {
    if (!state || state->phase != PHASE_CONNECTING) return false;
    state->model = model;
    if (model == engine::MODEL_UNKNOWN) {
        finish(state, END_UNIDENTIFIED_DEVICE);
        return false;
    }
    state->phase = PHASE_CONNECTED;
    return true;
}

void finish(State *state, EndReason reason) {
    if (!state || state->phase == PHASE_IDLE) return;
    state->phase = PHASE_FINISHED;
    state->end_reason = reason;
}

void cleanup(State *state) {
    if (state) *state = State{};
}

bool connected(const State &state) { return state.phase == PHASE_CONNECTED; }

bool fm1_operations_allowed(const State &state) {
    return connected(state) && engine::fm1_operation_allowed(state.model);
}

}  // namespace connected_session