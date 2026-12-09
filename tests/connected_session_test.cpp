#include "connected_session.h"

#include <initializer_list>
#include <stdio.h>

namespace {

int passed;
int failed;

#define CHECK(condition)                                                                                 \
    do {                                                                                                 \
        if (!(condition)) {                                                                              \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                       \
            return false;                                                                                \
        }                                                                                                \
    } while (0)

bool key_and_midi_share_lifecycle() {
    for (connected_session::Method method : {connected_session::METHOD_USB_KEY,
                                             connected_session::METHOD_USB_MIDI}) {
        connected_session::State state;
        connected_session::begin(&state, method);
        CHECK(state.method == method);
        CHECK(state.phase == connected_session::PHASE_PREPARING);
        CHECK(state.restart_required);
        CHECK(connected_session::preparation_finished(&state, true));
        CHECK(state.phase == connected_session::PHASE_CONNECTING);
        CHECK(connected_session::connection_finished(&state, engine::MODEL_FM1));
        CHECK(connected_session::connected(state));
        CHECK(connected_session::fm1_operations_allowed(state));
        connected_session::finish(&state, connected_session::END_USER_EXIT);
        CHECK(state.phase == connected_session::PHASE_FINISHED);
        CHECK(state.end_reason == connected_session::END_USER_EXIT);
    }
    return true;
}

bool cancellation_and_failure_require_cleanup() {
    connected_session::State cancelled;
    connected_session::begin(&cancelled, connected_session::METHOD_USB_KEY);
    CHECK(!connected_session::preparation_finished(&cancelled, false));
    CHECK(cancelled.phase == connected_session::PHASE_FINISHED);
    CHECK(cancelled.end_reason == connected_session::END_CANCELLED);
    CHECK(cancelled.restart_required);

    connected_session::State failed;
    connected_session::begin(&failed, connected_session::METHOD_USB_MIDI);
    CHECK(connected_session::preparation_finished(&failed, true));
    connected_session::finish(&failed, connected_session::END_CONNECTION_FAILED);
    CHECK(failed.phase == connected_session::PHASE_FINISHED);
    CHECK(failed.end_reason == connected_session::END_CONNECTION_FAILED);
    CHECK(failed.restart_required);
    return true;
}

bool unidentified_rejected_and_unsupported_restricted() {
    connected_session::State unknown;
    connected_session::begin(&unknown, connected_session::METHOD_USB_KEY);
    CHECK(connected_session::preparation_finished(&unknown, true));
    CHECK(!connected_session::connection_finished(&unknown, engine::MODEL_UNKNOWN));
    CHECK(unknown.end_reason == connected_session::END_UNIDENTIFIED_DEVICE);
    CHECK(!connected_session::connected(unknown));
    CHECK(!connected_session::fm1_operations_allowed(unknown));

    connected_session::State smk37;
    connected_session::begin(&smk37, connected_session::METHOD_USB_MIDI);
    CHECK(connected_session::preparation_finished(&smk37, true));
    CHECK(connected_session::connection_finished(&smk37, engine::MODEL_SMK37));
    CHECK(connected_session::connected(smk37));
    CHECK(!connected_session::fm1_operations_allowed(smk37));
    CHECK(!connected_device_ui::available(connected_device_ui::OPERATION_BACKUP,
                                          connected_session::fm1_operations_allowed(smk37)));
    CHECK(!connected_device_ui::available(connected_device_ui::OPERATION_RESCUE,
                                          connected_session::fm1_operations_allowed(smk37)));
    CHECK(connected_device_ui::available(connected_device_ui::OPERATION_INFORMATION, false));
    CHECK(connected_device_ui::available(connected_device_ui::OPERATION_RESTART, false));
    return true;
}

bool restart_disconnect_and_normal_exit_are_terminal() {
    for (connected_session::EndReason reason : {connected_session::END_RESTART_SENT,
                                                connected_session::END_DISCONNECTED,
                                                connected_session::END_USER_EXIT}) {
        connected_session::State state;
        connected_session::begin(&state, connected_session::METHOD_USB_KEY);
        CHECK(connected_session::preparation_finished(&state, true));
        CHECK(connected_session::connection_finished(&state, engine::MODEL_FM1));
        connected_session::finish(&state, reason);
        CHECK(state.phase == connected_session::PHASE_FINISHED);
        CHECK(state.end_reason == reason);
        CHECK(state.restart_required);
    }
    return true;
}

bool cleanup_prevents_stale_state_between_connections() {
    connected_session::State state;
    connected_session::begin(&state, connected_session::METHOD_USB_KEY);
    CHECK(connected_session::preparation_finished(&state, true));
    CHECK(connected_session::connection_finished(&state, engine::MODEL_FM1));
    CHECK(connected_device_ui::set_detail(
        &state.information_detail, connected_device_ui::OPERATION_INFORMATION,
        "Device Information", "VERIFIED", "First device"));
    CHECK(connected_device_ui::set_detail(
        &state.backup_detail, connected_device_ui::OPERATION_BACKUP,
        "Flash Backup", "COMPLETE", "First backup"));
    connected_session::finish(&state, connected_session::END_USER_EXIT);
    connected_session::cleanup(&state);
    CHECK(state.method == connected_session::METHOD_NONE);
    CHECK(state.phase == connected_session::PHASE_IDLE);
    CHECK(state.end_reason == connected_session::END_NONE);
    CHECK(!state.restart_required);
    CHECK(!state.information_detail.valid);
    CHECK(!state.backup_detail.valid);

    connected_session::begin(&state, connected_session::METHOD_USB_MIDI);
    CHECK(state.method == connected_session::METHOD_USB_MIDI);
    CHECK(!state.information_detail.valid);
    CHECK(!state.backup_detail.valid);
    CHECK(state.model == engine::MODEL_UNKNOWN);
    return true;
}

void run(const char *name, bool (*test)()) {
    if (test()) {
        ++passed;
        printf("PASS %s\n", name);
    } else {
        ++failed;
        printf("FAIL %s\n", name);
    }
}

}  // namespace

int main() {
    run("key and MIDI share lifecycle", key_and_midi_share_lifecycle);
    run("cancellation and failure require cleanup", cancellation_and_failure_require_cleanup);
    run("unidentified rejected and unsupported restricted",
        unidentified_rejected_and_unsupported_restricted);
    run("restart disconnect and normal exit terminal",
        restart_disconnect_and_normal_exit_are_terminal);
    run("cleanup prevents stale state", cleanup_prevents_stale_state_between_connections);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}