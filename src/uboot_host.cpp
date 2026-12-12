// USB host + Bulk-Only Transport, after M-Flasher's src/usb.rs (MIT).
#include "uboot_host.h"
#include "uboot_host_legacy_ota.h"

#include <atomic>
#include <initializer_list>
#include <string.h>
#include <stdio.h>

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <usb/usb_host.h>
#include <esp_log.h>
#include <soc/gpio_reg.h>
#include <soc/rtc_cntl_reg.h>
#include <soc/usb_serial_jtag_reg.h>
#include <soc/usb_wrap_reg.h>

namespace host {

static constexpr uint32_t CBW_SIGNATURE = 0x43425355;  // "USBC"
static constexpr uint32_t CSW_SIGNATURE = 0x53425355;  // "USBS"
static constexpr uint32_t TIMEOUT_MS = 5000;           // M-Flasher: 10 s; a 64 KiB erase takes well under 1 s
static constexpr size_t OUT_SIZE = 4096;               // CBW or up to 4 KiB of data
static constexpr size_t IN_SIZE = 16384;               // the loader's largest read
static constexpr uint32_t MIDI_REPLY_MS = 750;          // WebUpdate.js open(): two 750 ms attempts
static constexpr uint32_t MIDI_CAPABILITY_REPLY_MS = 1500;  // WebUpdate.js Link.query() default
static constexpr size_t MIDI_SYSEX_MAX = 64;            // command 0x31 response is exactly 64 bytes

static usb_host_client_handle_t client;
static usb_device_handle_t dev;
static std::atomic<int> new_addr{-1};
static std::atomic<bool> gone{false};
static std::atomic<uint32_t> enumeration_generation{0};
static uint8_t ep_in, ep_out, iface;
static uint16_t mps_in = 64;
static usb_transfer_t *x_out, *x_in, *x_ctl;
static SemaphoreHandle_t done;
static uint32_t tag;
static uint8_t dev_addr;
static Log trace;  // the app's log, for every transfer that is not plainly OK

// ---------------------------------------------------------------- diagnostics

// ESP-IDF's log lines (errors only in this build) kept for the app's log:
// they may come from any task, the SD card is written from the main one.
static portMUX_TYPE idf_mux = portMUX_INITIALIZER_UNLOCKED;
static char idf_buf[8192];
static size_t idf_len;

static int idf_vprintf(const char *fmt, va_list ap) {
    char line[160];
    int n = vsnprintf(line, sizeof line, fmt, ap);
    if (n <= 0) return n;
    size_t k = (size_t)n < sizeof line ? n : sizeof line - 1;
    portENTER_CRITICAL_SAFE(&idf_mux);
    if (idf_len + k < sizeof idf_buf) {
        memcpy(idf_buf + idf_len, line, k);
        idf_len += k;
    }
    portEXIT_CRITICAL_SAFE(&idf_mux);
    return n;
}

static void drain_idf_log(Log log) {
    static char copy[sizeof idf_buf + 1];
    portENTER_CRITICAL(&idf_mux);
    size_t n = idf_len;
    memcpy(copy, idf_buf, n);
    idf_len = 0;
    portEXIT_CRITICAL(&idf_mux);
    copy[n] = 0;
    for (char *line = strtok(copy, "\r\n"); line; line = strtok(nullptr, "\r\n")) log("IDF: %s", line);
}

static constexpr uint32_t OTG_GINTSTS = 0x60080014;
static constexpr uint32_t OTG_HPRT = 0x60080440;

// The root port as the OTG controller sees it, and the pads as the GPIOs see them.
static void port_state(char *out, size_t n) {
    uint32_t h = REG_READ(OTG_HPRT), in = REG_READ(GPIO_IN_REG);
    snprintf(out, n, "port conn%lu ena%lu pwr%lu line D+%lu D-%lu spd%lu | pads D+%d D-%d",
             (unsigned long)(h & 1), (unsigned long)((h >> 2) & 1), (unsigned long)((h >> 12) & 1),
             (unsigned long)((h >> 10) & 1), (unsigned long)((h >> 11) & 1), (unsigned long)((h >> 17) & 3),
             (in >> 20) & 1, (in >> 19) & 1);
}

// Host channels in use: characteristics (odd-frame bit masked), transfer size
// and pending interrupts. Changes show whether a transfer moves at all.
static void channel_state(char *out, size_t n) {
    size_t k = 0;
    out[0] = 0;
    for (int ch = 0; ch < 8 && k < n; ch++) {
        uint32_t base = 0x60080500 + ch * 0x20;
        uint32_t c = REG_READ(base);
        if (!(c & 0x80000000)) continue;  // ChEna
        k += snprintf(out + k, n - k, "ch%d %08lX %08lX %03lX ", ch, (unsigned long)(c & ~(1ul << 29)),
                      (unsigned long)REG_READ(base + 0x10), (unsigned long)(REG_READ(base + 0x08) & 0x7FF));
    }
    if (!out[0]) snprintf(out, n, "no channel active");
}

static void log_phy(Log log) {
    log("PHY: rtc usb_conf %08lX wrap %08lX usj %08lX gintsts %08lX", (unsigned long)REG_READ(RTC_CNTL_USB_CONF_REG),
        (unsigned long)REG_READ(USB_WRAP_OTG_CONF_REG), (unsigned long)REG_READ(USB_SERIAL_JTAG_CONF0_REG),
        (unsigned long)REG_READ(OTG_GINTSTS));
}

static void lib_task(void *) {
    for (;;) {
        uint32_t flags;
        usb_host_lib_handle_events(portMAX_DELAY, &flags);
    }
}

static uint32_t advance_enumeration_generation() {
    uint32_t current = enumeration_generation.load(std::memory_order_relaxed);
    for (;;) {
        uint32_t next = current + 1;
        if (!next) next = 1;
        if (enumeration_generation.compare_exchange_weak(
                current, next, std::memory_order_release,
                std::memory_order_relaxed)) return next;
    }
}

static void client_cb(const usb_host_client_event_msg_t *m, void *) {
    if (m->event == USB_HOST_CLIENT_EVENT_NEW_DEV) {
        advance_enumeration_generation();
        gone.store(false, std::memory_order_release);
        // Publish the address last. An acquire load that observes it also sees
        // the generation assigned to this enumeration.
        new_addr.store(m->new_dev.address, std::memory_order_release);
    } else if (m->event == USB_HOST_CLIENT_EVENT_DEV_GONE) {
        gone.store(true, std::memory_order_release);
        new_addr.store(-1, std::memory_order_release);
        advance_enumeration_generation();
    }
}

static void client_task(void *) {
    for (;;) usb_host_client_handle_events(client, portMAX_DELAY);
}

static void xfer_cb(usb_transfer_t *) { xSemaphoreGive(done); }

// Arduino's ESP-IDF has CONFIG_USB_HOST_ENABLE_ENUM_FILTER_CALLBACK set, and
// with that option ESP-IDF cancels every device unless a filter accepts it.
static bool enum_filter(const usb_device_desc_t *, uint8_t *bConfigurationValue) {
    *bConfigurationValue = 1;
    return true;
}

static bool host_started;
static bool root_port_powered;

bool start() {
    if (host_started) {
        if (!root_port_powered) {
            if (usb_host_lib_set_root_port_power(true) != ESP_OK) return false;
            root_port_powered = true;
        }
        return true;
    }
    esp_log_set_vprintf(idf_vprintf);
    // ESP-IDF's errors, plus the USB host's own steps where the build has them
    esp_log_level_set("*", ESP_LOG_ERROR);
    for (const char *tag : {"ENUM", "HUB", "USBH", "USB HOST", "HCD DWC", "EXT_PORT", "EXT_HUB"})
        esp_log_level_set(tag, ESP_LOG_DEBUG);
    ESP_LOGE("fm1", "log capture works");    // shows that ESP-IDF's errors reach our log
    usb_host_config_t cfg = {};
    cfg.intr_flags = ESP_INTR_FLAG_LEVEL1;
    cfg.enum_filter_cb = enum_filter;
    if (usb_host_install(&cfg) != ESP_OK) return false;
    xTaskCreatePinnedToCore(lib_task, "usb_lib", 4096, nullptr, 6, nullptr, 0);

    usb_host_client_config_t cc = {};
    cc.is_synchronous = false;
    cc.max_num_event_msg = 5;
    cc.async.client_event_callback = client_cb;
    cc.async.callback_arg = nullptr;
    if (usb_host_client_register(&cc, &client) != ESP_OK) return false;
    xTaskCreatePinnedToCore(client_task, "usb_client", 4096, nullptr, 5, nullptr, 0);

    done = xSemaphoreCreateBinary();
    bool ok = usb_host_transfer_alloc(OUT_SIZE, 0, &x_out) == ESP_OK &&
              usb_host_transfer_alloc(IN_SIZE, 0, &x_in) == ESP_OK &&
              usb_host_transfer_alloc(64, 0, &x_ctl) == ESP_OK;
    if (ok) {
        host_started = true;
        root_port_powered = true;
    }
    return ok;
}

void suspend() {
    if (!host_started || !root_port_powered || dev) return;
    if (usb_host_lib_set_root_port_power(false) == ESP_OK) {
        root_port_powered = false;
        new_addr.store(-1, std::memory_order_release);
        gone.store(false, std::memory_order_release);
    }
}

bool connected() { return dev && !gone.load(std::memory_order_acquire); }

// Walks the active configuration for the first interface with a bulk IN and
// a bulk OUT endpoint.
static bool find_bulk(const usb_config_desc_t *cd) {
    const uint8_t *p = (const uint8_t *)cd;
    int total = cd->wTotalLength, cur = -1, found_if = -1;
    uint8_t in = 0, out = 0;
    uint16_t mps = 64;
    for (int i = 0; i + 1 < total && p[i] >= 2; i += p[i]) {
        if (p[i + 1] == 0x04) {  // interface
            if (found_if < 0) in = out = 0;
            cur = p[i + 2];
        } else if (p[i + 1] == 0x05 && found_if < 0 && (p[i + 3] & 3) == 2) {  // bulk endpoint
            if (p[i + 2] & 0x80) {
                in = p[i + 2];
                mps = p[i + 4] | (p[i + 5] << 8);
            } else {
                out = p[i + 2];
            }
            if (in && out) found_if = cur;
        }
    }
    if (found_if < 0) return false;
    iface = found_if;
    ep_in = in;
    ep_out = out;
    mps_in = mps ? mps : 64;
    return true;
}

struct MidiEndpoints {
    uint8_t iface;
    uint8_t in;
    uint8_t out;
    uint16_t mps_in;
};

// Finds the first USB-MIDI Streaming interface (class 0x01, subclass 0x03).
// OUT is required by both the existing soft key and identity query; IN is
// retained for the read-only identity response when the interface provides it.
static bool find_midi(const usb_config_desc_t *cd, MidiEndpoints *midi) {
    if (!cd || !midi) return false;
    official_legacy_ota_transport::MidiInterface found;
    if (!official_legacy_ota_transport::discover_midi_interface(
            reinterpret_cast<const uint8_t *>(cd), cd->wTotalLength, &found)) return false;
    midi->iface = found.interface_number;
    midi->in = found.in_endpoint;
    midi->out = found.out_endpoint;
    midi->mps_in = found.in_max_packet_size;
    return true;
}

bool wait_device(uint32_t timeout_ms, uint16_t *vid, uint16_t *pid, Log log, char *err, size_t errlen) {
    TickType_t t0 = xTaskGetTickCount();
    char last[96] = "", now[96], last_ch[160] = "", now_ch[160];
    int ch_logged = 0;
    TickType_t last_fn = t0;
    log_phy(log);
    while (new_addr.load(std::memory_order_acquire) < 0) {
        unsigned long ms = (xTaskGetTickCount() - t0) * portTICK_PERIOD_MS;
        port_state(now, sizeof now);
        if (strcmp(now, last) != 0) {
            log("%5lu ms %s", ms, now);
            strcpy(last, now);
        }
        channel_state(now_ch, sizeof now_ch);
        if (strcmp(now_ch, last_ch) != 0 && ch_logged < 40) {
            log("%5lu ms %s", ms, now_ch);
            strcpy(last_ch, now_ch);
            ch_logged++;
        }
        if (xTaskGetTickCount() - last_fn > pdMS_TO_TICKS(2000)) {
            last_fn = xTaskGetTickCount();
            log("%5lu ms frame %04lX gintsts %08lX haint %02lX", ms, (unsigned long)(REG_READ(0x60080408) & 0xFFFF),
                (unsigned long)REG_READ(OTG_GINTSTS), (unsigned long)REG_READ(0x60080414));
        }
        drain_idf_log(log);
        if (xTaskGetTickCount() - t0 > pdMS_TO_TICKS(timeout_ms)) {
            log_phy(log);
            snprintf(err, errlen, "no USB device in %lu ms", (unsigned long)timeout_ms);
            return false;
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
    drain_idf_log(log);
    trace = log;
    const int address = new_addr.load(std::memory_order_acquire);
    if (address < 0 || usb_host_device_open(client, (uint8_t)address, &dev) != ESP_OK) {
        snprintf(err, errlen, "could not open the USB device");
        return false;
    }
    usb_device_info_t di;
    if (usb_host_device_info(dev, &di) == ESP_OK) dev_addr = di.dev_addr;
    const usb_device_desc_t *dd;
    usb_host_get_device_descriptor(dev, &dd);
    *vid = dd->idVendor;
    *pid = dd->idProduct;
    const usb_config_desc_t *cd;
    if (usb_host_get_active_config_descriptor(dev, &cd) != ESP_OK || !find_bulk(cd)) {
        snprintf(err, errlen, "%04X:%04X has no bulk interface", *vid, *pid);
        return false;
    }
    if (usb_host_interface_claim(client, dev, iface, 0) != ESP_OK) {
        snprintf(err, errlen, "could not claim interface %u", iface);
        return false;
    }
    return true;
}

static size_t read_only_query(uint8_t command, uint8_t *out, size_t capacity);
static bool receive_identity(const MidiEndpoints &midi, char *identity, size_t identity_len,
                             bool *malformed, char *err, size_t errlen);
static bool receive_capability(const MidiEndpoints &midi, MidiCapabilityDiagnostic *diagnostic,
                               bool *refused, char *err, size_t errlen);
static bool receive_bootloader_info(const MidiEndpoints &midi,
                                    ota_capability::BootloaderInfo *info,
                                    bool *transport_failed, char *err, size_t errlen);

// Runs one transfer and waits for it. A transfer that times out is halted,
// flushed (its callback then runs as canceled) and cleared.
static usb_transfer_status_t run_for(usb_transfer_t *t, uint8_t ep, int n, uint32_t timeout_ms) {
    t->device_handle = dev;
    t->bEndpointAddress = ep;
    t->num_bytes = n;
    t->callback = xfer_cb;
    t->context = nullptr;
    xSemaphoreTake(done, 0);
    if (usb_host_transfer_submit(t) != ESP_OK) return USB_TRANSFER_STATUS_ERROR;
    if (xSemaphoreTake(done, pdMS_TO_TICKS(timeout_ms)) != pdTRUE) {
        usb_host_endpoint_halt(dev, ep);
        usb_host_endpoint_flush(dev, ep);
        xSemaphoreTake(done, pdMS_TO_TICKS(1000));
        usb_host_endpoint_clear(dev, ep);
        return USB_TRANSFER_STATUS_TIMED_OUT;
    }
    return t->status;
}

static usb_transfer_status_t run(usb_transfer_t *t, uint8_t ep, int n) {
    return run_for(t, ep, n, TIMEOUT_MS);
}

static bool control(uint8_t type, uint8_t req, uint16_t value, uint16_t index) {
    usb_setup_packet_t *s = (usb_setup_packet_t *)x_ctl->data_buffer;
    s->bmRequestType = type;
    s->bRequest = req;
    s->wValue = value;
    s->wIndex = index;
    s->wLength = 0;
    x_ctl->device_handle = dev;
    x_ctl->bEndpointAddress = 0;
    x_ctl->num_bytes = sizeof(usb_setup_packet_t);
    x_ctl->callback = xfer_cb;
    xSemaphoreTake(done, 0);
    if (usb_host_transfer_submit_control(client, x_ctl) != ESP_OK) return false;
    if (xSemaphoreTake(done, pdMS_TO_TICKS(2000)) != pdTRUE) return false;
    return x_ctl->status == USB_TRANSFER_STATUS_COMPLETED;
}

// The data toggle of the host channel that serves ep, back to DATA0. A
// CLEAR_FEATURE(ENDPOINT_HALT) resets the device's toggle; ESP-IDF's
// usb_host_endpoint_clear() does not reset the host's (hcd_dwc.c
// _pipe_cmd_clear), which keeps it in HCTSIZ.PID (bits 29-30) between
// transfers. Out of step, each side drops the other's packets as repeats.
static void reset_toggle(uint8_t ep) {
    for (int ch = 0; ch < 8; ch++) {
        uint32_t base = 0x60080500 + ch * 0x20, c = REG_READ(base);
        bool match = ((c >> 11) & 0xF) == (ep & 0xF) && ((c >> 15) & 1) == (ep >> 7) &&
                     ((c >> 22) & 0x7F) == dev_addr && ((c >> 18) & 3) == 2;  // bulk
        if (match && !(c & 0x80000000)) REG_CLR_BIT(base + 0x10, 3u << 29);
    }
}

// CLEAR_FEATURE(ENDPOINT_HALT) on the device, then the host side of the pipe,
// its data toggle included.
static void clear_halt(uint8_t ep) {
    bool ok = control(0x02, 0x01, 0, ep);
    usb_host_endpoint_halt(dev, ep);
    usb_host_endpoint_flush(dev, ep);
    usb_host_endpoint_clear(dev, ep);
    reset_toggle(ep);
    if (trace) trace("USB: cleared halt on EP %02X%s", ep, ok ? "" : " (CLEAR_FEATURE failed)");
}

// Bulk-Only Mass Storage Reset, then both pipes cleared (BOT 5.3.4).
static void reset_recovery() {
    bool ok = control(0x21, 0xFF, 0, iface);
    if (trace) trace("USB: mass storage reset%s", ok ? "" : " failed");
    clear_halt(ep_in);
    clear_halt(ep_out);
}

static bool is_csw(const uint8_t *b, uint32_t *t) {
    uint32_t sig;
    memcpy(&sig, b, 4);
    if (sig != CSW_SIGNATURE) return false;
    memcpy(t, b + 4, 4);
    return true;
}

static Result transfer(const uint8_t *cdb, uint8_t cdb_len, uint8_t *buf, uint32_t len, bool in,
                       uint32_t *moved, char *err, size_t errlen) {
    *moved = 0;
    if (!connected()) {
        snprintf(err, errlen, "the unit is not connected");
        return FAILED;
    }
    tag++;
    uint8_t *c = x_out->data_buffer;
    memset(c, 0, 31);
    memcpy(c, &CBW_SIGNATURE, 4);
    memcpy(c + 4, &tag, 4);
    memcpy(c + 8, &len, 4);
    c[12] = in ? 0x80 : 0x00;
    c[13] = 0;  // LUN
    c[14] = cdb_len;
    memcpy(c + 15, cdb, cdb_len);
    if (run(x_out, ep_out, 31) != USB_TRANSFER_STATUS_COMPLETED) {
        snprintf(err, errlen, "cmd %02X%02X: sending it", cdb[0], cdb[1]);
        return FAILED;
    }

    uint8_t csw[13];
    bool early = false;
    if (len) {
        if (in) {
            int want = (len + mps_in - 1) / mps_in * mps_in;
            for (int skipped = 0;;) {
                usb_transfer_status_t st = run(x_in, ep_in, want);
                if (st == USB_TRANSFER_STATUS_STALL) {
                    if (trace) trace("USB: cmd %02X%02X data IN stalled", cdb[0], cdb[1]);
                    clear_halt(ep_in);  // stalled data phase: the status follows
                    break;
                }
                if (st != USB_TRANSFER_STATUS_COMPLETED) {
                    snprintf(err, errlen, "cmd %02X%02X: reading data (%d)", cdb[0], cdb[1], (int)st);
                    return FAILED;
                }
                uint32_t n = x_in->actual_num_bytes, t;
                // 13 bytes in place of more asked for may be a status block
                if (n == 13 && len > 13 && is_csw(x_in->data_buffer, &t)) {
                    if (t == tag) {
                        memcpy(csw, x_in->data_buffer, 13);
                        early = true;
                        break;
                    }
                    if (skipped++ < 2) continue;  // an earlier command's status, left over
                }
                *moved = n < len ? n : len;
                memcpy(buf, x_in->data_buffer, *moved);
                break;
            }
        } else {
            memcpy(x_out->data_buffer, buf, len);
            usb_transfer_status_t st = run(x_out, ep_out, len);
            if (st == USB_TRANSFER_STATUS_STALL) {
                if (trace) trace("USB: cmd %02X%02X data OUT stalled", cdb[0], cdb[1]);
                clear_halt(ep_out);
            } else if (st != USB_TRANSFER_STATUS_COMPLETED) {
                snprintf(err, errlen, "cmd %02X%02X: sending data (%d)", cdb[0], cdb[1], (int)st);
                return FAILED;
            } else {
                *moved = len;
            }
        }
    }
    if (!early) {
        usb_transfer_status_t st = run(x_in, ep_in, mps_in);
        if (st == USB_TRANSFER_STATUS_STALL) {
            if (trace) trace("USB: cmd %02X%02X status stalled", cdb[0], cdb[1]);
            clear_halt(ep_in);
            st = run(x_in, ep_in, mps_in);
        }
        if (st != USB_TRANSFER_STATUS_COMPLETED || x_in->actual_num_bytes != 13) {
            snprintf(err, errlen, "cmd %02X%02X: reading status (%d)", cdb[0], cdb[1], (int)st);
            return FAILED;
        }
        memcpy(csw, x_in->data_buffer, 13);
    }
    uint32_t t;
    if (!is_csw(csw, &t) || t != tag) {
        snprintf(err, errlen, "cmd %02X%02X: invalid status block", cdb[0], cdb[1]);
        return FAILED;
    }
    if (csw[12] == 0) return OK;
    if (csw[12] == 1) {
        snprintf(err, errlen, "cmd %02X%02X refused (status 1)", cdb[0], cdb[1]);
        return REFUSED;
    }
    snprintf(err, errlen, "cmd %02X%02X: phase error (status %u)", cdb[0], cdb[1], csw[12]);
    return FAILED;
}

Result execute(const uint8_t *cdb, uint8_t cdb_len, uint8_t *buf, uint32_t len, bool in,
               uint32_t *moved, char *err, size_t errlen) {
    Result r = transfer(cdb, cdb_len, buf, len, in, moved, err, errlen);
    if (r != OK && trace) trace("USB: %s: %s", r == REFUSED ? "refused" : "FAILED", err);
    // a refused command leaves the transport in order; a failed one is reset
    if (r == FAILED && connected()) reset_recovery();
    return r;
}

bool wait_or_softkey(uint32_t timeout_ms, uint16_t *vid, uint16_t *pid,
                     MidiIdentityEvidence *evidence, Log log, char *err, size_t errlen) {
    if (evidence) *evidence = MidiIdentityEvidence{};
    TickType_t t0 = xTaskGetTickCount();
    log_phy(log);
    while (new_addr.load(std::memory_order_acquire) < 0) {
        drain_idf_log(log);
        if (xTaskGetTickCount() - t0 > pdMS_TO_TICKS(timeout_ms)) {
            snprintf(err, errlen, "no USB device in %lu ms", (unsigned long)timeout_ms);
            return false;
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
    drain_idf_log(log);
    trace = log;
    const int address = new_addr.load(std::memory_order_acquire);
    if (address < 0 || usb_host_device_open(client, (uint8_t)address, &dev) != ESP_OK) {
        snprintf(err, errlen, "could not open the USB device");
        return false;
    }
    const usb_device_desc_t *dd;
    usb_host_get_device_descriptor(dev, &dd);
    *vid = dd->idVendor;
    *pid = dd->idProduct;
    const usb_config_desc_t *cd;
    if (usb_host_get_active_config_descriptor(dev, &cd) != ESP_OK) {
        snprintf(err, errlen, "no config descriptor for %04X:%04X", *vid, *pid);
        return false;
    }

    if (*vid != 0x4C4A || *pid != 0x8057) {
        MidiEndpoints midi = {};
        if (!find_midi(cd, &midi)) {
            snprintf(err, errlen, "%04X:%04X is not UBOOT or USB-MIDI", *vid, *pid);
            return false;
        }
        if (usb_host_interface_claim(client, dev, midi.iface, 0) != ESP_OK) {
            snprintf(err, errlen, "could not claim MIDI interface %u", midi.iface);
            return false;
        }
        if (evidence && midi.in && midi.mps_in && midi.mps_in <= IN_SIZE && midi.mps_in % 4 == 0) {
            uint8_t query[16];
            const size_t query_n = read_only_query(0x11, query, sizeof query);
            if (query_n) {
                bool malformed = false;
                for (uint8_t attempt = 0;
                     attempt < MIDI_IDENTITY_ATTEMPTS && !evidence->identity_valid &&
                     !gone.load(std::memory_order_acquire); ++attempt) {
                    memcpy(x_out->data_buffer, query, query_n);
                    const usb_transfer_status_t identity_send = run(x_out, midi.out, query_n);
                    if (identity_send != USB_TRANSFER_STATUS_COMPLETED) break;
                    if (receive_identity(midi, evidence->identity, sizeof evidence->identity,
                                         &malformed, err, errlen)) {
                        evidence->identity_valid = true;
                    }
                }
                if (evidence->identity_valid) {
                    log("Installed identity before download mode: %s", evidence->identity);
                    const size_t capability_n = read_only_query(0x31, query, sizeof query);
                    if (capability_n) {
                        memcpy(x_out->data_buffer, query, capability_n);
                        if (run(x_out, midi.out, capability_n) == USB_TRANSFER_STATUS_COMPLETED) {
                            bool refused = false;
                            receive_capability(midi, &evidence->diagnostic, &refused, err, errlen);
                            if (refused) {
                                const size_t info_n = read_only_query(0x12, query, sizeof query);
                                if (info_n) {
                                    memcpy(x_out->data_buffer, query, info_n);
                                    bool transport_failed = false;
                                    if (run(x_out, midi.out, info_n) == USB_TRANSFER_STATUS_COMPLETED &&
                                        receive_bootloader_info(midi,
                                            &evidence->diagnostic.bootloader,
                                            &transport_failed, err, errlen)) {
                                        evidence->diagnostic.status = MIDI_CAPABILITY_RESCUE_LOADER;
                                    }
                                }
                            }
                        }
                    }
                }
                // Identity is best-effort. A failed read-only query must not block
                // the established soft-key transition.
                err[0] = 0;
            }
        }
        // USB-MIDI SysEx soft key: F0 22 24 35 7D F7
        static const uint8_t softkey[8] = {0x04, 0xF0, 0x22, 0x24, 0x07, 0x35, 0x7D, 0xF7};
        memcpy(x_out->data_buffer, softkey, sizeof(softkey));
        log("Sending USB-MIDI soft key to %04X:%04X...", *vid, *pid);
        usb_transfer_status_t st = run(x_out, midi.out, sizeof(softkey));
        usb_host_interface_release(client, dev, midi.iface);
        usb_host_device_close(client, dev);
        dev = nullptr;
        new_addr.store(-1, std::memory_order_release);
        gone.store(false, std::memory_order_release);
        if (st != USB_TRANSFER_STATUS_COMPLETED) {
            snprintf(err, errlen, "USB-MIDI soft key send failed (%d)", (int)st);
            return false;
        }
        log("Soft key sent; waiting for WL82 UBOOT...");
        return wait_device(timeout_ms, vid, pid, log, err, errlen);
    }

    usb_device_info_t di;
    if (usb_host_device_info(dev, &di) == ESP_OK) dev_addr = di.dev_addr;
    if (!find_bulk(cd)) {
        snprintf(err, errlen, "%04X:%04X has no bulk interface", *vid, *pid);
        return false;
    }
    if (usb_host_interface_claim(client, dev, iface, 0) != ESP_OK) {
        snprintf(err, errlen, "could not claim interface %u", iface);
        return false;
    }
    return true;
}

// WebUpdate.js pack7(): little-endian bit accumulator, emitted seven bits at a
// time. The command-17 frame is raw [00 59 11 00 00 00 FF] inside F0/F7.
static size_t pack7(const uint8_t *bytes, size_t n, uint8_t *out, size_t capacity) {
    uint32_t value = 0;
    unsigned bits = 0;
    size_t used = 0;
    for (size_t i = 0; i < n; i++) {
        value |= (uint32_t)bytes[i] << bits;
        bits += 8;
        while (bits >= 7) {
            if (used >= capacity) return 0;
            out[used++] = value & 0x7F;
            value >>= 7;
            bits -= 7;
        }
    }
    if (bits) {
        if (used >= capacity) return 0;
        out[used++] = value & 0x7F;
    }
    return used;
}

// Builds an empty-payload query for the three read-only commands allowed by this
// diagnostic. Refusing every other command keeps update arming (0x32) and
// firmware-transfer traffic (0x30) outside this path.
static size_t read_only_query(uint8_t command, uint8_t *out, size_t capacity) {
    if (command != 0x11 && command != 0x12 && command != 0x31) return 0;
    uint8_t raw[7] = {0, 89, command, 0, 0, 0, 0xFF};
    uint8_t sysex[10] = {0xF0};
    size_t packed = pack7(raw, sizeof raw, sysex + 1, sizeof sysex - 2);
    if (!packed) return 0;
    sysex[packed + 1] = 0xF7;
    size_t packetized = 0;
    return official_legacy_ota_transport::packetize(
               sysex, packed + 2, out, capacity, &packetized)
               ? packetized : 0;
}

static bool parse_identity_frame(const uint8_t *bytes, size_t n, char *identity, size_t identity_len) {
    if (!bytes || n < 10 || n > 608 || bytes[0] != 0xF0 || bytes[n - 1] != 0xF7 || identity_len < 2) return false;
    uint8_t raw[MIDI_SYSEX_MAX];
    size_t raw_n = 0;
    uint32_t value = 0;
    unsigned bits = 0;
    for (size_t i = 1; i + 1 < n; i++) {
        if (bytes[i] > 0x7F) return false;
        value |= (uint32_t)bytes[i] << bits;
        bits += 7;
        if (bits >= 8) {
            if (raw_n >= sizeof raw) return false;
            raw[raw_n++] = value & 0xFF;
            value >>= 8;
            bits -= 8;
        }
    }
    if (bits >= 7 || value != 0 || raw_n < 8 || raw[0] != 0 || raw[1] != 89 || raw[2] != 0x11) return false;
    uint32_t payload_n = raw[3] | ((uint32_t)raw[4] << 8) | ((uint32_t)raw[5] << 16);
    if (payload_n != raw_n - 7 || payload_n < 1 || payload_n > 27) return false;
    uint8_t sum = 0;
    for (size_t i = 6; i < raw_n; i++) sum = (uint8_t)(sum + raw[i]);
    if (sum != 0xFF) return false;

    size_t text_n = 0;
    while (text_n < payload_n && raw[6 + text_n] != 0) text_n++;
    if (text_n < 1 || text_n > 27 || text_n + 1 > identity_len) return false;
    for (size_t i = 0; i < text_n; i++) {
        if (raw[6 + i] < 0x20 || raw[6 + i] > 0x7E) return false;
    }
    for (size_t i = text_n; i < payload_n; i++) {
        if (raw[6 + i] != 0) return false;
    }
    memcpy(identity, raw + 6, text_n);
    identity[text_n] = 0;
    return true;
}

static bool receive_identity(const MidiEndpoints &midi, char *identity, size_t identity_len,
                             bool *malformed, char *err, size_t errlen) {
    uint8_t sysex[MIDI_SYSEX_MAX];
    size_t sysex_n = 0;
    bool collecting = false;
    TickType_t deadline = xTaskGetTickCount() + pdMS_TO_TICKS(MIDI_REPLY_MS);
    while (!gone.load(std::memory_order_acquire) && xTaskGetTickCount() < deadline) {
        TickType_t left = deadline - xTaskGetTickCount();
        uint32_t wait_ms = left * portTICK_PERIOD_MS;
        if (!wait_ms) wait_ms = 1;
        usb_transfer_status_t st = run_for(x_in, midi.in, midi.mps_in, wait_ms);
        if (st == USB_TRANSFER_STATUS_TIMED_OUT) return false;
        if (st != USB_TRANSFER_STATUS_COMPLETED) {
            snprintf(err, errlen, "MIDI IN failed (%d)", (int)st);
            return false;
        }
        size_t received = x_in->actual_num_bytes;
        if (received % 4) *malformed = true;
        for (size_t at = 0; at + 3 < received; at += 4) {
            uint8_t cin = x_in->data_buffer[at] & 0x0F;
            size_t count = cin == 0x04 || cin == 0x07 ? 3 : cin == 0x06 ? 2 : cin == 0x05 ? 1 : 0;
            if (!count) continue;
            bool ends = cin >= 0x05 && cin <= 0x07;
            if ((ends && x_in->data_buffer[at + count] != 0xF7) ||
                (!ends && (x_in->data_buffer[at + 1] == 0xF7 || x_in->data_buffer[at + 2] == 0xF7 ||
                           x_in->data_buffer[at + 3] == 0xF7))) {
                collecting = false;
                sysex_n = 0;
                *malformed = true;
                continue;
            }
            for (size_t i = 0; i < count; i++) {
                uint8_t b = x_in->data_buffer[at + 1 + i];
                if (!collecting) {
                    if (b != 0xF0) continue;
                    collecting = true;
                    sysex_n = 0;
                } else if (b == 0xF0) {
                    sysex_n = 0;
                    *malformed = true;
                }
                if (sysex_n >= sizeof sysex) {
                    collecting = false;
                    sysex_n = 0;
                    *malformed = true;
                    continue;
                }
                sysex[sysex_n++] = b;
                if (b == 0xF7) {
                    if (parse_identity_frame(sysex, sysex_n, identity, identity_len)) return true;
                    collecting = false;
                    sysex_n = 0;
                    *malformed = true;
                }
            }
        }
    }
    if (gone.load(std::memory_order_acquire)) snprintf(err, errlen, "USB device disconnected");
    return false;
}

static bool receive_capability(const MidiEndpoints &midi, MidiCapabilityDiagnostic *diagnostic,
                                bool *refused, char *err, size_t errlen) {
    uint8_t sysex[MIDI_SYSEX_MAX];
    size_t sysex_n = 0;
    bool collecting = false;
    bool malformed = false;
    if (refused) *refused = false;
    TickType_t deadline = xTaskGetTickCount() + pdMS_TO_TICKS(MIDI_CAPABILITY_REPLY_MS);
    while (!gone.load(std::memory_order_acquire) && xTaskGetTickCount() < deadline) {
        TickType_t left = deadline - xTaskGetTickCount();
        uint32_t wait_ms = left * portTICK_PERIOD_MS;
        if (!wait_ms) wait_ms = 1;
        usb_transfer_status_t st = run_for(x_in, midi.in, midi.mps_in, wait_ms);
        if (st == USB_TRANSFER_STATUS_TIMED_OUT) break;
        if (st != USB_TRANSFER_STATUS_COMPLETED) {
            diagnostic->status = MIDI_CAPABILITY_TRANSPORT_FAILED;
            snprintf(err, errlen, "MIDI capability IN failed (%d)", (int)st);
            return false;
        }
        const size_t received = x_in->actual_num_bytes;
        if (received % 4) malformed = true;
        for (size_t at = 0; at + 3 < received; at += 4) {
            uint8_t cin = x_in->data_buffer[at] & 0x0F;
            size_t count = cin == 0x04 || cin == 0x07 ? 3 : cin == 0x06 ? 2 : cin == 0x05 ? 1 : 0;
            if (!count) continue;
            bool ends = cin >= 0x05 && cin <= 0x07;
            if ((ends && x_in->data_buffer[at + count] != 0xF7) ||
                (!ends && (x_in->data_buffer[at + 1] == 0xF7 || x_in->data_buffer[at + 2] == 0xF7 ||
                           x_in->data_buffer[at + 3] == 0xF7))) {
                collecting = false;
                sysex_n = 0;
                malformed = true;
                continue;
            }
            for (size_t i = 0; i < count; i++) {
                uint8_t b = x_in->data_buffer[at + 1 + i];
                if (!collecting) {
                    if (b != 0xF0) continue;
                    collecting = true;
                    sysex_n = 0;
                } else if (b == 0xF0) {
                    sysex_n = 0;
                    malformed = true;
                }
                if (sysex_n >= sizeof sysex) {
                    collecting = false;
                    sysex_n = 0;
                    malformed = true;
                    continue;
                }
                sysex[sysex_n++] = b;
                if (b == 0xF7) {
                    ota_capability::Capability parsed;
                    const ota_capability::ParseResult result =
                        ota_capability::parse_response(sysex, sysex_n, &parsed);
                    if (result == ota_capability::PARSE_OK || result == ota_capability::PARSE_UNSUPPORTED) {
                        diagnostic->capability = parsed;
                        diagnostic->status = result == ota_capability::PARSE_OK
                                                 ? MIDI_CAPABILITY_OK
                                                 : MIDI_CAPABILITY_UNSUPPORTED;
                        return true;
                    }
                    if (result == ota_capability::PARSE_REFUSED) {
                        if (refused) *refused = true;
                        return false;
                    }
                    collecting = false;
                    sysex_n = 0;
                    malformed = true;
                }
            }
        }
    }
    if (gone.load(std::memory_order_acquire)) {
        diagnostic->status = MIDI_CAPABILITY_TRANSPORT_FAILED;
        snprintf(err, errlen, "USB device disconnected during capability query");
    } else {
        diagnostic->status = malformed ? MIDI_CAPABILITY_MALFORMED : MIDI_CAPABILITY_TIMED_OUT;
    }
    return false;
}

static bool receive_bootloader_info(const MidiEndpoints &midi,
                                    ota_capability::BootloaderInfo *info,
                                    bool *transport_failed,
                                    char *err, size_t errlen) {
    uint8_t sysex[MIDI_SYSEX_MAX];
    size_t sysex_n = 0;
    bool collecting = false;
    if (transport_failed) *transport_failed = false;
    TickType_t deadline = xTaskGetTickCount() + pdMS_TO_TICKS(MIDI_CAPABILITY_REPLY_MS);
    while (!gone.load(std::memory_order_acquire) && xTaskGetTickCount() < deadline) {
        TickType_t left = deadline - xTaskGetTickCount();
        uint32_t wait_ms = left * portTICK_PERIOD_MS;
        if (!wait_ms) wait_ms = 1;
        usb_transfer_status_t st = run_for(x_in, midi.in, midi.mps_in, wait_ms);
        if (st == USB_TRANSFER_STATUS_TIMED_OUT) break;
        if (st != USB_TRANSFER_STATUS_COMPLETED) {
            if (transport_failed) *transport_failed = true;
            snprintf(err, errlen, "MIDI bootloader info IN failed (%d)", (int)st);
            return false;
        }
        const size_t received = x_in->actual_num_bytes;
        if (received % 4) return false;
        for (size_t at = 0; at + 3 < received; at += 4) {
            const uint8_t cin = x_in->data_buffer[at] & 0x0F;
            const size_t count = cin == 0x04 || cin == 0x07 ? 3 : cin == 0x06 ? 2 : cin == 0x05 ? 1 : 0;
            if (!count) continue;
            const bool ends = cin >= 0x05 && cin <= 0x07;
            if ((ends && x_in->data_buffer[at + count] != 0xF7) ||
                (!ends && (x_in->data_buffer[at + 1] == 0xF7 || x_in->data_buffer[at + 2] == 0xF7 ||
                           x_in->data_buffer[at + 3] == 0xF7))) return false;
            for (size_t i = 0; i < count; ++i) {
                const uint8_t b = x_in->data_buffer[at + 1 + i];
                if (!collecting) {
                    if (b != 0xF0) continue;
                    collecting = true;
                    sysex_n = 0;
                } else if (b == 0xF0) {
                    return false;
                }
                if (sysex_n >= sizeof sysex) return false;
                sysex[sysex_n++] = b;
                if (b == 0xF7) {
                    if (ota_capability::parse_bootloader_info(sysex, sysex_n, info)) return true;
                    return false;
                }
            }
        }
    }
    if (gone.load(std::memory_order_acquire))
        snprintf(err, errlen, "USB device disconnected during bootloader info query");
    return false;
}

bool midi_identity(uint32_t device_timeout_ms, char *identity, size_t identity_len,
                   MidiCapabilityDiagnostic *diagnostic, uint16_t *vid, uint16_t *pid,
                   Log log, char *err, size_t errlen) {
    if (!identity || identity_len < 2 || !diagnostic || !vid || !pid || !log || !err || !errlen) return false;
    identity[0] = 0;
    err[0] = 0;
    *diagnostic = MidiCapabilityDiagnostic{};
    *vid = *pid = 0;
    if (!start()) {
        snprintf(err, errlen, "could not start the USB host");
        return false;
    }
    TickType_t started = xTaskGetTickCount();
    while (new_addr.load(std::memory_order_acquire) < 0) {
        drain_idf_log(log);
        if (xTaskGetTickCount() - started > pdMS_TO_TICKS(device_timeout_ms)) {
            snprintf(err, errlen, "no USB device in %lu ms", (unsigned long)device_timeout_ms);
            suspend();
            return false;
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
    drain_idf_log(log);
    trace = log;
    gone.store(false, std::memory_order_release);
    const int address = new_addr.load(std::memory_order_acquire);
    if (address < 0 || usb_host_device_open(client, (uint8_t)address, &dev) != ESP_OK) {
        snprintf(err, errlen, "could not open the USB device");
        suspend();
        return false;
    }

    bool claimed = false;
    MidiEndpoints midi = {};
    bool ok = false;
    const usb_device_desc_t *dd = nullptr;
    const usb_config_desc_t *cd = nullptr;
    if (usb_host_get_device_descriptor(dev, &dd) != ESP_OK || !dd) {
        snprintf(err, errlen, "could not read USB device descriptor");
    } else {
        *vid = dd->idVendor;
        *pid = dd->idProduct;
        if (usb_host_get_active_config_descriptor(dev, &cd) != ESP_OK || !cd) {
            snprintf(err, errlen, "no config descriptor for %04X:%04X", *vid, *pid);
        } else if (!find_midi(cd, &midi)) {
            snprintf(err, errlen, "%04X:%04X has no MIDI Streaming Bulk OUT", *vid, *pid);
        } else if (!midi.in) {
            snprintf(err, errlen, "%04X:%04X has no MIDI Streaming Bulk IN", *vid, *pid);
        } else if (!midi.mps_in || midi.mps_in > IN_SIZE || midi.mps_in % 4) {
            snprintf(err, errlen, "invalid MIDI IN packet size %u", midi.mps_in);
        } else if (usb_host_interface_claim(client, dev, midi.iface, 0) != ESP_OK) {
            snprintf(err, errlen, "could not claim MIDI interface %u", midi.iface);
        } else {
            claimed = true;
            uint8_t usb_midi[16];
            size_t usb_n = read_only_query(0x11, usb_midi, sizeof usb_midi);
            if (!usb_n) {
                snprintf(err, errlen, "could not frame identity query");
            } else {
                bool malformed = false;
                log("Querying MIDI identity on %04X:%04X...", *vid, *pid);
                for (int attempt = 0;
                     attempt < 2 && !ok && !gone.load(std::memory_order_acquire);
                     attempt++) {
                    memcpy(x_out->data_buffer, usb_midi, usb_n);
                    usb_transfer_status_t st = run(x_out, midi.out, usb_n);
                    if (st != USB_TRANSFER_STATUS_COMPLETED) {
                        snprintf(err, errlen, "MIDI identity send failed (%d)", (int)st);
                        break;
                    }
                    ok = receive_identity(midi, identity, identity_len, &malformed, err, errlen);
                    if (!ok && err[0]) break;
                }
                if (!ok && !err[0]) {
                    snprintf(err, errlen, malformed ? "invalid MIDI identity response" : "MIDI identity timed out");
                }
                if (ok && !gone.load(std::memory_order_acquire)) {
                    uint8_t capability_query[16];
                    size_t capability_n = read_only_query(0x31, capability_query, sizeof capability_query);
                    if (!capability_n) {
                        diagnostic->status = MIDI_CAPABILITY_TRANSPORT_FAILED;
                    } else {
                        memcpy(x_out->data_buffer, capability_query, capability_n);
                        log("Querying read-only OTA capability command 0x31...");
                        usb_transfer_status_t st = run(x_out, midi.out, capability_n);
                        if (st != USB_TRANSFER_STATUS_COMPLETED) {
                            diagnostic->status = MIDI_CAPABILITY_TRANSPORT_FAILED;
                            snprintf(err, errlen, "MIDI capability send failed (%d)", (int)st);
                        } else {
                            bool refused = false;
                            receive_capability(midi, diagnostic, &refused, err, errlen);
                            if (refused && !gone.load(std::memory_order_acquire)) {
                                uint8_t info_query[16];
                                const size_t info_n = read_only_query(0x12, info_query, sizeof info_query);
                                if (!info_n) {
                                    diagnostic->status = MIDI_CAPABILITY_MALFORMED;
                                } else {
                                    memcpy(x_out->data_buffer, info_query, info_n);
                                    log("0x31 refused; querying m-bootloader command 0x12...");
                                    st = run(x_out, midi.out, info_n);
                                    if (st != USB_TRANSFER_STATUS_COMPLETED) {
                                        diagnostic->status = MIDI_CAPABILITY_TRANSPORT_FAILED;
                                        snprintf(err, errlen, "MIDI bootloader info send failed (%d)", (int)st);
                                    } else {
                                        bool info_transport_failed = false;
                                        if (receive_bootloader_info(midi, &diagnostic->bootloader,
                                                                    &info_transport_failed,
                                                                    err, errlen)) {
                                        diagnostic->status = MIDI_CAPABILITY_RESCUE_LOADER;
                                        } else {
                                            diagnostic->status = info_transport_failed
                                                ? MIDI_CAPABILITY_TRANSPORT_FAILED
                                                : MIDI_CAPABILITY_MALFORMED;
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    if (claimed) usb_host_interface_release(client, dev, midi.iface);
    usb_host_device_close(client, dev);
    dev = nullptr;
    new_addr.store(-1, std::memory_order_release);
    suspend();
    return ok;
}

namespace {

class LegacyOtaMidiLink final : public official_legacy_ota_transport::Link {
public:
    void configure(LegacyOtaCancel cancel, void *cancel_context, LegacyOtaLog log) {
        cancel_ = cancel;
        cancel_context_ = cancel_context;
        log_ = log;
    }

    official_legacy_ota_transport::IoResult open(uint32_t timeout_ms) override {
        if (claimed_) close();
        else if (dev) return official_legacy_ota_transport::IO_FAILED;
        if (!timeout_ms || !start()) return official_legacy_ota_transport::IO_FAILED;
        const TickType_t started = xTaskGetTickCount();
        gone.store(false, std::memory_order_release);
        while (new_addr.load(std::memory_order_acquire) < 0) {
            if (cancelled()) return official_legacy_ota_transport::IO_CANCELLED;
            if (xTaskGetTickCount() - started >= pdMS_TO_TICKS(timeout_ms))
                return official_legacy_ota_transport::IO_TIMED_OUT;
            vTaskDelay(pdMS_TO_TICKS(5));
        }

        const int address = new_addr.load(std::memory_order_acquire);
        if (address < 0 || usb_host_device_open(client, (uint8_t)address, &dev) != ESP_OK) {
            dev = nullptr;
            return official_legacy_ota_transport::IO_FAILED;
        }
        const usb_device_desc_t *descriptor = nullptr;
        const usb_config_desc_t *configuration = nullptr;
        if (usb_host_get_device_descriptor(dev, &descriptor) != ESP_OK || !descriptor ||
            usb_host_get_active_config_descriptor(dev, &configuration) != ESP_OK || !configuration ||
            !find_midi(configuration, &midi_) || !midi_.in || !midi_.out ||
            !midi_.mps_in || midi_.mps_in > official_legacy_ota_transport::READ_BUFFER_SIZE ||
            midi_.mps_in % 4) {
            close();
            return official_legacy_ota_transport::IO_FAILED;
        }
        if (usb_host_interface_claim(client, dev, midi_.iface, 0) != ESP_OK) {
            close();
            return official_legacy_ota_transport::IO_FAILED;
        }
        claimed_ = true;
        opened_generation_ = enumeration_generation.load(std::memory_order_acquire);
        usb_device_info_t info = {};
        if (usb_host_device_info(dev, &info) == ESP_OK) dev_addr = info.dev_addr;
        clear_halt(midi_.out);
        clear_halt(midi_.in);
        if (log_) {
            log_("USB-MIDI opened %04X:%04X generation %lu interface %u IN %02X OUT %02X MPS %u",
                 descriptor->idVendor, descriptor->idProduct,
                 static_cast<unsigned long>(opened_generation_), midi_.iface,
                 midi_.in, midi_.out, midi_.mps_in);
        }
        return official_legacy_ota_transport::IO_OK;
    }

    void close() override {
        const uint32_t closing_generation = opened_generation_;
        if (claimed_ && dev) usb_host_interface_release(client, dev, midi_.iface);
        claimed_ = false;
        if (dev) usb_host_device_close(client, dev);
        dev = nullptr;
        midi_ = MidiEndpoints{};
        if (closing_generation == enumeration_generation.load(std::memory_order_acquire))
            new_addr.store(-1, std::memory_order_release);
        opened_generation_ = 0;
        if (log_ && closing_generation) {
            log_("USB-MIDI closed generation %lu%s",
                 static_cast<unsigned long>(closing_generation),
                 gone.load(std::memory_order_acquire) ? " after disconnect" : "");
        }
    }

    bool connected() const override {
        return claimed_ && dev && !gone.load(std::memory_order_acquire) &&
               opened_generation_ &&
               opened_generation_ == enumeration_generation.load(std::memory_order_acquire);
    }

    official_legacy_ota_transport::IoResult write(const uint8_t *bytes, size_t length,
                                                   uint32_t timeout_ms,
                                                   size_t *moved) override {
        if (moved) *moved = 0;
        if (!bytes || !moved || !length || length > OUT_SIZE || length % 4 || !connected())
            return gone.load(std::memory_order_acquire)
                       ? official_legacy_ota_transport::IO_DISCONNECTED
                       : official_legacy_ota_transport::IO_FAILED;
        if (cancelled()) return official_legacy_ota_transport::IO_CANCELLED;
        memcpy(x_out->data_buffer, bytes, length);
        const usb_transfer_status_t status = run_pending(x_out, midi_.out, (int)length, timeout_ms);
        if (gone.load(std::memory_order_acquire))
            return official_legacy_ota_transport::IO_DISCONNECTED;
        if (cancelled()) return official_legacy_ota_transport::IO_CANCELLED;
        if (status == USB_TRANSFER_STATUS_TIMED_OUT)
            return official_legacy_ota_transport::IO_TIMED_OUT;
        if (!connected()) return official_legacy_ota_transport::IO_DISCONNECTED;
        if (status != USB_TRANSFER_STATUS_COMPLETED)
            return official_legacy_ota_transport::IO_FAILED;
        *moved = x_out->actual_num_bytes;
        return official_legacy_ota_transport::IO_OK;
    }

    official_legacy_ota_transport::IoResult read(uint8_t *bytes, size_t capacity,
                                                  uint32_t timeout_ms,
                                                  size_t *received) override {
        if (received) *received = 0;
        if (!bytes || !received || capacity < midi_.mps_in || !connected())
            return gone.load(std::memory_order_acquire)
                       ? official_legacy_ota_transport::IO_DISCONNECTED
                       : official_legacy_ota_transport::IO_FAILED;
        if (cancelled()) return official_legacy_ota_transport::IO_CANCELLED;
        const size_t request = capacity - capacity % midi_.mps_in;
        const usb_transfer_status_t status = run_pending(x_in, midi_.in, (int)request, timeout_ms);
        if (gone.load(std::memory_order_acquire))
            return official_legacy_ota_transport::IO_DISCONNECTED;
        if (cancelled()) return official_legacy_ota_transport::IO_CANCELLED;
        if (status == USB_TRANSFER_STATUS_TIMED_OUT)
            return official_legacy_ota_transport::IO_TIMED_OUT;
        if (!connected()) return official_legacy_ota_transport::IO_DISCONNECTED;
        if (status != USB_TRANSFER_STATUS_COMPLETED)
            return official_legacy_ota_transport::IO_FAILED;
        if (x_in->actual_num_bytes > capacity) return official_legacy_ota_transport::IO_FAILED;
        memcpy(bytes, x_in->data_buffer, x_in->actual_num_bytes);
        *received = x_in->actual_num_bytes;
        return official_legacy_ota_transport::IO_OK;
    }

    uint32_t now_ms() const override {
        return (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
    }

    bool cancelled() const override {
        return cancel_ && cancel_(cancel_context_);
    }

    official_legacy_ota_transport::IoResult delay_ms(uint32_t duration_ms) override {
        const uint32_t end = now_ms() + duration_ms;
        while ((int32_t)(now_ms() - end) < 0) {
            if (cancelled()) return official_legacy_ota_transport::IO_CANCELLED;
            vTaskDelay(pdMS_TO_TICKS(5));
        }
        return official_legacy_ota_transport::IO_OK;
    }

private:
    usb_transfer_status_t run_pending(usb_transfer_t *transfer, uint8_t endpoint,
                                      int length, uint32_t timeout_ms) {
        transfer->device_handle = dev;
        transfer->bEndpointAddress = endpoint;
        transfer->num_bytes = length;
        transfer->callback = xfer_cb;
        transfer->context = nullptr;
        xSemaphoreTake(done, 0);
        if (usb_host_transfer_submit(transfer) != ESP_OK) return USB_TRANSFER_STATUS_ERROR;
        const TickType_t started = xTaskGetTickCount();
        for (;;) {
            if (xSemaphoreTake(done, pdMS_TO_TICKS(20)) == pdTRUE) return transfer->status;
            const bool timed_out = xTaskGetTickCount() - started >= pdMS_TO_TICKS(timeout_ms);
            if (timed_out || cancelled() || !connected()) {
                usb_host_endpoint_halt(dev, endpoint);
                usb_host_endpoint_flush(dev, endpoint);
                xSemaphoreTake(done, pdMS_TO_TICKS(1000));
                usb_host_endpoint_clear(dev, endpoint);
                return timed_out ? USB_TRANSFER_STATUS_TIMED_OUT : USB_TRANSFER_STATUS_CANCELED;
            }
        }
    }

    LegacyOtaCancel cancel_ = nullptr;
    void *cancel_context_ = nullptr;
    LegacyOtaLog log_ = nullptr;
    MidiEndpoints midi_ = {};
    bool claimed_ = false;
    uint32_t opened_generation_ = 0;
};

LegacyOtaMidiLink legacy_ota_link;

}  // namespace

official_legacy_ota_transport::Link &legacy_ota_midi_link(
    LegacyOtaCancel cancel, void *cancel_context, LegacyOtaLog log) {
    legacy_ota_link.configure(cancel, cancel_context, log ? log : trace);
    return legacy_ota_link;
}

}  // namespace host
