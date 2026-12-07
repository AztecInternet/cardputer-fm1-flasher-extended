#include "contextual_ui.h"
#include "help_ui.h"
#include "inspector_fonts.h"
#include "rescue_ui.h"
#include "ui_typography.h"

#include <stdio.h>
#include <string.h>

namespace {

static int passed;
static int failed;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                                      \
            return false;                                                                                              \
        }                                                                                                              \
    } while (0)

bool soft_keys_only_dispatch_available_actions() {
    rescue_ui::Actions actions{27, 'v', '\n'};
    CHECK(rescue_ui::map_soft_key('4', actions) == 27);
    CHECK(rescue_ui::map_soft_key('5', actions) == 'v');
    CHECK(rescue_ui::map_soft_key('6', actions) == '\n');
    CHECK(rescue_ui::map_soft_key('x', actions) == 'x');

    rescue_ui::Actions critical{0, 0, 0};
    CHECK(rescue_ui::map_soft_key('4', critical) == 0);
    CHECK(rescue_ui::map_soft_key('5', critical) == 0);
    CHECK(rescue_ui::map_soft_key('6', critical) == 0);
    return true;
}

bool legacy_confirmation_keys_are_preserved() {
    CHECK(rescue_ui::map_soft_key('4', {'4', 0, '\n'}) == '4');
    CHECK(rescue_ui::map_soft_key('5', {27, '5', '\n'}) == '5');
    CHECK(rescue_ui::map_soft_key('6', {27, 0, '7'}) == '7');
    CHECK(rescue_ui::map_soft_key('6', {27, 0, 'y'}) == 'y');
    CHECK(rescue_ui::map_soft_key('6', {27, 0, 'c'}) == 'c');
    return true;
}

bool action_labels_fit() {
    static const char *const LABELS[] = {"BACK", "DETAILS", "NEXT", "RETRY", "DONE", "RESCUE"};
    for (const char *label : LABELS) {
        CHECK(strlen(label) <= 7);
        CHECK(ui_type::text_width(inspector_fonts::Barlow15, label) <=
              contextual_ui::ACTION_LABEL_MAX_WIDTH);
    }
    CHECK(strcmp(rescue_ui::label_for_key(27), "BACK") == 0);
    CHECK(strcmp(rescue_ui::label_for_key('\n'), "NEXT") == 0);
    CHECK(strcmp(rescue_ui::label_for_key('7'), "RETRY") == 0);
    CHECK(strcmp(rescue_ui::label_for_key('y'), "RESCUE") == 0);
    return true;
}

bool rescue_body_geometry_preserves_safety_text() {
    static const char *const SAFETY_TEXT[] = {
        "Turn the synth on now. The Cardputer takes it from there.",
        "ENTER: try USB-MIDI soft-key\n4: switched off",
        "Sending download command over USB MIDI...",
        "Switch the synth off and use USB key.",
        "Was it on before? Switch it off.",
        "Check the cable and that it's charged. Switch it off.",
        "Its own firmware is running. Switch it off.",
        "Switch the synth off, check the cable.",
        "Copying the synth to the SD card.",
        "It is not the unit it seemed. Nothing was changed.",
        "Nothing changed. Try another card, or take it out to skip it.",
        "Without one, what is on the synth now is lost for good.",
        "Turn the synth's power switch off.",
        "USB-C cable from the synth to this Cardputer.",
        "A microSD card keeps a copy of the synth. Optional.",
        "SMK-37 is detected but not supported. Nothing was changed.",
        "Only a verified FM-1 is supported. Nothing was changed.",
        "Connected.",
        "This app's repair image is damaged: install the app again.",
        "Comparing the synth with the repair.",
        "Nothing was changed. Keep it on and plugged in.",
        "The FM-1 already had the repair. It restarts now.",
        "The FM-1 gets a fresh bootloader; its old firmware and settings are erased.",
        "Don't switch it off or unplug it.",
        "The FM-1 waits in MIDI mode: install a firmware from your phone or computer.",
        "Don't switch it off. The Cardputer can try again.",
        "Don't switch it off. Keep it plugged in.",
        "Keep it switched on and plugged in.",
    };
    CHECK(rescue_ui::BODY_Y + rescue_ui::MEDIUM_VISIBLE_LINES *
              inspector_fonts::BarlowMedium18.line_height <= contextual_ui::ACTION_Y);
    CHECK(rescue_ui::BODY_Y + rescue_ui::COMPACT_VISIBLE_LINES *
              inspector_fonts::Barlow15.line_height <= contextual_ui::ACTION_Y);
    for (const char *text : SAFETY_TEXT) {
        help_ui::WrappedText wrapped;
        CHECK(help_ui::wrap_text(inspector_fonts::Barlow15, text, rescue_ui::BODY_WIDTH, &wrapped));
        CHECK(wrapped.count > 0);
        CHECK(wrapped.count <= rescue_ui::COMPACT_VISIBLE_LINES);
    }
    return true;
}

void run_test(const char *name, bool (*test)()) {
    if (test()) {
        passed++;
        printf("PASS %s\n", name);
    } else {
        failed++;
        printf("FAIL %s\n", name);
    }
}

}  // namespace

int main() {
    run_test("soft keys only dispatch available actions", soft_keys_only_dispatch_available_actions);
    run_test("legacy confirmation keys are preserved", legacy_confirmation_keys_are_preserved);
    run_test("action labels fit", action_labels_fit);
    run_test("Rescue body geometry preserves safety text", rescue_body_geometry_preserves_safety_text);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}