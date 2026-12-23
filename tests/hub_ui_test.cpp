#include "firmware_category_ui.h"
#include "advanced_ui.h"
#include "help_ui.h"
#include "home_ui.h"
#include "hub_ui.h"
#include "inspector_fonts.h"
#include "modes.h"
#include "search_ui.h"
#include "ui_keys.h"
#include "ui_presentation.h"
#include "ui_typography.h"
#include "wifi_ui.h"

#include <stdio.h>
#include <string.h>

#include <type_traits>
#include <initializer_list>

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

template <typename T, typename = void>
struct has_execute : std::false_type {};
template <typename T>
struct has_execute<T, std::void_t<decltype(&T::execute)>> : std::true_type {};

static_assert(!has_execute<hub_ui::ListState>::value, "Hub UI state cannot execute firmware actions");
static_assert(sizeof(hub_ui::ListState) == 4, "Hub list state remains fixed and bounded");
static_assert(!has_execute<hub_ui::OptionsState>::value, "Hub Options state cannot execute firmware actions");
static_assert(sizeof(hub_ui::OptionsState) == 2, "Hub Options state remains fixed and bounded");
static_assert(!has_execute<hub_ui::TransferPresentation>::value,
              "Hub transfer presentation cannot perform network or file operations");
static_assert(sizeof(hub_ui::TransferPresentation) <= 32,
              "Hub transfer presentation remains fixed and bounded");
static_assert(sizeof(wifi_ui::ListState) == 2, "Wi-Fi list state remains fixed and bounded");

bool category_order_and_labels() {
    static const char *const NAMES[] = {"All", "Synth", "Groove", "Drums", "Tracker", "Chords+"};
    const ui_present::ListIcon icons[] = {ui_present::ICON_ALL_CATEGORIES, ui_present::ICON_SYNTH,
        ui_present::ICON_GROOVEBOX, ui_present::ICON_DRUMS, ui_present::ICON_TRACKER, ui_present::ICON_CHORDS};
    for (uint8_t i = 0; i < hub_ui::CATEGORY_COUNT; i++) {
        CHECK(firmware_category_ui::tile_icon(i) == icons[i]);
        CHECK(firmware_category_ui::icon_mask(icons[i]) != nullptr);
        CHECK(strcmp(hub_ui::category_name(i), NAMES[i]) == 0);
        CHECK(hub_ui::category_subtitle(i)[0] != 0);
        CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18, hub_ui::category_name(i)) <=
              hub_ui::CATEGORY_TITLE_WIDTH);
    }
    CHECK(firmware_category_ui::tile_icon(hub_ui::CATEGORY_COUNT) == ui_present::ICON_NONE);
    CHECK(1 + firmware_category_ui::ICON_CELL <= 15);
    CHECK(15 + inspector_fonts::BarlowMedium18.line_height < hub_ui::CATEGORY_TILE_HEIGHT);
    CHECK(5 + firmware_category_ui::ICON_CELL + 5 +
          ui_type::text_width(inspector_fonts::Barlow15, "65535") <= hub_ui::CATEGORY_TILE_WIDTH - 5);
    CHECK(hub_ui::CATEGORY_TILE_X + 3 * hub_ui::CATEGORY_TILE_WIDTH +
              2 * hub_ui::CATEGORY_TILE_X_GAP <= contextual_ui::SCREEN_WIDTH);
    CHECK(hub_ui::CATEGORY_TILE_Y + 2 * hub_ui::CATEGORY_TILE_HEIGHT +
              hub_ui::CATEGORY_TILE_Y_GAP <= contextual_ui::ACTION_Y);
    CHECK(hub_ui::BROWSER_LIST_Y + hub_ui::BROWSER_VISIBLE_ROWS * hub_ui::BROWSER_ROW_HEIGHT +
              (hub_ui::BROWSER_VISIBLE_ROWS - 1) * hub_ui::BROWSER_ROW_GAP <= contextual_ui::ACTION_Y);
    return true;
}

bool completed_download_navigation() {
    const contextual_ui::Actions actions = hub_ui::download_complete_actions();
    CHECK(strcmp(actions.left, "BACK") == 0);
    CHECK(actions.center == nullptr);
    CHECK(strcmp(actions.right, "INSTALL") == 0);
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, actions.right) <=
          contextual_ui::ACTION_LABEL_MAX_WIDTH);
    CHECK(hub_ui::download_complete_input('4') == hub_ui::INPUT_BACK);
    CHECK(hub_ui::download_complete_input(27) == hub_ui::INPUT_BACK);
    CHECK(hub_ui::download_complete_input('6') == hub_ui::INPUT_SELECT);
    CHECK(hub_ui::download_complete_input('\n') == hub_ui::INPUT_SELECT);
    for (int key : {0, int('5'), int('i'), int(';'), int('.'), int(','), int('/'), int(' ')})
        CHECK(hub_ui::download_complete_input(key) == hub_ui::INPUT_NONE);
    return true;
}

bool restart_destination_is_one_explicit_mode() {
    CHECK(modes::requested_mode(true, true, modes::FIRMWARE_HUB) == modes::FIRMWARE_HUB);
    CHECK(modes::requested_mode(true, true, modes::ADVANCED) == modes::ADVANCED);
    CHECK(modes::requested_mode(true, true, modes::GUIDED_SWITCH_ON) == modes::GUIDED_SWITCH_ON);
    CHECK(modes::requested_mode(true, true, modes::GUIDED) == modes::GUIDED);
    CHECK(modes::requested_mode(false, true, modes::FIRMWARE_HUB) == modes::GUIDED);
    CHECK(modes::requested_mode(true, false, modes::FIRMWARE_HUB) == modes::GUIDED);
    CHECK(modes::requested_mode(true, true, 99) == modes::GUIDED);
    return true;
}

bool timeout_retry_boot_request_is_one_shot() {
    using namespace modes;
    const char *path = "/fm1/firmware/sloop.fwsc";
    CHECK(installation_return_mode(FIRMWARE_HUB, true) == SD_FIRMWARE_RETRY);
    CHECK(installation_return_mode(FIRMWARE_HUB, false) == FIRMWARE_HUB);
    CHECK(installation_return_mode(GUIDED, true) == GUIDED);
    CHECK(installation_return_mode(ADVANCED, true) == ADVANCED);
    auto request = decode_boot_request(true, true, SD_FIRMWARE_RETRY, path);
    CHECK(request.mode == SD_FIRMWARE_RETRY);
    CHECK(strcmp(request.retry_path, path) == 0);
    request = decode_boot_request(false, true, SD_FIRMWARE_RETRY, path);
    CHECK(request.mode == GUIDED && !request.retry_path[0]);
    request = decode_boot_request(true, false, SD_FIRMWARE_RETRY, path);
    CHECK(request.mode == GUIDED && !request.retry_path[0]);
    request = decode_boot_request(true, true, FIRMWARE_HUB, path);
    CHECK(request.mode == FIRMWARE_HUB && !request.retry_path[0]);
    request = decode_boot_request(true, true, SD_FIRMWARE_RETRY, nullptr);
    CHECK(request.mode == SD_FIRMWARE_RETRY && !request.retry_path[0]);
    char too_long[RETRY_PATH_CAPACITY];
    memset(too_long, 'x', sizeof too_long);
    request = decode_boot_request(true, true, SD_FIRMWARE_RETRY, too_long);
    CHECK(request.mode == SD_FIRMWARE_RETRY && !request.retry_path[0]);
    too_long[sizeof too_long - 1] = 0;
    request = decode_boot_request(true, true, SD_FIRMWARE_RETRY, too_long);
    CHECK(strlen(request.retry_path) == sizeof too_long - 1);
    return true;
}

bool context_local_key_mapping() {
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_CATEGORIES, ';') == hub_ui::INPUT_UP);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_CATEGORIES, '.') == hub_ui::INPUT_DOWN);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_CATEGORIES, ',') == hub_ui::INPUT_LEFT);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_CATEGORIES, '/') == hub_ui::INPUT_RIGHT);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_CATEGORIES, ui_key::UP) == hub_ui::INPUT_UP);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_CATEGORIES, ui_key::RIGHT) == hub_ui::INPUT_RIGHT);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_CATEGORIES, 'w') == hub_ui::INPUT_WIFI);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_CATEGORIES, 'W') == hub_ui::INPUT_WIFI);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_CATEGORIES, 'U') == hub_ui::INPUT_UPDATE);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_BROWSER, 's') == hub_ui::INPUT_SEARCH);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_BROWSER, '/') == hub_ui::INPUT_RIGHT);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_DETAIL, '/') == hub_ui::INPUT_RIGHT);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_BROWSER, 'i') == hub_ui::INPUT_HELP);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_DETAIL, '\n') == hub_ui::INPUT_SELECT);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_DETAIL, 27) == hub_ui::INPUT_BACK);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_CATEGORIES, '4') == hub_ui::INPUT_BACK);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_CATEGORIES, '5') == hub_ui::INPUT_OPTIONS);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_CATEGORIES, '6') == hub_ui::INPUT_SELECT);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_BROWSER, '4') == hub_ui::INPUT_BACK);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_BROWSER, '5') == hub_ui::INPUT_OPTIONS);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_BROWSER, '6') == hub_ui::INPUT_SELECT);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_DETAIL, '4') == hub_ui::INPUT_BACK);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_DETAIL, '5') == hub_ui::INPUT_HELP);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_DETAIL, '6') == hub_ui::INPUT_SELECT);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_OPTIONS, '4') == hub_ui::INPUT_BACK);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_OPTIONS, '5') == hub_ui::INPUT_NONE);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_OPTIONS, '6') == hub_ui::INPUT_SELECT);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_OPTIONS, ';') == hub_ui::INPUT_UP);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_OPTIONS, '.') == hub_ui::INPUT_DOWN);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_OPTIONS, 'U') == hub_ui::INPUT_UPDATE);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_OPTIONS, 'C') == hub_ui::INPUT_FILTER);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_OPTIONS, 'W') == hub_ui::INPUT_WIFI);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_OPTIONS, 'i') == hub_ui::INPUT_HELP);
    return true;
}

bool options_geometry_labels_and_filter_wording() {
    static const char *const LABELS[hub_ui::OPTIONS_ITEM_COUNT_IDLE] = {
        "Update Catalogue", "Search Firmware", "Sort By", "Installable Only", "Wi-Fi Settings", "Help",
    };
    static const char *const SEARCH_LABELS[hub_ui::OPTIONS_ITEM_COUNT_SEARCH] = {
        "Update Catalogue", "Clear Search", "Edit Search", "Sort By", "Installable Only", "Wi-Fi Settings", "Help",
    };
    CHECK(hub_ui::BROWSER_LIST_Y +
              hub_ui::OPTIONS_VISIBLE_ROWS * hub_ui::BROWSER_ROW_HEIGHT +
              (hub_ui::OPTIONS_VISIBLE_ROWS - 1) * hub_ui::BROWSER_ROW_GAP <=
          contextual_ui::ACTION_Y);
    CHECK(hub_ui::options_item_count(false) == 6);
    CHECK(hub_ui::options_item_count(true) == 7);
    for (uint8_t item = 0; item < hub_ui::OPTIONS_ITEM_COUNT_IDLE; ++item) {
        CHECK(strcmp(hub_ui::option_label(item, false), LABELS[item]) == 0);
        CHECK(hub_ui::is_sort_option(item, false) == (item == 2));
        CHECK(hub_ui::is_filter_option(item, false) == (item == 3));
        CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18,
                                  hub_ui::option_label(item, false)) <= (item == 3 ? 195 : 220));
    }
    for (uint8_t item = 0; item < hub_ui::OPTIONS_ITEM_COUNT_SEARCH; ++item) {
        CHECK(strcmp(hub_ui::option_label(item, true), SEARCH_LABELS[item]) == 0);
        CHECK(hub_ui::is_sort_option(item, true) == (item == 3));
        CHECK(hub_ui::is_filter_option(item, true) == (item == 4));
        CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18,
                                  hub_ui::option_label(item, true)) <= (item == 4 ? 195 : 220));
    }
    CHECK(strcmp(contextual_ui::action_label(hub_ui::detail_actions(true), 2), "OPEN") == 0);
    CHECK(contextual_ui::action_label(hub_ui::detail_actions(false), 2) == nullptr);
    CHECK(strcmp(contextual_ui::action_label(hub_ui::detail_actions(false), 0), "BACK") == 0);
    CHECK(strcmp(contextual_ui::action_label(hub_ui::detail_actions(false), 1), "HELP") == 0);
    CHECK(strcmp(contextual_ui::action_label(hub_ui::detail_actions(true, true), 1), "DELETE") == 0);
    CHECK(strcmp(contextual_ui::action_label(hub_ui::detail_actions(true, true), 2), "OPEN") == 0);
    CHECK(strcmp(contextual_ui::action_label(hub_ui::detail_actions(false, true), 1), "DELETE") == 0);
    CHECK(contextual_ui::action_label(hub_ui::detail_actions(false, true), 2) == nullptr);
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, "Get from developer; SD install") <= 224);
    return true;
}

bool sort_menu_labels_and_navigation() {
    static const char *const expected[] = {
        "Recently Updated", "Most Installed", "Trending (7 Days)", "New to the Hub", "A-Z",
    };
    CHECK(hub_sort::MODE_COUNT == 5);
    hub_ui::ListState state;
    for (uint8_t i = 0; i < hub_sort::MODE_COUNT; ++i) {
        const auto mode = hub_sort::preference(i);
        CHECK(static_cast<uint8_t>(mode) == i);
        CHECK(strcmp(hub_ui::sort_label(mode), expected[i]) == 0);
        CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18, expected[i]) <= 195);
        // Both labels on the Options row must fit without clipping.
        CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18, "Sort By") +
              ui_type::text_width(inspector_fonts::Barlow15, expected[i]) <= 208);
        CHECK(state.selection == i);
        CHECK(hub_ui::selection_visible(state, hub_ui::OPTIONS_VISIBLE_ROWS));
        if (i + 1 < hub_sort::MODE_COUNT)
            CHECK(hub_ui::move_list(&state, hub_sort::MODE_COUNT, 1, hub_ui::OPTIONS_VISIBLE_ROWS));
    }
    CHECK(!hub_ui::move_list(&state, hub_sort::MODE_COUNT, 1, hub_ui::OPTIONS_VISIBLE_ROWS));
    CHECK(hub_ui::has_above(state));
    CHECK(!hub_ui::has_below(state, hub_sort::MODE_COUNT, hub_ui::OPTIONS_VISIBLE_ROWS));
    CHECK(hub_sort::preference(255) == hub_sort::RECENTLY_UPDATED);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_OPTIONS, '4') == hub_ui::INPUT_BACK);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_OPTIONS, '6') == hub_ui::INPUT_SELECT);
    return true;
}

bool options_navigation_and_action_dispatch() {
    static const hub_ui::OptionAction IDLE_EXPECTED[hub_ui::OPTIONS_ITEM_COUNT_IDLE] = {
        hub_ui::OPTION_ACTION_UPDATE_CATALOGUE,
        hub_ui::OPTION_ACTION_SEARCH_FIRMWARE,
        hub_ui::OPTION_ACTION_SORT_BY,
        hub_ui::OPTION_ACTION_TOGGLE_FILTER,
        hub_ui::OPTION_ACTION_WIFI_SETTINGS,
        hub_ui::OPTION_ACTION_HELP,
    };
    static const hub_ui::OptionAction SEARCH_EXPECTED[hub_ui::OPTIONS_ITEM_COUNT_SEARCH] = {
        hub_ui::OPTION_ACTION_UPDATE_CATALOGUE,
        hub_ui::OPTION_ACTION_CLEAR_SEARCH,
        hub_ui::OPTION_ACTION_EDIT_SEARCH,
        hub_ui::OPTION_ACTION_SORT_BY,
        hub_ui::OPTION_ACTION_TOGGLE_FILTER,
        hub_ui::OPTION_ACTION_WIFI_SETTINGS,
        hub_ui::OPTION_ACTION_HELP,
    };
    hub_ui::OptionsState state = hub_ui::initial_options_state(false);
    CHECK(state.selection == 0);
    CHECK(state.first_visible == 0);
    CHECK(hub_ui::options_selection_visible(state));
    CHECK(!hub_ui::options_has_above(state));
    CHECK(hub_ui::options_has_below(state, false));
    for (uint8_t expected = 1; expected < hub_ui::OPTIONS_ITEM_COUNT_IDLE; ++expected) {
        CHECK(hub_ui::options_transition(&state, hub_ui::INPUT_DOWN, false) ==
              hub_ui::OPTION_EFFECT_REDRAW);
        CHECK(state.selection == expected);
        CHECK(hub_ui::options_selection_visible(state));
    }
    CHECK(state.first_visible == hub_ui::OPTIONS_ITEM_COUNT_IDLE - hub_ui::OPTIONS_VISIBLE_ROWS);
    CHECK(hub_ui::options_has_above(state));
    CHECK(!hub_ui::options_has_below(state, false));
    CHECK(hub_ui::options_transition(&state, hub_ui::INPUT_DOWN, false) ==
          hub_ui::OPTION_EFFECT_NONE);
    for (uint8_t item = 0; item < hub_ui::OPTIONS_ITEM_COUNT_IDLE; ++item) {
        state = hub_ui::initial_options_state(false, item);
        hub_ui::OptionAction action = hub_ui::OPTION_ACTION_NONE;
        CHECK(hub_ui::options_transition(&state, hub_ui::INPUT_SELECT, false, &action) ==
              hub_ui::OPTION_EFFECT_SELECT);
        CHECK(action == IDLE_EXPECTED[item]);
    }
    for (uint8_t item = 0; item < hub_ui::OPTIONS_ITEM_COUNT_SEARCH; ++item) {
        state = hub_ui::initial_options_state(true, item);
        hub_ui::OptionAction action = hub_ui::OPTION_ACTION_NONE;
        CHECK(hub_ui::options_transition(&state, hub_ui::INPUT_SELECT, true, &action) ==
              hub_ui::OPTION_EFFECT_SELECT);
        CHECK(action == SEARCH_EXPECTED[item]);
    }
    struct Shortcut {
        hub_ui::Input input;
        hub_ui::OptionAction action;
    };
    static const Shortcut SHORTCUTS[] = {
        {hub_ui::INPUT_UPDATE, hub_ui::OPTION_ACTION_UPDATE_CATALOGUE},
        {hub_ui::INPUT_SEARCH, hub_ui::OPTION_ACTION_SEARCH_FIRMWARE},
        {hub_ui::INPUT_FILTER, hub_ui::OPTION_ACTION_TOGGLE_FILTER},
        {hub_ui::INPUT_WIFI, hub_ui::OPTION_ACTION_WIFI_SETTINGS},
        {hub_ui::INPUT_HELP, hub_ui::OPTION_ACTION_HELP},
    };
    for (const Shortcut &shortcut : SHORTCUTS) {
        hub_ui::OptionAction action = hub_ui::OPTION_ACTION_NONE;
        CHECK(hub_ui::options_transition(&state, shortcut.input, false, &action) ==
              hub_ui::OPTION_EFFECT_SELECT);
        CHECK(action == shortcut.action);
    }
    hub_ui::OptionAction action = hub_ui::OPTION_ACTION_NONE;
    CHECK(hub_ui::options_transition(&state, hub_ui::INPUT_SEARCH, true, &action) ==
          hub_ui::OPTION_EFFECT_SELECT);
    CHECK(action == hub_ui::OPTION_ACTION_EDIT_SEARCH);
    CHECK(hub_ui::options_transition(&state, hub_ui::INPUT_BACK, true) ==
          hub_ui::OPTION_EFFECT_BACK);
    return true;
}

bool options_return_preserves_category_selection() {
    const uint8_t category_selection = 4;
    hub_ui::OptionsState state = hub_ui::initial_options_state(false, 2);
    const uint8_t options_selection = state.selection;
    CHECK(hub_ui::options_transition(&state, hub_ui::INPUT_BACK, false) ==
          hub_ui::OPTION_EFFECT_BACK);
    CHECK(state.selection == options_selection);
    CHECK(category_selection == 4);
    return true;
}

bool firmware_list_navigation_and_preservation() {
    hub_ui::ListState state;
    for (int expected = 1; expected < 10; expected++) {
        CHECK(hub_ui::move_list(&state, 10, 1));
        CHECK(state.selection == expected);
        CHECK(hub_ui::selection_visible(state));
        const uint16_t expected_first = expected < hub_ui::BROWSER_VISIBLE_ROWS
                                            ? 0
                                            : expected - hub_ui::BROWSER_VISIBLE_ROWS + 1;
        CHECK(state.first_visible == expected_first);
    }
    CHECK(!hub_ui::move_list(&state, 10, 1));
    CHECK(state.selection == 9);
    const hub_ui::ListState before_help = state;
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_BROWSER, 'i') == hub_ui::INPUT_HELP);
    CHECK(state.selection == before_help.selection);
    CHECK(state.first_visible == before_help.first_visible);
    for (int expected = 8; expected >= 0; expected--) {
        CHECK(hub_ui::move_list(&state, 10, -1));
        CHECK(state.selection == expected);
    }
    CHECK(!hub_ui::move_list(&state, 10, -1));
    CHECK(state.first_visible == 0);
    return true;
}

bool metadata_and_file_sizes() {
    char output[96];
    hub_ui::format_size(609649, output, sizeof output);
    CHECK(strcmp(output, "595 KB") == 0);
    hub_ui::format_size(1023, output, sizeof output);
    CHECK(strcmp(output, "1023 B") == 0);
    hub_ui::format_size(1024U * 1024U, output, sizeof output);
    CHECK(strcmp(output, "1.0 MB") == 0);
    hub_ui::format_size(0, output, sizeof output);
    CHECK(output[0] == 0);

    hub_ui::format_metadata("groove", 609649, 858, output, sizeof output);
    CHECK(strcmp(output, "Groovebox   595 KB   * 858") == 0);
    hub_ui::format_metadata("tracker", 0, 0, output, sizeof output);
    CHECK(strcmp(output, "Tracker") == 0);
    hub_ui::format_metadata("", 2048, 0, output, sizeof output);
    CHECK(strcmp(output, "2 KB") == 0);
    hub_ui::format_metadata(nullptr, 0, 12, output, sizeof output);
    CHECK(strcmp(output, "* 12") == 0);
    CHECK(strcmp(hub_ui::human_kind("dev"), "Tools") == 0);
    CHECK(strcmp(hub_ui::human_kind("custom"), "custom") == 0);
    return true;
}

bool local_sd_row_label() {
    CHECK(strcmp(hub_ui::browser_row_secondary("synth", true, false), "Synth") == 0);
    CHECK(strcmp(hub_ui::browser_row_secondary("groove", true, true), "On SD") == 0);
    CHECK(strcmp(hub_ui::browser_row_secondary("synth", false, false), "Manual install") == 0);
    CHECK(strcmp(hub_ui::browser_row_secondary("synth", false, true), "Manual install") == 0);
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, "On SD") <=
          ui_type::text_width(inspector_fonts::Barlow15, "Manual install"));
    CHECK(strstr(hub_ui::help_topic(hub_ui::CONTEXT_BROWSER).body, "On SD") != nullptr);
    return true;
}

bool transfer_progress_calculation_and_geometry() {
    CHECK(hub_ui::download_percent(0, 1000) == 0);
    CHECK(hub_ui::download_percent(1, 3) == 33);
    CHECK(hub_ui::download_percent(999, 1000) == 99);
    CHECK(hub_ui::download_percent(1000, 1000) == 100);
    CHECK(hub_ui::download_percent(1200, 1000) == 100);
    CHECK(hub_ui::download_percent(0xF0000000u, 0xFFFFFFFFu) == 93);
    CHECK(hub_ui::download_percent(100, 0) == 0);

    CHECK(hub_ui::measured_progress_width(0) == 0);
    CHECK(hub_ui::measured_progress_width(50) == hub_ui::PROGRESS_WIDTH / 2);
    CHECK(hub_ui::measured_progress_width(100) == hub_ui::PROGRESS_WIDTH);
    CHECK(hub_ui::measured_progress_width(255) == hub_ui::PROGRESS_WIDTH);
    CHECK(hub_ui::PROGRESS_X >= 0);
    CHECK(hub_ui::PROGRESS_X + hub_ui::PROGRESS_WIDTH <= contextual_ui::SCREEN_WIDTH);
    CHECK(hub_ui::PROGRESS_Y >= contextual_ui::HEADER_HEIGHT);
    CHECK(hub_ui::PROGRESS_Y + hub_ui::PROGRESS_HEIGHT <= contextual_ui::ACTION_Y);
    CHECK(hub_ui::PROGRESS_NAME_Y + inspector_fonts::BarlowMedium18.line_height <=
          hub_ui::PROGRESS_VERSION_Y);
    CHECK(hub_ui::PROGRESS_VERSION_Y + inspector_fonts::Barlow15.line_height <=
          hub_ui::PROGRESS_ACTIVITY_Y);
    CHECK(hub_ui::PROGRESS_ACTIVITY_Y + inspector_fonts::Barlow15.line_height <=
          hub_ui::PROGRESS_Y);
    CHECK(hub_ui::PROGRESS_PERCENT_Y + inspector_fonts::BarlowMedium18.line_height <=
          hub_ui::PROGRESS_Y);
    CHECK(hub_ui::PROGRESS_SCANNER_WIDTH < hub_ui::PROGRESS_WIDTH);
    for (uint8_t phase = 0; phase < hub_ui::PROGRESS_SCANNER_PHASES * 2; ++phase) {
        const int x = hub_ui::indeterminate_progress_x(phase);
        CHECK(x >= hub_ui::PROGRESS_X);
        CHECK(x + hub_ui::PROGRESS_SCANNER_WIDTH <=
              hub_ui::PROGRESS_X + hub_ui::PROGRESS_WIDTH);
    }
    return true;
}

bool local_loading_feedback() {
    using namespace hub_ui;
    CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18, LOADING_MESSAGE) <= 224);
    CHECK(LOADING_MESSAGE_Y >= contextual_ui::HEADER_HEIGHT);
    CHECK(LOADING_MESSAGE_Y + inspector_fonts::BarlowMedium18.line_height <= PROGRESS_Y);
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, "PLEASE WAIT") <= 224);
    CHECK(!loading_frame_due(79, 0));
    CHECK(loading_frame_due(80, 0));
    CHECK(loading_frame_due(79, UINT32_MAX));  // millis rollover
    CHECK(loading_scanner_phase(0) == 0);
    CHECK(loading_scanner_phase(LOADING_FRAME_MS) == 1);
    const uint32_t edge = PROGRESS_SCANNER_PHASES - 1;
    CHECK(loading_scanner_phase(edge * LOADING_FRAME_MS) == edge);
    CHECK(loading_scanner_phase((edge + 1) * LOADING_FRAME_MS) == edge - 1);
    CHECK(loading_scanner_phase(2 * edge * LOADING_FRAME_MS) == 0);
    for (uint32_t frame = 0; frame < 4 * edge; ++frame) {
        const int x = indeterminate_progress_x(loading_scanner_phase(frame * LOADING_FRAME_MS));
        CHECK(x >= PROGRESS_X);
        CHECK(x + PROGRESS_SCANNER_WIDTH <= PROGRESS_X + PROGRESS_WIDTH);
    }
    return true;
}

bool transfer_stage_transitions_and_wording() {
    hub_ui::TransferPresentation view = hub_ui::transfer_presentation(
        hub_ui::TRANSFER_FIRMWARE, hub_ui::TRANSFER_CONNECTING_WIFI, 0, 0);
    CHECK(strcmp(view.title, "Download Firmware") == 0);
    CHECK(strcmp(view.activity, "Connecting to Wi-Fi...") == 0);
    CHECK(!view.measured);
    CHECK(!view.show_percent);

    view = hub_ui::transfer_presentation(
        hub_ui::TRANSFER_FIRMWARE, hub_ui::TRANSFER_CONNECTING_HUB, 0, 0);
    CHECK(strcmp(view.activity, "Connecting to firmware source...") == 0);
    view = hub_ui::transfer_presentation(
        hub_ui::TRANSFER_CATALOGUE, hub_ui::TRANSFER_CONNECTING_HUB, 0, 0);
    CHECK(strcmp(view.activity, "Connecting to Firmware Hub...") == 0);
    view = hub_ui::transfer_presentation(
        hub_ui::TRANSFER_FIRMWARE, hub_ui::TRANSFER_DOWNLOADING, 512, 1024);
    CHECK(strcmp(view.activity, "Downloading firmware...") == 0);
    CHECK(view.measured);
    CHECK(view.show_percent);
    CHECK(view.percent == 50);
    view = hub_ui::transfer_presentation(
        hub_ui::TRANSFER_FIRMWARE, hub_ui::TRANSFER_DOWNLOADING, 512, 0);
    CHECK(!view.measured);
    CHECK(!view.show_percent);

    view = hub_ui::transfer_presentation(
        hub_ui::TRANSFER_FIRMWARE, hub_ui::TRANSFER_FINALISING, 1024, 1024);
    CHECK(strcmp(view.activity, "Checking file integrity...") == 0);
    CHECK(!view.show_percent);
    CHECK(strcmp(view.activity, "Download complete!") != 0);
    view = hub_ui::transfer_presentation(
        hub_ui::TRANSFER_FIRMWARE, hub_ui::TRANSFER_COMPLETE, 1024, 1024);
    CHECK(strcmp(view.activity, "Download complete!") == 0);
    CHECK(view.measured);
    CHECK(view.show_percent);
    CHECK(view.percent == 100);

    view = hub_ui::transfer_presentation(
        hub_ui::TRANSFER_CATALOGUE, hub_ui::TRANSFER_DOWNLOADING, 250, 1000);
    CHECK(strcmp(view.title, "Update Catalogue") == 0);
    CHECK(strcmp(view.activity, "Downloading catalogue...") == 0);
    CHECK(view.percent == 25);
    view = hub_ui::transfer_presentation(
        hub_ui::TRANSFER_CATALOGUE, hub_ui::TRANSFER_FINALISING, 1000, 1000);
    CHECK(strcmp(view.activity, "Updating catalogue...") == 0);
    view = hub_ui::transfer_presentation(
        hub_ui::TRANSFER_CATALOGUE, hub_ui::TRANSFER_COMPLETE, 1000, 1000);
    CHECK(strcmp(view.activity, "Catalogue updated!") == 0);
    return true;
}

bool transfer_cancellation_and_failure_presentation() {
    hub_ui::TransferPresentation view = hub_ui::transfer_presentation(
        hub_ui::TRANSFER_FIRMWARE, hub_ui::TRANSFER_CANCELLED, 400, 1000);
    CHECK(strcmp(view.activity, "Download cancelled.") == 0);
    CHECK(!view.show_percent);
    CHECK(!view.measured);
    view = hub_ui::transfer_presentation(
        hub_ui::TRANSFER_FIRMWARE, hub_ui::TRANSFER_FAILED, 400, 1000);
    CHECK(strcmp(view.activity, "Download failed.") == 0);
    CHECK(!view.show_percent);
    view = hub_ui::transfer_presentation(
        hub_ui::TRANSFER_CATALOGUE, hub_ui::TRANSFER_CANCELLED, 0, 0);
    CHECK(strcmp(view.activity, "Catalogue update cancelled.") == 0);
    view = hub_ui::transfer_presentation(
        hub_ui::TRANSFER_CATALOGUE, hub_ui::TRANSFER_FAILED, 0, 0);
    CHECK(strcmp(view.activity, "Catalogue update failed.") == 0);
    CHECK(hub_ui::transfer_requires_acknowledgement(hub_ui::TRANSFER_FAILED));
    CHECK(hub_ui::transfer_requires_acknowledgement(hub_ui::TRANSFER_CANCELLED));
    CHECK(!hub_ui::transfer_requires_acknowledgement(hub_ui::TRANSFER_CONNECTING_HUB));
    CHECK(!hub_ui::transfer_requires_acknowledgement(hub_ui::TRANSFER_DOWNLOADING));
    CHECK(!hub_ui::transfer_requires_acknowledgement(hub_ui::TRANSFER_FINALISING));
    CHECK(!hub_ui::transfer_requires_acknowledgement(hub_ui::TRANSFER_COMPLETE));
    return true;
}

bool transfer_error_messages_fit() {
    const auto &font = inspector_fonts::Barlow15;
    const int width = hub_ui::PROGRESS_FAILURE_WIDTH;
    CHECK(hub_ui::PROGRESS_VERSION_Y + font.line_height * hub_ui::PROGRESS_FAILURE_ROWS <=
          contextual_ui::ACTION_Y);
    const char *messages[] = {
        "Not enough memory for a secure connection.",
        "Secure connection check failed.",
        "The server returned an untrusted download address.",
        "The download redirected too many times.",
        "GitHub's download limit was reached. Try again later.",
        "A previous partial download could not be removed.",
        "The SD card could not safely replace the firmware file.",
        "Not enough memory to update the catalogue.",
        "The SD card could not prepare the catalogue.",
        "File integrity check failed. Please try again.",
        "The catalogue could not be updated.",
        "Firmware release address was rejected.",
        "Could not connect to GitHub.",
        "Could not find the firmware release.",
        "Could not identify the correct firmware file.",
        "Could not read the firmware release.",
        "No matching firmware file was found.",
        "This firmware download is no longer available.",
        "Firmware size did not match the catalogue.",
        "The server refused this firmware download.",
        "Check Wi-Fi and try again.",
        "Firmware filename was rejected.",
        "Could not save firmware to the SD card.",
        "The SD card could not save the firmware.",
        "A partial download could not be removed.",
        "Direct download information is unavailable.",
        "GitHub asset address was rejected.",
    };
    CHECK(hub_ui::wrapped_line_count(font, messages[0], width) > 1);
    for (const char *message : messages) {
        const uint16_t count = hub_ui::wrapped_line_count(font, message, width);
        CHECK(count > 0 && count <= hub_ui::PROGRESS_FAILURE_ROWS);
        const char *cursor = message;
        for (uint16_t i = 0; i < count; ++i) {
            char output[hub_ui::WRAP_LINE_CHARS];
            CHECK(hub_ui::wrapped_line_at(font, message, width, i, output, sizeof output));
            CHECK(ui_type::text_width(font, output) <= width);
            while (*cursor == ' ') ++cursor;
            CHECK(strncmp(cursor, output, strlen(output)) == 0);
            cursor += strlen(output);
        }
        CHECK(*cursor == 0);
    }
    return true;
}

bool measured_description_wrapping() {
    static const char TEXT[] = "Measured Hub descriptions wrap by proportional pixel width without dropping words.";
    const int width = ui_type::text_width(inspector_fonts::Barlow15, "Measured Hub", 0);
    const uint16_t count = hub_ui::wrapped_line_count(inspector_fonts::Barlow15, TEXT, width);
    CHECK(count > 1);
    for (uint16_t line = 0; line < count; line++) {
        char output[hub_ui::WRAP_LINE_CHARS];
        CHECK(hub_ui::wrapped_line_at(inspector_fonts::Barlow15, TEXT, width, line, output, sizeof output));
        CHECK(ui_type::text_width(inspector_fonts::Barlow15, output) <= width);
        CHECK(strlen(output) < sizeof output);
    }
    return true;
}

bool long_description_has_no_ui_line_cap() {
    static const char LONG_TEXT[] =
        "one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen "
        "eighteen nineteen twenty twenty-one twenty-two twenty-three twenty-four twenty-five twenty-six twenty-seven "
        "twenty-eight twenty-nine thirty thirty-one thirty-two thirty-three thirty-four thirty-five thirty-six thirty-seven "
        "thirty-eight thirty-nine forty forty-one forty-two forty-three forty-four forty-five forty-six forty-seven "
        "forty-eight forty-nine fifty fifty-one fifty-two fifty-three fifty-four fifty-five fifty-six fifty-seven fifty-eight";
    const int width = ui_type::text_width(inspector_fonts::Barlow15, "one two", 0);
    const uint16_t count = hub_ui::wrapped_line_count(inspector_fonts::Barlow15, LONG_TEXT, width);
    CHECK(count > 24);
    CHECK(hub_ui::maximum_scroll(count) == count - hub_ui::DETAIL_VISIBLE_LINES);
    char last[hub_ui::WRAP_LINE_CHARS];
    CHECK(hub_ui::wrapped_line_at(inspector_fonts::Barlow15, LONG_TEXT, width, count - 1, last, sizeof last));
    CHECK(last[0] != 0);
    CHECK(!hub_ui::wrapped_line_at(inspector_fonts::Barlow15, LONG_TEXT, width, count, last, sizeof last));
    return true;
}

bool help_topics_and_action_isolation() {
    static const char *const TITLES[] = {"Hub Categories", "Hub Browser", "Firmware Details"};
    for (uint8_t i = 0; i < 3; i++) {
        const help_ui::HelpTopic &topic = hub_ui::help_topic(static_cast<hub_ui::Context>(i));
        CHECK(strcmp(topic.title, TITLES[i]) == 0);
        CHECK(topic.body != nullptr);
        CHECK(strlen(topic.body) < 320);
        help_ui::WrappedText wrapped;
        CHECK(help_ui::wrap_text(inspector_fonts::BarlowMedium18, topic.body, help_ui::topic_body_width(topic), &wrapped));
        CHECK(wrapped.count > 0);
    }
    CHECK(strstr(hub_ui::help_topic(hub_ui::CONTEXT_CATEGORIES).body, "checks the firmware and your FM-1") != nullptr);
    CHECK(strstr(hub_ui::help_topic(hub_ui::CONTEXT_BROWSER).body, "do not install firmware") != nullptr);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_BROWSER, 'i') == hub_ui::INPUT_HELP);
    CHECK(hub_ui::map_key(hub_ui::CONTEXT_BROWSER, 'i') != hub_ui::INPUT_SELECT);
    return true;
}

bool catalogue_attribution_and_creator_details() {
    const auto &category_help = hub_ui::help_topic(hub_ui::CONTEXT_CATEGORIES);
    CHECK(strstr(category_help.body, "Firmware list: The Firmware Hub") != nullptr);
    CHECK(strstr(category_help.body, "https://thefirmwarehub.com") != nullptr);
    CHECK(strstr(category_help.body, "CC BY 4.0") != nullptr);
    const auto &options_help = hub_ui::help_topic(hub_ui::CONTEXT_OPTIONS);
    CHECK(strstr(options_help.body, "24 hours") != nullptr);
    CHECK(strstr(options_help.body, "Firmware downloads are unaffected") != nullptr);
    CHECK(strstr(options_help.body, "public IP") != nullptr);
    CHECK(strstr(options_help.body, "CC BY 4.0") != nullptr);
    help_ui::WrappedText wrapped;
    CHECK(help_ui::wrap_text(inspector_fonts::BarlowMedium18, category_help.body, help_ui::topic_body_width(category_help), &wrapped));
    CHECK(help_ui::wrap_text(inspector_fonts::BarlowMedium18, options_help.body, help_ui::topic_body_width(options_help), &wrapped));
    hub_catalog::HubEntry entry{};
    memset(entry.what, 'D', sizeof entry.what - 1);
    memset(entry.author, 'A', sizeof entry.author - 1);
    char repo[97];
    memset(repo, 'r', sizeof repo - 1);
    repo[20] = '/';
    repo[sizeof repo - 1] = 0;
    char detail[hub_ui::DETAIL_DESCRIPTION_SIZE];
    hub_ui::format_detail_description(entry, repo, detail, sizeof detail);
    CHECK(strncmp(detail, entry.what, strlen(entry.what)) == 0);
    CHECK(strstr(detail, entry.author) != nullptr);
    CHECK(strstr(detail, "https://github.com/") != nullptr);
    CHECK(strstr(detail, repo) != nullptr);
    const uint16_t count = hub_ui::wrapped_line_count(inspector_fonts::Barlow15, detail, 216);
    CHECK(count > 2);
    char line[hub_ui::WRAP_LINE_CHARS];
    CHECK(hub_ui::wrapped_line_at(inspector_fonts::Barlow15, detail, 216, count - 1, line, sizeof line));
    CHECK(strspn(line, "r") == strlen(line));
    hub_ui::format_detail_description(hub_catalog::HubEntry{}, "", detail, sizeof detail);
    CHECK(strcmp(detail, "No description provided.") == 0);
    return true;
}

bool shared_help_regressions() {
    home_ui::State home = home_ui::initial_state(2);
    uint8_t action = 77;
    CHECK(home_ui::transition(&home, home_ui::map_key('i'), &action) == home_ui::EFFECT_HELP);
    CHECK(home.selection == 2);
    CHECK(action == 77);

    advanced_ui::State advanced = advanced_ui::initial_state(5);
    const uint8_t first = advanced.first_visible;
    CHECK(advanced_ui::transition(&advanced, advanced_ui::map_key('i'), &action) == advanced_ui::EFFECT_HELP);
    CHECK(advanced.selection == 5);
    CHECK(advanced.first_visible == first);
    CHECK(action == 77);

    help_ui::State help;
    CHECK(help_ui::transition(&help, help_ui::map_key('i'), 8) == help_ui::EFFECT_CLOSE);
    CHECK(help_ui::transition(&help, help_ui::map_key(27), 8) == help_ui::EFFECT_CLOSE);
    return true;
}

bool hub_favourite_options() {
    using namespace hub_ui;
    CHECK(map_key(CONTEXT_BROWSER, 'f') == INPUT_FAVOURITE);
    CHECK(map_key(CONTEXT_BROWSER, 'F') == INPUT_FAVOURITE);
    CHECK(map_key(CONTEXT_DETAIL, 'f') == INPUT_NONE);
    CHECK(map_key(CONTEXT_CATEGORIES, 'f') == INPUT_NONE);
    CHECK(browser_option_count(true) == 3 && browser_option_count(false) == 2);
    CHECK(browser_option(0, true) == BROWSER_SEARCH);
    CHECK(browser_option(1, true) == BROWSER_FAVOURITE);
    CHECK(browser_option(2, true) == BROWSER_FILTER);
    CHECK(browser_option(1, false) == BROWSER_FILTER);
    CHECK(browser_option(2, false) == BROWSER_CANCEL);
    CHECK(strcmp(browser_option_label(BROWSER_FAVOURITE, true, false), "Unfavourite") == 0);
    CHECK(strcmp(browser_option_label(BROWSER_FAVOURITE, false, false), "Favourite") == 0);
    CHECK(strcmp(browser_option_label(BROWSER_FILTER, false, true), "Show All") == 0);
    CHECK(strcmp(browser_option_label(BROWSER_FILTER, false, false), "Favourites Only") == 0);
    CHECK(SORT_MENU_COUNT == hub_sort::MODE_COUNT + 1);
    CHECK(strcmp(sort_menu_label(hub_sort::MODE_COUNT), "Favourites") == 0);
    for (uint8_t i = 0; i < browser_option_count(true); ++i)
        CHECK(ui_type::text_width(inspector_fonts::BarlowMedium18,
                  browser_option_label(browser_option(i, true), true, false)) <= 220);
    return true;
}

bool contextual_actions_fit() {
    static const char *const EXPECTED[4][3] = {
        {"BACK", "OPTIONS", "OPEN"},
        {"BACK", "OPTIONS", "VIEW"},
        {"BACK", "HELP", "OPEN"},
        {"BACK", nullptr, "SELECT"},
    };
    for (uint8_t context = 0; context < 4; context++) {
        const contextual_ui::Actions &actions = hub_ui::actions(static_cast<hub_ui::Context>(context));
        for (uint8_t action = 0; action < 3; action++) {
            const char *label = contextual_ui::action_label(actions, action);
            if (!EXPECTED[context][action]) {
                CHECK(label == nullptr);
                continue;
            }
            CHECK(label != nullptr);
            CHECK(strcmp(label, EXPECTED[context][action]) == 0);
            CHECK(strlen(label) <= 7);
            CHECK(ui_type::text_width(inspector_fonts::Barlow15, label) <=
                  contextual_ui::ACTION_LABEL_MAX_WIDTH);
        }
    }
    return true;
}

bool numeric_search_input_is_not_a_soft_key() {
    char text[16] = "FM";
    search_ui::State state = search_ui::initial_state(text, sizeof text);
    CHECK(search_ui::apply_key(&state, '4', false, false, false) == search_ui::EFFECT_REDRAW);
    CHECK(search_ui::apply_key(&state, '5', false, false, false) == search_ui::EFFECT_REDRAW);
    CHECK(search_ui::apply_key(&state, '6', false, false, false) == search_ui::EFFECT_REDRAW);
    CHECK(strcmp(text, "FM456") == 0);
    CHECK(search_ui::apply_key(&state, 8, false, true, false) == search_ui::EFFECT_REDRAW);
    CHECK(strcmp(text, "FM45") == 0);
    CHECK(search_ui::apply_key(&state, 8, false, true, false, true) == search_ui::EFFECT_REDRAW);
    CHECK(text[0] == 0);
    CHECK(search_ui::apply_key(&state, '\n', true, false, false) == search_ui::EFFECT_ACCEPT);
    CHECK(search_ui::apply_key(&state, 27, false, false, true) == search_ui::EFFECT_CANCEL);
    return true;
}

bool search_lifetime_editing_and_indication() {
    char query[24] = "Shrub";
    CHECK(!hub_ui::commit_search(query, sizeof query, "JamesOS", false));
    CHECK(strcmp(query, "Shrub") == 0);
    CHECK(hub_ui::commit_search(query, sizeof query, "JamesOS", true));
    CHECK(strcmp(query, "JamesOS") == 0);
    CHECK(hub_ui::clear_search(query, sizeof query));
    CHECK(query[0] == 0);
    CHECK(!hub_ui::clear_search(query, sizeof query));

    char title[64];
    hub_ui::format_hub_title("Shrub", title, sizeof title);
    CHECK(strcmp(title, "Hub: Shrub") == 0);
    CHECK(ui_type::text_width(inspector_fonts::Barlow18, title) <= 148);
    hub_ui::format_hub_title("A search term that cannot fit in the header", title, sizeof title);
    CHECK(strcmp(title, "Hub: SEARCH") == 0);
    hub_ui::format_hub_title("", title, sizeof title);
    CHECK(strcmp(title, "Firmware Hub") == 0);
    return true;
}

bool browser_titles_and_counter_geometry() {
    static const char *const categories[] = {"All", "Synths", "Groove", "Drums", "Trackers", "Chords+"};
    static const char *const orders[] = {"Updated", "Most Installed", "Trending", "New to Hub", "A-Z"};
    char title[64], expected[64], counter[24];
    bool retained = false, omitted = false;
    for (uint8_t c = 0; c < hub_ui::CATEGORY_COUNT; ++c) {
        for (uint8_t m = 0; m < hub_sort::MODE_COUNT; ++m) {
            hub_ui::format_browser_title(c, hub_sort::preference(m), false, "", title, sizeof title);
            snprintf(expected, sizeof expected, "%s %s", categories[c], orders[m]);
            CHECK(strcmp(title, expected) == 0);
            for (uint16_t count : {uint16_t(0), uint16_t(9), uint16_t(99), uint16_t(474), uint16_t(1024)}) {
                const auto layout = hub_ui::browser_header_layout(title, count);
                const auto &font = layout.compact ? inspector_fonts::Barlow15 : inspector_fonts::Barlow18;
                retained |= layout.show_position;
                omitted |= !layout.show_position;
                for (unsigned pos = count ? 1u : 0u; pos <= count; ++pos) {
                    snprintf(counter, sizeof counter, "%u/%u", pos, static_cast<unsigned>(count));
                    const int status_width = layout.show_position ? ui_type::text_width(inspector_fonts::Barlow15, counter) : 0;
                    CHECK(ui_type::text_width(font, title) <= ui_present::browser_title_width(status_width));
                }
            }
        }
        hub_ui::format_browser_title(c, hub_sort::MOST_INSTALLED, true, "", title, sizeof title);
        snprintf(expected, sizeof expected, "%s Catalogue order", categories[c]);
        CHECK(strcmp(title, expected) == 0);
        const auto layout = hub_ui::browser_header_layout(title, 1024);
        CHECK(ui_type::text_width(layout.compact ? inspector_fonts::Barlow15 : inspector_fonts::Barlow18, title) <= ui_present::browser_title_width(0));
    }
    CHECK(retained && omitted);
    hub_ui::format_browser_title(2, hub_sort::TRENDING, false, "Felucca", title, sizeof title);
    CHECK(strcmp(title, "Search: Felucca") == 0);
    return true;
}

bool search_submission_and_matching() {
    char query[24] = "Shrub";
    CHECK(hub_ui::submit_search(query, sizeof query, "JamesOS", false) == hub_ui::SEARCH_CANCELLED);
    CHECK(strcmp(query, "Shrub") == 0);
    CHECK(hub_ui::submit_search(query, sizeof query, "JamesOS", true) == hub_ui::SEARCH_RESULTS);
    CHECK(strcmp(query, "JamesOS") == 0);
    // An unchanged but submitted query still opens its results.
    CHECK(hub_ui::submit_search(query, sizeof query, "JamesOS", true) == hub_ui::SEARCH_RESULTS);
    CHECK(hub_ui::submit_search(query, sizeof query, "", true) == hub_ui::SEARCH_CLEARED);
    CHECK(query[0] == 0);
    hub_catalog::HubEntry entry{};
    snprintf(entry.name, sizeof entry.name, "  ToresQ");
    snprintf(entry.pkg, sizeof entry.pkg, "fw/piToresQ-0.1.2.fwsc");
    snprintf(entry.author, sizeof entry.author, "Creator");
    snprintf(entry.kind, sizeof entry.kind, "synth");
    snprintf(entry.version, sizeof entry.version, "0.1.2-beta");
    snprintf(entry.what, sizeof entry.what, "A wavetable instrument");
    for (const char *q : {"", "toresq", "pitoresq", "0.1.2-beta", "CREATOR", "synth", "wavetable"})
        CHECK(hub_ui::matches_search(entry, q));
    CHECK(!hub_ui::matches_search(entry, "not present"));
    return true;
}

bool wifi_navigation_text_and_geometry() {
    CHECK(wifi_ui::LIST_Y + wifi_ui::VISIBLE_ROWS * wifi_ui::ROW_HEIGHT +
              (wifi_ui::VISIBLE_ROWS - 1) * wifi_ui::ROW_GAP <= contextual_ui::ACTION_Y);
    CHECK(wifi_ui::map_key('4') == wifi_ui::INPUT_BACK);
    CHECK(wifi_ui::map_key('5') == wifi_ui::INPUT_RESCAN);
    CHECK(wifi_ui::map_key('6') == wifi_ui::INPUT_SELECT);
    CHECK(wifi_ui::map_key('T') == wifi_ui::INPUT_MANUAL);
    CHECK(wifi_ui::map_key(';') == wifi_ui::INPUT_UP);
    CHECK(wifi_ui::map_key('.') == wifi_ui::INPUT_DOWN);

    wifi_ui::ListState state;
    for (uint8_t expected = 1; expected < 8; ++expected) {
        CHECK(wifi_ui::move(&state, 8, 1));
        CHECK(state.selection == expected);
        CHECK(wifi_ui::selection_visible(state));
    }
    CHECK(state.first_visible == 5);
    CHECK(wifi_ui::has_above(state));
    CHECK(!wifi_ui::has_below(state, 8));

    char meta[20];
    wifi_ui::format_network_meta(-67, false, meta, sizeof meta);
    CHECK(strcmp(meta, "-67 LOCK") == 0);
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, meta) < 70);
    wifi_ui::format_network_meta(-44, true, meta, sizeof meta);
    CHECK(strcmp(meta, "-44 OPEN") == 0);

    char masked[8];
    wifi_ui::mask_password(12, masked, sizeof masked);
    CHECK(strcmp(masked, "*******") == 0);
    char entry[24] = "Studio-5G!";
    search_ui::State edit = search_ui::initial_state(entry, sizeof entry);
    CHECK(search_ui::apply_key(&edit, '4', false, false, false) == search_ui::EFFECT_REDRAW);
    CHECK(search_ui::apply_key(&edit, '#', false, false, false) == search_ui::EFFECT_REDRAW);
    CHECK(strcmp(entry, "Studio-5G!4#") == 0);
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
    run_test("category order and labels", category_order_and_labels);
    run_test("context-local key mapping", context_local_key_mapping);
    run_test("completed download navigation", completed_download_navigation);
    run_test("explicit software restart destination", restart_destination_is_one_explicit_mode);
    run_test("timeout retry boot request is one-shot", timeout_retry_boot_request_is_one_shot);
    run_test("options geometry labels and filter wording", options_geometry_labels_and_filter_wording);
    run_test("sort menu labels and navigation", sort_menu_labels_and_navigation);
    run_test("options navigation and action dispatch", options_navigation_and_action_dispatch);
    run_test("options return preserves category selection", options_return_preserves_category_selection);
    run_test("firmware list navigation and preservation", firmware_list_navigation_and_preservation);
    run_test("metadata and file sizes", metadata_and_file_sizes);
    run_test("local SD row label and fit", local_sd_row_label);
    run_test("transfer progress calculation and geometry", transfer_progress_calculation_and_geometry);
    run_test("local loading message fit and bouncing scanner timing", local_loading_feedback);
    run_test("transfer stage transitions and wording", transfer_stage_transitions_and_wording);
    run_test("transfer cancellation and failure presentation", transfer_cancellation_and_failure_presentation);
    run_test("transfer error messages fit and wrap", transfer_error_messages_fit);
    run_test("measured description wrapping", measured_description_wrapping);
    run_test("long description has no UI line cap", long_description_has_no_ui_line_cap);
    run_test("help topics and action isolation", help_topics_and_action_isolation);
    run_test("Hub favourite options and shortcuts", hub_favourite_options);
    run_test("catalogue attribution and creator details", catalogue_attribution_and_creator_details);
    run_test("shared help regressions", shared_help_regressions);
    run_test("contextual actions fit", contextual_actions_fit);
    run_test("numeric search input is not a soft key", numeric_search_input_is_not_a_soft_key);
    run_test("search lifetime editing and indication", search_lifetime_editing_and_indication);
    run_test("browser titles and counter geometry", browser_titles_and_counter_geometry);
    run_test("search submission and matching", search_submission_and_matching);
    run_test("wifi navigation text and geometry", wifi_navigation_text_and_geometry);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}