#include "contextual_ui.h"
#include "battery_ui.h"
#include "branding_ui.h"
#include "development_build.h"
#include "firmware_source_ui.h"
#include "firmware_delete.h"
#include "home_ui.h"
#include "inspector_fonts.h"
#include "sd_firmware_browser_ui.h"
#include "ui_keys.h"
#include "ui_presentation.h"
#include "ui_typography.h"

#include <stdio.h>
#include <string.h>

namespace {

int passed;
int failed;

#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); return false; } } while (0)

bool visual_constants_fit_screen() {
    CHECK(contextual_ui::SCREEN_WIDTH == 240);
    CHECK(contextual_ui::SCREEN_HEIGHT == 135);
    CHECK(contextual_ui::ACTION_WIDTH == 80);
    CHECK(contextual_ui::ACTION_WIDTH * 3 == contextual_ui::SCREEN_WIDTH);
    CHECK(contextual_ui::ACTION_Y + contextual_ui::ACTION_HEIGHT == contextual_ui::SCREEN_HEIGHT);
    CHECK(contextual_ui::ACTION_HEIGHT == 26);
    CHECK(contextual_ui::ACTION_ARROW_X[0] == 69);
    CHECK(contextual_ui::ACTION_ARROW_X[1] == 122);
    CHECK(contextual_ui::ACTION_ARROW_X[2] == 176);
    CHECK(contextual_ui::ACTION_LABEL_CENTER_X[0] == 40);
    CHECK(contextual_ui::ACTION_LABEL_CENTER_X[1] == 120);
    CHECK(contextual_ui::ACTION_LABEL_CENTER_X[2] == 200);
    CHECK(home_ui::LIST_X + home_ui::ROW_WIDTH <= contextual_ui::SCREEN_WIDTH);
    CHECK(home_ui::LIST_Y + home_ui::ITEM_COUNT * (home_ui::ROW_HEIGHT + home_ui::ROW_GAP) <=
          contextual_ui::ACTION_Y);
    CHECK(ui_present::COLOR_DARK_TEAL == 0x01E7);
    CHECK(ui_present::COLOR_DARK_ORANGE == 0xAA21);
    CHECK(ui_present::COLOR_PALE_ORANGE == 0xFE94);
    CHECK(ui_present::COLOR_PALE_TEAL == 0xC77C);
    CHECK(ui_present::COLOR_INSTRUMENT_SELECTED == 0xB73B);
    CHECK(contextual_ui::ACTION_Y -
              (home_ui::LIST_Y + home_ui::ITEM_COUNT *
                  (home_ui::ROW_HEIGHT + home_ui::ROW_GAP)) >= 1);
    return true;
}

bool action_labels_fit_without_shrinking() {
    static const char *const LABELS[] = {
        "BACK", "NEXT", "SELECT", "DETAILS", "INSTALL", "RESCUE", "RETRY", "CANCEL", "SCAN",
        "SAVE", "HELP", "MENU", "DONE", "EXIT", "SD CARD", "HUB", "LOG", "INSPECT", "OPTIONS",
    };
    for (const char *label : LABELS) {
        CHECK(strlen(label) <= 7);
        CHECK(ui_type::text_width(inspector_fonts::Barlow15, label, 0) <=
              contextual_ui::ACTION_LABEL_MAX_WIDTH);
    }
    contextual_ui::Actions actions{"BACK", nullptr, "DONE"};
    CHECK(strcmp(contextual_ui::action_label(actions, 0), "BACK") == 0);
    CHECK(contextual_ui::action_label(actions, 1) == nullptr);
    CHECK(strcmp(contextual_ui::action_label(actions, 2), "DONE") == 0);
    CHECK(!contextual_ui::action_available(actions, contextual_ui::INPUT_ACTION_CENTER));
    CHECK(contextual_ui::action_available(actions, contextual_ui::INPUT_ACTION_LEFT));
    CHECK(contextual_ui::action_available(actions, contextual_ui::INPUT_ACTION_RIGHT));
    contextual_ui::Actions browser_actions{"BACK", "DETAILS", "OPEN"};
    CHECK(contextual_ui::action_available(browser_actions, contextual_ui::INPUT_ACTION_LEFT));
    CHECK(contextual_ui::action_available(browser_actions, contextual_ui::INPUT_ACTION_CENTER));
    CHECK(contextual_ui::action_available(browser_actions, contextual_ui::INPUT_ACTION_RIGHT));
    return true;
}

bool branded_header_geometry_and_title_fit() {
    CHECK(strcmp(branding_ui::TITLE, "FM-1 NINJA") == 0);
    CHECK(branding_ui::EMBLEM_CENTER_X - branding_ui::EMBLEM_HALF_WIDTH >= 0);
    CHECK(branding_ui::EMBLEM_CENTER_X + branding_ui::EMBLEM_HALF_WIDTH <
          branding_ui::TITLE_X);
    CHECK(branding_ui::EMBLEM_CENTER_Y - branding_ui::EMBLEM_RADIUS >= 0);
    CHECK(branding_ui::EMBLEM_CENTER_Y + branding_ui::EMBLEM_RADIUS <=
          contextual_ui::HEADER_HEIGHT);
    CHECK(branding_ui::EMBLEM_CUTOUT_RADIUS > 0);
    CHECK(ui_type::text_width(inspector_fonts::Barlow18,
                              branding_ui::TITLE, 0) <= branding_ui::TITLE_WIDTH);
    const int title_right = branding_ui::TITLE_X +
                            ui_type::text_width(inspector_fonts::Barlow18,
                                                branding_ui::TITLE, 0);
    const int build_x = title_right + branding_ui::BUILD_GAP;
    // The development-build suite checks the exact revision; this checks its fit.
    CHECK(build_x > title_right);
    CHECK(build_x + ui_type::text_width(inspector_fonts::Barlow15,
                                        development_build::IDENTIFIER, 0) <=
          branding_ui::BUILD_RIGHT);
    CHECK(build_x + ui_type::text_width(inspector_fonts::Barlow15,
                                        "9.0.0-r99", 0) <=
          branding_ui::BUILD_RIGHT);
    CHECK(branding_ui::BUILD_RIGHT < battery_ui::REGION_X);
    CHECK(branding_ui::BUILD_Y + inspector_fonts::Barlow15.line_height <=
          contextual_ui::HEADER_HEIGHT);
    CHECK(branding_ui::TITLE_RIGHT < battery_ui::REGION_X);
    return true;
}

bool centralized_key_mapping() {
    CHECK(contextual_ui::map_key('4') == contextual_ui::INPUT_ACTION_LEFT);
    CHECK(contextual_ui::map_key('5') == contextual_ui::INPUT_ACTION_CENTER);
    CHECK(contextual_ui::map_key('6') == contextual_ui::INPUT_ACTION_RIGHT);
    CHECK(contextual_ui::map_key(';') == contextual_ui::INPUT_UP);
    CHECK(contextual_ui::map_key('.') == contextual_ui::INPUT_DOWN);
    CHECK(contextual_ui::map_key(',') == contextual_ui::INPUT_LEFT);
    CHECK(contextual_ui::map_key('/') == contextual_ui::INPUT_RIGHT);
    CHECK(contextual_ui::map_key(ui_key::UP) == contextual_ui::INPUT_UP);
    CHECK(contextual_ui::map_key(ui_key::DOWN) == contextual_ui::INPUT_DOWN);
    CHECK(contextual_ui::map_key('\n') == contextual_ui::INPUT_SELECT);
    CHECK(contextual_ui::map_key(27) == contextual_ui::INPUT_BACK);
    CHECK(contextual_ui::map_key('i') == contextual_ui::INPUT_HELP);
    return true;
}

bool home_navigation_and_actions() {
    static const char *const LABELS[] = {"Install Firmware", "Rescue", "Advanced", "Settings"};
    for (uint8_t i = 0; i < home_ui::ITEM_COUNT; ++i) {
        CHECK(strcmp(home_ui::label(i), LABELS[i]) == 0);
        CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18, home_ui::label(i), 0) <=
              home_ui::LABEL_WIDTH);
    }
    home_ui::State state = home_ui::initial_state();
    for (uint8_t expected = 1; expected < home_ui::ITEM_COUNT; ++expected) {
        CHECK(home_ui::transition(&state, home_ui::INPUT_DOWN) == home_ui::EFFECT_REDRAW);
        CHECK(state.selection == expected);
    }
    CHECK(home_ui::transition(&state, home_ui::INPUT_DOWN) == home_ui::EFFECT_NONE);
    CHECK(home_ui::transition(&state, home_ui::map_context_input(contextual_ui::INPUT_ACTION_LEFT)) ==
          home_ui::EFFECT_HELP);
    uint8_t action = 99;
    CHECK(home_ui::transition(&state, home_ui::map_context_input(contextual_ui::INPUT_ACTION_RIGHT), &action) ==
          home_ui::EFFECT_SELECT);
    CHECK(action == 3);
    CHECK(home_ui::map_context_input(contextual_ui::INPUT_ACTION_CENTER) == home_ui::INPUT_NONE);
    return true;
}

bool firmware_source_navigation_and_dispatch() {
    firmware_source_ui::State state = firmware_source_ui::initial_state();
    CHECK(strcmp(firmware_source_ui::label(0), "SD Card") == 0);
    CHECK(strcmp(firmware_source_ui::label(1), "Firmware Hub") == 0);
    CHECK(firmware_source_ui::transition(&state, contextual_ui::INPUT_DOWN) ==
          firmware_source_ui::EFFECT_REDRAW);
    CHECK(state.selection == 1);
    uint8_t action = 99;
    CHECK(firmware_source_ui::transition(&state, contextual_ui::INPUT_ACTION_RIGHT, &action) ==
          firmware_source_ui::EFFECT_SELECT);
    CHECK(action == 1);
    CHECK(firmware_source_ui::transition(&state, contextual_ui::INPUT_ACTION_LEFT) ==
          firmware_source_ui::EFFECT_BACK);
    CHECK(firmware_source_ui::transition(&state, contextual_ui::INPUT_ACTION_CENTER) ==
          firmware_source_ui::EFFECT_NONE);
    return true;
}

bool sd_browser_scrolls_and_dispatches() {
    CHECK(sd_firmware_browser_ui::VISIBLE_ROWS == 3);
    CHECK(sd_firmware_browser_ui::LIST_Y +
              sd_firmware_browser_ui::VISIBLE_ROWS *
                  (sd_firmware_browser_ui::ROW_HEIGHT + sd_firmware_browser_ui::ROW_GAP) <=
          contextual_ui::ACTION_Y);
    sd_firmware_browser_ui::State state = sd_firmware_browser_ui::initial_state(5);
    CHECK(sd_firmware_browser_ui::selection_visible(state, 5));
    for (uint16_t expected = 1; expected < 5; ++expected) {
        CHECK(sd_firmware_browser_ui::transition(&state, 5, contextual_ui::INPUT_DOWN) ==
              sd_firmware_browser_ui::EFFECT_REDRAW);
        CHECK(state.selection == expected);
        CHECK(sd_firmware_browser_ui::selection_visible(state, 5));
    }
    CHECK(state.first_visible == 2);
    uint16_t selected = 99;
    CHECK(sd_firmware_browser_ui::transition(&state, 5, contextual_ui::INPUT_ACTION_CENTER, &selected) ==
          sd_firmware_browser_ui::EFFECT_DETAILS);
    CHECK(selected == 4);
    CHECK(sd_firmware_browser_ui::transition(&state, 5, contextual_ui::INPUT_ACTION_RIGHT, &selected) ==
          sd_firmware_browser_ui::EFFECT_SELECT);
    CHECK(selected == 4);
    CHECK(sd_firmware_browser_ui::transition(&state, 5, contextual_ui::INPUT_ACTION_LEFT) ==
          sd_firmware_browser_ui::EFFECT_BACK);
    return true;
}

bool medium_typography_and_wrapping() {
    CHECK(inspector_fonts::BarlowMedium18.line_height == 22);
    CHECK(inspector_fonts::BarlowMedium18.ascent == 18);
    CHECK(inspector_fonts::BarlowMedium18.bitmap != inspector_fonts::Barlow18.bitmap);
    CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18, "Install Firmware", 0) <=
          home_ui::LABEL_WIDTH);
    static const char LONG_NAME[] =
        "community-release-with-a-complete-and-deliberately-long-firmware-filename-for-cardputer.fwsc";
    const uint16_t lines = ui_type::wrapped_line_count(inspector_fonts::BarlowMedium18, LONG_NAME, 224);
    CHECK(lines >= 2);
    char rebuilt[sizeof LONG_NAME + 8] = {};
    size_t used = 0;
    for (uint16_t line = 0; line < lines; ++line) {
        char output[96];
        CHECK(ui_type::wrapped_line_at(inspector_fonts::BarlowMedium18, LONG_NAME, 224,
                                       line, output, sizeof output));
        CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18, output, 0) <= 224);
        const size_t length = strlen(output);
        memcpy(rebuilt + used, output, length);
        used += length;
    }
    CHECK(strcmp(rebuilt, LONG_NAME) == 0);
    const uint16_t blended_unselected = ui_type::blend_rgb565(
        ui_present::COLOR_PALE_ORANGE, ui_present::COLOR_DARK_TEAL, 8);
    const uint16_t blended_selected = ui_type::blend_rgb565(
        ui_present::COLOR_SELECTED_TEXT, ui_present::COLOR_INSTRUMENT_SELECTED, 8);
    CHECK(blended_unselected != ui_present::COLOR_PALE_ORANGE &&
          blended_unselected != ui_present::COLOR_DARK_TEAL);
    CHECK(blended_selected != ui_present::COLOR_SELECTED_TEXT &&
          blended_selected != ui_present::COLOR_INSTRUMENT_SELECTED);
    return true;
}

bool file_details_navigation_is_read_only() {
    CHECK(29 + sd_firmware_browser_ui::DETAIL_VISIBLE_LINES *
                   inspector_fonts::BarlowMedium18.line_height <= contextual_ui::ACTION_Y);
    CHECK(strcmp(sd_firmware_browser_ui::file_type_hint(sdreadonly::EXTENSION_FWSC),
                 "FWSC (extension hint)") == 0);
    CHECK(strcmp(sd_firmware_browser_ui::file_type_hint(sdreadonly::EXTENSION_UFW),
                 "UFW (extension hint)") == 0);
    CHECK(strcmp(sd_firmware_browser_ui::file_type_hint(sdreadonly::EXTENSION_BIN),
                 "BIN (extension hint)") == 0);
    CHECK(sd_firmware_browser_ui::maximum_detail_scroll(2) == 0);
    CHECK(sd_firmware_browser_ui::maximum_detail_scroll(7) == 4);
    sd_firmware_browser_ui::DetailState detail;
    CHECK(sd_firmware_browser_ui::detail_transition(&detail, 7, contextual_ui::INPUT_DOWN) ==
          sd_firmware_browser_ui::DETAIL_EFFECT_REDRAW);
    CHECK(detail.scroll == 1);
    CHECK(sd_firmware_browser_ui::detail_transition(&detail, 7, contextual_ui::INPUT_ACTION_CENTER) ==
          sd_firmware_browser_ui::DETAIL_EFFECT_NONE);
    CHECK(sd_firmware_browser_ui::detail_transition(&detail, 7, contextual_ui::INPUT_ACTION_RIGHT) ==
          sd_firmware_browser_ui::DETAIL_EFFECT_NONE);
    CHECK(sd_firmware_browser_ui::detail_transition(&detail, 7, contextual_ui::INPUT_ACTION_LEFT) ==
          sd_firmware_browser_ui::DETAIL_EFFECT_BACK);
    return true;
}

bool firmware_delete_confirmation_and_scope() {
    using namespace firmware_delete;
    CHECK(strcmp(filename("/fm1/firmware/felucca-1.8.2.fwsc"), "felucca-1.8.2.fwsc") == 0);
    CHECK(filename("/fm1/JamesOS older.FWSC") != nullptr);
    CHECK(filename("/SHRUB-V1.27.fwsc") != nullptr);
    const char *rejected[] = {nullptr, "", "fw.fwsc", "/fm1/../fw.fwsc", "/fm1/firmware/sub/fw.fwsc",
                              "/fm1/backup-001.bin", "/fm1/hub_index.dat", "/fm1/wifi.txt",
                              "/fm1/firmware/fw.fwsc.part", "/fm1/firmware/.hidden.fwsc",
                              "/fm1/firmware/a\\b.fwsc", "//fw.fwsc", "/fm1/firmware/"};
    for (const char *path : rejected) CHECK(filename(path) == nullptr);
    CHECK(decision(contextual_ui::map_key('4'), true) == CANCEL);
    CHECK(decision(contextual_ui::map_key(27), true) == CANCEL);
    CHECK(decision(contextual_ui::map_key('6'), false) == WAIT);
    CHECK(decision(contextual_ui::map_key('6'), true) == REMOVE);
    CHECK(decision(contextual_ui::map_key('\n'), true) == WAIT);
    CHECK(decision(contextual_ui::map_key('5'), true) == WAIT);
    CHECK(!confirmation_actions(false).right);
    CHECK(strcmp(confirmation_actions(true).right, "DELETE") == 0);
    const char *labels[] = {"CANCEL", "DELETE"};
    for (const char *label : labels)
        CHECK(ui_type::text_width(inspector_fonts::Barlow15, label) <= contextual_ui::ACTION_LABEL_MAX_WIDTH);
    CHECK(65 + 2 * inspector_fonts::Barlow15.line_height <= contextual_ui::ACTION_Y);
    CHECK(47 + 3 * inspector_fonts::Barlow15.line_height <= contextual_ui::ACTION_Y);
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, "Scroll to see full filename") <= 224);
    CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18, "Could not delete file") <= 224);
    sd_firmware_browser_ui::DetailState detail;
    CHECK(sd_firmware_browser_ui::detail_transition(&detail, 7, contextual_ui::INPUT_ACTION_RIGHT, true) ==
          sd_firmware_browser_ui::DETAIL_EFFECT_DELETE);
    CHECK(sd_firmware_browser_ui::detail_transition(&detail, 7, contextual_ui::INPUT_SELECT, true) ==
          sd_firmware_browser_ui::DETAIL_EFFECT_NONE);
    CHECK(sd_firmware_browser_ui::detail_transition(&detail, 7, contextual_ui::INPUT_ACTION_RIGHT) ==
          sd_firmware_browser_ui::DETAIL_EFFECT_NONE);
    return true;
}

bool firmware_delete_selected_version_only() {
    struct Storage {
        uint32_t mount = 7;
        bool old_present = true;
        bool new_present = true;
        bool directory = false;
        bool fail = false;
        bool remount_on_match = false;
        unsigned removes = 0;
        uint32_t generation() const { return mount; }
        bool matches(const char *path, uint32_t size) {
            if (remount_on_match) ++mount;
            return !directory && old_present && size == 610286 &&
                   strcmp(path, "/fm1/firmware/felucca-1.8.2.fwsc") == 0;
        }
        bool remove(const char *path) {
            ++removes;
            if (fail || strcmp(path, "/fm1/firmware/felucca-1.8.2.fwsc") != 0) return false;
            old_present = false;
            return true;
        }
    } storage;
    const char *path = "/fm1/firmware/felucca-1.8.2.fwsc";
    CHECK(!firmware_delete::remove_selected(storage, "/fm1/backup-001.bin", 610286, 7));
    CHECK(!firmware_delete::remove_selected(storage, path, 610285, 7));
    CHECK(!firmware_delete::remove_selected(storage, path, 610286, 6));
    storage.directory = true;
    CHECK(!firmware_delete::remove_selected(storage, path, 610286, 7));
    storage.directory = false;
    storage.remount_on_match = true;
    CHECK(!firmware_delete::remove_selected(storage, path, 610286, 7));
    storage.remount_on_match = false;
    CHECK(storage.removes == 0 && storage.old_present && storage.new_present);
    storage.fail = true;
    CHECK(!firmware_delete::remove_selected(storage, path, 610286, 8));
    CHECK(storage.old_present && storage.new_present && storage.removes == 1);
    storage.fail = false;
    CHECK(firmware_delete::remove_selected(storage, path, 610286, 8));
    CHECK(!storage.old_present && storage.new_present && storage.removes == 2);
    CHECK(!firmware_delete::remove_selected(storage, path, 610286, 8));
    CHECK(storage.removes == 2);
    return true;
}

bool sd_favourite_options() {
    using namespace sd_firmware_browser_ui;
    CHECK(option_count(true) == 3 && option_count(false) == 1);
    CHECK(option_action(0, true) == OPTION_DETAILS);
    CHECK(option_action(1, true) == OPTION_FAVOURITE);
    CHECK(option_action(2, true) == OPTION_FILTER);
    CHECK(option_action(0, false) == OPTION_FILTER);
    CHECK(option_action(1, false) == OPTION_CANCEL);
    CHECK(strcmp(option_label(OPTION_FAVOURITE, false, false), "Favourite") == 0);
    CHECK(strcmp(option_label(OPTION_FAVOURITE, true, false), "Unfavourite") == 0);
    CHECK(strcmp(option_label(OPTION_FILTER, false, false), "Favourites Only") == 0);
    CHECK(strcmp(option_label(OPTION_FILTER, false, true), "Show All") == 0);
    for (int starred = 0; starred < 2; ++starred) {
        for (uint8_t row = 0; row < option_count(true); ++row) {
            CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18,
                       option_label(option_action(row, true), starred, starred), 0) <= ROW_WIDTH - 10);
        }
    }
    CHECK(LIST_Y + VISIBLE_ROWS * (ROW_HEIGHT + ROW_GAP) <= contextual_ui::ACTION_Y);
    CHECK(contextual_ui::map_key('f') == contextual_ui::INPUT_NONE);
    return true;
}

bool navigation_never_dispatches() {
    home_ui::State home = home_ui::initial_state(1);
    uint8_t action = 77;
    CHECK(home_ui::transition(&home, home_ui::INPUT_DOWN, &action) == home_ui::EFFECT_REDRAW);
    CHECK(action == 77);
    firmware_source_ui::State source = firmware_source_ui::initial_state();
    CHECK(firmware_source_ui::transition(&source, contextual_ui::INPUT_RIGHT, &action) ==
          firmware_source_ui::EFFECT_REDRAW);
    CHECK(action == 77);
    return true;
}

void run_test(const char *name, bool (*test)()) {
    if (test()) { ++passed; printf("PASS %s\n", name); }
    else { ++failed; printf("FAIL %s\n", name); }
}

}  // namespace

int main() {
    run_test("visual constants fit screen", visual_constants_fit_screen);
    run_test("action labels fit without shrinking", action_labels_fit_without_shrinking);
    run_test("branded header geometry and title fit", branded_header_geometry_and_title_fit);
    run_test("centralized key mapping", centralized_key_mapping);
    run_test("home navigation and actions", home_navigation_and_actions);
    run_test("firmware source navigation and dispatch", firmware_source_navigation_and_dispatch);
    run_test("SD browser scrolls and dispatches", sd_browser_scrolls_and_dispatches);
    run_test("medium typography and wrapping", medium_typography_and_wrapping);
    run_test("file details navigation is read only", file_details_navigation_is_read_only);
    run_test("firmware delete confirmation and scope", firmware_delete_confirmation_and_scope);
    run_test("firmware delete selected version only", firmware_delete_selected_version_only);
    run_test("SD favourite options and geometry", sd_favourite_options);
    run_test("navigation never dispatches", navigation_never_dispatches);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}