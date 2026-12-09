#include "operation_log_support.h"

#include <Arduino.h>
#include <stdio.h>

#include "battery_monitor.h"
#include "installation_log_sd.h"

#ifndef APP_VERSION
#define APP_VERSION "not available"
#endif

namespace operation_log_support {
namespace {

void identify(const jl::Info *info, char *out, size_t capacity) {
    if (!out || !capacity) return;
    if (!info) {
        snprintf(out, capacity, "not available");
        return;
    }
    if (info->has_unique_id) {
        snprintf(out, capacity, "%s; key %04X; flash %06lX; ID %02X%02X%02X%02X%02X%02X%02X%02X",
                 engine::unit.name, info->chip_key, static_cast<unsigned long>(info->flash_id),
                 info->unique_id[0], info->unique_id[1], info->unique_id[2], info->unique_id[3],
                 info->unique_id[4], info->unique_id[5], info->unique_id[6], info->unique_id[7]);
    } else {
        snprintf(out, capacity, "%s; key %04X; flash %06lX; USB %s %s",
                 engine::unit.name, info->chip_key, static_cast<unsigned long>(info->flash_id),
                 info->vendor, info->product);
    }
}

}  // namespace

bool begin(installation_log::Recorder *recorder, const char *operation_type,
           const jl::Info *info, const char *input_filename) {
    if (!recorder) return false;
    installation_log::deactivate(recorder);
    const uint32_t started_ms = millis();
    battery_monitor::refresh(started_ms, true);
    const battery_policy::Reading &reading = battery_monitor::current();
    char identification[160];
    identify(info, identification, sizeof identification);
    installation_log::Metadata metadata;
    metadata.application_version = APP_VERSION;
    metadata.operation_type = operation_type;
    metadata.source = installation_log::SOURCE_SD_CARD;
    metadata.firmware_filename = input_filename;
    metadata.device_identification = identification;
    metadata.battery = {reading.known, reading.percent, reading.charging_known, reading.charging};
    const bool opened = installation_log_sd::begin_attempt(recorder, started_ms, metadata);
    if (opened) installation_log::activate(recorder);
    return opened;
}

void device(installation_log::Recorder *recorder, const jl::Info &info) {
    if (!recorder || !recorder->active()) return;
    char identification[160];
    identify(&info, identification, sizeof identification);
    recorder->line(millis(), "Device identification", identification);
}

void finish(installation_log::Recorder *recorder, const char *outcome) {
    if (recorder && recorder->active()) recorder->finish(millis(), outcome);
}

}  // namespace operation_log_support