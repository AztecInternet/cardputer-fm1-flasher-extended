#include "battery_monitor.h"

#ifdef ARDUINO
#include <M5Cardputer.h>
#endif

namespace battery_monitor {
namespace {

battery_policy::Reading cached;
bool initialized = false;
uint32_t last_refresh_ms = 0;

bool same_reading(const battery_policy::Reading &a, const battery_policy::Reading &b) {
    return a.known == b.known && (!a.known || a.percent == b.percent) &&
           a.charging_known == b.charging_known &&
           (!a.charging_known || a.charging == b.charging);
}

}  // namespace

bool refresh(uint32_t now_ms, bool force) {
    if (!force && initialized && now_ms - last_refresh_ms < REFRESH_INTERVAL_MS) return false;
    last_refresh_ms = now_ms;

    battery_policy::Reading next;
#ifdef ARDUINO
    const int percent = M5Cardputer.Power.getBatteryLevel();
    const m5::charge_state_t charge_state = M5Cardputer.Power.getChargeState();
    const bool charge_known = m5::charge_states_known.contains(charge_state);
    next = battery_policy::from_percentage(
        percent, charge_known, m5::charge_states_any_charging.contains(charge_state));
#endif

    const bool changed = !initialized || !same_reading(cached, next);
    cached = next;
    initialized = true;
    return changed;
}

const battery_policy::Reading &current() { return cached; }

bool active_write_warning(uint32_t now_ms) {
    refresh(now_ms);
    const battery_policy::Level state = battery_policy::level(cached);
    return state == battery_policy::LEVEL_LOW || state == battery_policy::LEVEL_CRITICAL;
}

}  // namespace battery_monitor