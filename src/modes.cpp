#include "modes.h"

#include <Arduino.h>
#include <esp_attr.h>
#include <esp_system.h>

namespace modes {

static constexpr uint32_t MAGIC = 0x46314D44;  // "F1MD"
RTC_NOINIT_ATTR static uint32_t rtc_magic, rtc_mode;
RTC_NOINIT_ATTR static char rtc_retry_path[RETRY_PATH_CAPACITY];

void restart_into(Mode m, const char *retry_path) {
    BootRequest request;
    request.mode = m;
    set_retry_path(request, retry_path);
    rtc_magic = 0;
    rtc_mode = m;
    memcpy(rtc_retry_path, request.retry_path, sizeof rtc_retry_path);
    rtc_magic = MAGIC;
    ESP.restart();
    for (;;) {
    }
}

BootRequest at_boot() {
    const BootRequest request = decode_boot_request(
        esp_reset_reason() == ESP_RST_SW, rtc_magic == MAGIC, rtc_mode, rtc_retry_path);
    rtc_magic = 0;
    rtc_retry_path[0] = 0;
    return request;
}

}  // namespace modes
