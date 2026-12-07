#include "battery_ui.h"

#include <stdio.h>

namespace battery_ui {

uint16_t fill_color(uint8_t percent) {
    if (percent >= GREEN_MIN_PERCENT) return COLOR_GREEN;
    if (percent >= YELLOW_MIN_PERCENT) return COLOR_YELLOW;
    return COLOR_RED;
}

uint8_t proportional_fill_width(uint8_t percent) {
    if (percent > 100) percent = 100;
    if (!percent) return 0;
    return static_cast<uint8_t>((percent * INTERIOR.width + 99) / 100);
}

Visual visual(const battery_policy::Reading &reading) {
    Visual result;
    result.known = reading.known;
    result.charging = reading.charging_known && reading.charging;
    if (!reading.known) return result;
    result.percent = reading.percent;
    result.fill_width = proportional_fill_width(reading.percent);
    result.fill_color = fill_color(reading.percent);
    return result;
}

bool format_percentage(const battery_policy::Reading &reading,
                       char *output, size_t output_size) {
    if (!output || !output_size) return false;
    const int written = reading.known
                            ? snprintf(output, output_size, "%u%%",
                                       static_cast<unsigned>(reading.percent))
                            : snprintf(output, output_size, "--%%");
    return written >= 0 && static_cast<size_t>(written) < output_size;
}

}  // namespace battery_ui