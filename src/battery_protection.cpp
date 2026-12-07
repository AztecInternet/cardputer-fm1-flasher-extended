#include "battery_protection.h"

#include <stdio.h>

#include "battery_monitor.h"
#include "battery_policy.h"
#include "ui.h"

namespace battery_protection {
namespace {

const char *operation_name(Operation operation) {
    return operation == OPERATION_DESTRUCTIVE_RECOVERY ? "recovery" : "installation";
}

void wait_for_back() {
    ui::wait_released();
    while (!ui::read_key()) delay(20);
    ui::wait_released();
}

}  // namespace

bool allow_start(Operation operation) {
    battery_monitor::refresh(millis(), true);
    const battery_policy::Reading reading = battery_monitor::current();
    const battery_policy::StartDecision decision = battery_policy::start_decision(reading);
    if (decision == battery_policy::START_ALLOWED) return true;

    char body[128];
    if (decision == battery_policy::START_BLOCKED) {
        snprintf(body, sizeof body,
                 "Cardputer battery is %u%%. Charge above %u%% before starting %s.",
                 static_cast<unsigned>(reading.percent),
                 static_cast<unsigned>(battery_policy::DEFAULT_THRESHOLDS.block_max_percent),
                 operation_name(operation));
        ui::page("warning", ui::RED, "Battery Too Low", body, nullptr,
                 "Connect power or recharge", nullptr, {"BACK", nullptr, nullptr});
        wait_for_back();
        return false;
    }

    if (reading.known) {
        snprintf(body, sizeof body,
                 "Cardputer battery is %u%%. Connect power, or acknowledge to start %s.",
                 static_cast<unsigned>(reading.percent), operation_name(operation));
    } else {
        snprintf(body, sizeof body,
                 "Cardputer battery level is unavailable. Connect power, or acknowledge to start %s.",
                 operation_name(operation));
    }
    ui::page("warning", ui::YELLOW, reading.known ? "Low Battery" : "Battery Unknown",
             body, "ENTER", "continue", "esc",
             {"BACK", nullptr, "CONTINUE"});
    ui::wait_released();
    for (;;) {
        const int key = ui::read_key();
        if (key == '\n' || key == '6') {
            ui::wait_released();
            return battery_policy::start_decision(reading, true) == battery_policy::START_ALLOWED;
        }
        if (key == 27 || key == '4') {
            ui::wait_released();
            return false;
        }
        delay(20);
    }
}

}  // namespace battery_protection