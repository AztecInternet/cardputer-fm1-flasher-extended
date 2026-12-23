// FM-1 recovery for the M5Stack Cardputer ADV (ESP32-S3).
//
// Puts an M-VAVE FM-1's JieLi WL82 into its ROM download mode through
// the Cardputer's own USB-C port (usbkey.cpp), becomes the USB host
// (uboot_host.cpp), starts M-Flasher's loader (jl.cpp) and backs the unit up
// to the SD card (engine.cpp) or installs a rescue image (writer.cpp).
//
// Two ways through it: the guided mode (guided.cpp, the default: a picture,
// a few words and one key a step) and the advanced mode (advanced.cpp: the
// log on screen, each step under control, self-tests, hand-off to a PC).

#include <M5Cardputer.h>
#include <nvs_flash.h>
#include <stdio.h>

#include "advanced.h"
#include "development_build.h"
#include "diagnostic_log.h"
#include "guided.h"
#include "fm1_installation_ui.h"
#include "hub.h"
#include "modes.h"
#include "sdcard.h"
#include "ui.h"
#include "usbkey.h"

// Hub response bodies are streamed and TLS uses heap-backed buffers. Keep enough
// loop stack for the bounded UI/network call frames without permanently taking
// the contiguous internal RAM needed by the TLS handshake.
SET_LOOP_TASK_STACK_SIZE(32 * 1024);

void setup() {
    dbg_serial.begin();
    esp_err_t nvs_err = nvs_flash_init();
    if (nvs_err == ESP_ERR_NVS_NO_FREE_PAGES || nvs_err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        nvs_flash_init();
    }
    auto cfg = M5.config();
    M5Cardputer.begin(cfg, true);
    ui::init_keyboard();
    // Landscape. Newer M5GFX already rotates the ADV panel (rotation_offset 1),
    // so rotation 0 is landscape there; older versions need 1 (as in M5's examples).
    lcd.setRotation(0);
    if (lcd.width() < lcd.height()) lcd.setRotation(1);
    gpio_set_direction(GPIO_NUM_0, GPIO_MODE_INPUT);
    gpio_set_pull_mode(GPIO_NUM_0, GPIO_PULLUP_ONLY);
    usbkey::init();  // take the USB pins away from the USB PHY right away
    if (sd_mount()) {
        char boot[160];
        const int length = snprintf(boot, sizeof boot, "\n--- boot, synth rescue %s, development %s\n",
                                    APP_VERSION, development_build::IDENTIFIER);
        if (length > 0 && static_cast<size_t>(length) < sizeof boot)
            diagnostic_log::append_record(boot, static_cast<size_t>(length));
    }
}

void loop() {
    const modes::BootRequest boot = modes::at_boot();
    const modes::Mode m = boot.mode;
    if (m == modes::ADVANCED) advanced::run();
    if (m == modes::FIRMWARE_HUB) hub::run(true);
    if (m == modes::SD_FIRMWARE_RETRY) fm1_installation_ui::run_from_home(boot.retry_path);
    guided::run(m == modes::GUIDED_SWITCH_ON);
}
