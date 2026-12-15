#include "ui_key_repeat.h"
#include "contextual_ui.h"
#include "hub_ui.h"
#include "wifi_ui.h"

#include <stdio.h>
#include <initializer_list>

namespace {
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return false; } } while (0)

bool tap_and_hold() {
    for (int key : {ui_key::UP, ui_key::DOWN, int(';'), int('.')}) {
        ui_key::Repeat repeat;
        CHECK(repeat.poll(key, true, 100) == 0); // initial edge delivered by reader
        CHECK(repeat.poll(key, false, 599) == 0);
        CHECK(repeat.poll(key, false, 600) == key);
        CHECK(repeat.poll(key, false, 699) == 0);
        CHECK(repeat.poll(key, false, 700) == key);
        CHECK(repeat.poll(0, true, 701) == 0);
        CHECK(repeat.poll(0, false, 1200) == 0);
        CHECK(repeat.poll(key, true, 1201) == 0);
        CHECK(repeat.poll(key, false, 1700) == 0);
        CHECK(repeat.poll(key, false, 1701) == key);
    }
    return true;
}

bool reset_and_change_direction() {
    ui_key::Repeat repeat;
    CHECK(repeat.poll('.', true, 0) == 0);
    CHECK(repeat.poll('.', false, 500) == '.');
    CHECK(repeat.poll(';', true, 510) == 0);
    CHECK(repeat.poll(';', false, 1009) == 0);
    CHECK(repeat.poll(';', false, 1010) == ';');
    repeat.reset();
    CHECK(repeat.poll(';', false, 4000) == 0); // held on entry cannot arm
    CHECK(repeat.poll(';', true, 4010) == 0);
    CHECK(repeat.poll(0, true, 4020) == 0); // release or mixed-key state
    CHECK(repeat.poll(';', false, 5000) == 0);
    return true;
}

bool single_press_actions() {
    for (int key = 0; key < 0x104; ++key) {
        if (ui_key::repeatable(key)) continue;
        ui_key::Repeat repeat;
        CHECK(repeat.poll('.', true, 0) == 0);
        CHECK(repeat.poll(key, true, 1) == 0);
        CHECK(repeat.poll(key, false, 2000) == 0);
        CHECK(repeat.poll('.', false, 3000) == 0);
    }
    return true;
}

bool slow_frames_and_rollover() {
    ui_key::Repeat repeat;
    CHECK(repeat.poll('.', true, 0) == 0);
    CHECK(repeat.poll('.', false, 5000) == '.');
    CHECK(repeat.poll('.', false, 5000) == 0);
    CHECK(repeat.poll('.', false, 5099) == 0);
    CHECK(repeat.poll('.', false, 5100) == '.');
    CHECK(repeat.poll(';', true, UINT32_MAX - 249u) == 0);
    CHECK(repeat.poll(';', false, 249) == 0);
    CHECK(repeat.poll(';', false, 250) == ';');
    CHECK(repeat.poll(';', false, 350) == ';');
    return true;
}

bool navigation_only_mapping() {
    for (int key : {ui_key::UP, int(';')}) {
        CHECK(contextual_ui::map_key(key) == contextual_ui::INPUT_UP);
        CHECK(wifi_ui::map_key(key) == wifi_ui::INPUT_UP);
        for (auto context : {hub_ui::CONTEXT_CATEGORIES, hub_ui::CONTEXT_BROWSER,
                             hub_ui::CONTEXT_OPTIONS, hub_ui::CONTEXT_DETAIL})
            CHECK(hub_ui::map_key(context, key) == hub_ui::INPUT_UP);
    }
    for (int key : {ui_key::DOWN, int('.')}) {
        CHECK(contextual_ui::map_key(key) == contextual_ui::INPUT_DOWN);
        CHECK(wifi_ui::map_key(key) == wifi_ui::INPUT_DOWN);
        for (auto context : {hub_ui::CONTEXT_CATEGORIES, hub_ui::CONTEXT_BROWSER,
                             hub_ui::CONTEXT_OPTIONS, hub_ui::CONTEXT_DETAIL})
            CHECK(hub_ui::map_key(context, key) == hub_ui::INPUT_DOWN);
    }
    CHECK(ui_key::normalize_cardputer_arrow(true, ';') == ui_key::UP);
    CHECK(ui_key::normalize_cardputer_arrow(true, '.') == ui_key::DOWN);
    CHECK(ui_key::normalize_cardputer_arrow(false, ';') == 0);
    CHECK(ui_key::normalize_cardputer_arrow(false, '.') == 0);
    return true;
}
}

int main() {
    struct Test { const char *name; bool (*run)(); };
    const Test tests[] = {
        {"tap hold interval and release", tap_and_hold},
        {"reset direction change and screen entry", reset_and_change_direction},
        {"all other keys remain single press", single_press_actions},
        {"no catch-up burst and timer rollover", slow_frames_and_rollover},
        {"one-handed and Fn navigation mappings", navigation_only_mapping},
    };
    int failed = 0;
    for (const auto &test : tests) {
        if (test.run()) printf("PASS %s\n", test.name);
        else ++failed;
    }
    printf("%zu passed, %d failed\n", sizeof tests / sizeof tests[0] - failed, failed);
    return failed != 0;
}
