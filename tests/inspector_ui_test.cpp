#include "inspector_ui.h"
#include "inspector_fonts.h"
#include "ui_keys.h"
#include "ui_typography.h"

#include <stdio.h>
#include <string.h>

#include <type_traits>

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

template <typename T, typename = void>
struct has_flash : std::false_type {};
template <typename T>
struct has_flash<T, std::void_t<decltype(&T::flash)>> : std::true_type {};

static_assert(!has_execute<inspector_ui::State>::value, "Inspector state cannot execute actions");
static_assert(!has_flash<inspector_ui::State>::value, "Inspector state cannot flash firmware");
static_assert(inspector_ui::executable_action_count() == 0, "Inspector exposes no executable actions");

bool initial_section() {
    inspector_ui::State state = inspector_ui::initial_state();
    CHECK(state.view == inspector_ui::VIEW_ENTRY);
    CHECK(state.section == inspector_ui::SECTION_FILE);
    CHECK(state.entry_selection == 0);
    return true;
}

bool left_right_navigation() {
    inspector_ui::State state = inspector_ui::initial_state();
    state.view = inspector_ui::VIEW_DEMO;
    CHECK(inspector_ui::transition(&state, inspector_ui::INPUT_RIGHT) == inspector_ui::EFFECT_REDRAW);
    CHECK(state.section == inspector_ui::SECTION_IDENTITY);
    inspector_ui::transition(&state, inspector_ui::INPUT_LEFT);
    CHECK(state.section == inspector_ui::SECTION_FILE);
    inspector_ui::transition(&state, inspector_ui::INPUT_LEFT);
    CHECK(state.section == inspector_ui::SECTION_SAFETY);
    return true;
}

bool up_down_navigation_and_bounds() {
    inspector_ui::State state = inspector_ui::initial_state();
    CHECK(inspector_ui::transition(&state, inspector_ui::INPUT_UP) == inspector_ui::EFFECT_NONE);
    inspector_ui::transition(&state, inspector_ui::INPUT_DOWN);
    inspector_ui::transition(&state, inspector_ui::INPUT_DOWN);
    CHECK(state.entry_selection == 2);
    CHECK(inspector_ui::transition(&state, inspector_ui::INPUT_DOWN) == inspector_ui::EFFECT_NONE);

    state.view = inspector_ui::VIEW_DEMO;
    state.section = inspector_ui::SECTION_PARTS;
    inspector_ui::transition(&state, inspector_ui::INPUT_DOWN);
    CHECK(state.section_selection[inspector_ui::SECTION_PARTS] == 1);
    CHECK(inspector_ui::transition(&state, inspector_ui::INPUT_DOWN) == inspector_ui::EFFECT_NONE);

    state.section = static_cast<inspector_ui::Section>(99);
    state.entry_selection = 99;
    state.section_selection[inspector_ui::SECTION_FILE] = 99;
    inspector_ui::transition(&state, inspector_ui::INPUT_NONE);
    CHECK(state.section == inspector_ui::SECTION_FILE);
    CHECK(state.entry_selection == inspector_ui::ENTRY_ITEM_COUNT - 1);
    CHECK(state.section_selection[inspector_ui::SECTION_FILE] == 3);
    return true;
}

bool physical_arrow_mapping() {
    CHECK(ui_key::normalize_cardputer_arrow(true, ';') == ui_key::UP);
    CHECK(ui_key::normalize_cardputer_arrow(true, ',') == ui_key::LEFT);
    CHECK(ui_key::normalize_cardputer_arrow(true, '.') == ui_key::DOWN);
    CHECK(ui_key::normalize_cardputer_arrow(true, '/') == ui_key::RIGHT);
    CHECK(ui_key::normalize_cardputer_arrow(false, ';') == 0);
    CHECK(ui_key::normalize_cardputer_arrow(true, 'j') == 0);
    CHECK(inspector_ui::map_key(ui_key::UP) == inspector_ui::INPUT_UP);
    CHECK(inspector_ui::map_key(ui_key::DOWN) == inspector_ui::INPUT_DOWN);
    CHECK(inspector_ui::map_key(ui_key::LEFT) == inspector_ui::INPUT_LEFT);
    CHECK(inspector_ui::map_key(ui_key::RIGHT) == inspector_ui::INPUT_RIGHT);
    CHECK(inspector_ui::map_key(';') == inspector_ui::INPUT_UP);
    CHECK(inspector_ui::map_key('.') == inspector_ui::INPUT_DOWN);
    CHECK(inspector_ui::map_key(',') == inspector_ui::INPUT_LEFT);
    CHECK(inspector_ui::map_key('/') == inspector_ui::INPUT_RIGHT);
    CHECK(inspector_ui::map_key('\n') == inspector_ui::INPUT_ENTER);
    CHECK(inspector_ui::map_key(27) == inspector_ui::INPUT_ESCAPE);
    CHECK(inspector_ui::map_key('j') == inspector_ui::INPUT_DOWN);
    CHECK(inspector_ui::map_key('k') == inspector_ui::INPUT_UP);
    CHECK(inspector_ui::map_key('x') == inspector_ui::INPUT_NONE);
    return true;
}

bool direct_punctuation_navigation_bounds() {
    inspector_ui::State state = inspector_ui::initial_state();
    CHECK(inspector_ui::transition(&state, inspector_ui::map_key(';')) == inspector_ui::EFFECT_NONE);
    CHECK(state.entry_selection == 0);
    CHECK(inspector_ui::transition(&state, inspector_ui::map_key('.')) == inspector_ui::EFFECT_REDRAW);
    CHECK(state.entry_selection == 1);

    state.view = inspector_ui::VIEW_DEMO;
    state.section = inspector_ui::SECTION_FILE;
    state.section_selection[inspector_ui::SECTION_FILE] = 0;
    CHECK(inspector_ui::transition(&state, inspector_ui::map_key(',')) == inspector_ui::EFFECT_REDRAW);
    CHECK(state.section == inspector_ui::SECTION_SAFETY);
    CHECK(inspector_ui::transition(&state, inspector_ui::map_key('/')) == inspector_ui::EFFECT_REDRAW);
    CHECK(state.section == inspector_ui::SECTION_FILE);
    CHECK(inspector_ui::transition(&state, inspector_ui::map_key(';')) == inspector_ui::EFFECT_NONE);
    CHECK(inspector_ui::transition(&state, inspector_ui::map_key('.')) == inspector_ui::EFFECT_REDRAW);
    CHECK(state.section_selection[inspector_ui::SECTION_FILE] == 1);
    return true;
}

bool font_lookup_and_measurement() {
    const ui_type::Glyph *upper_a = ui_type::glyph(inspector_fonts::Barlow15, 'A');
    const ui_type::Glyph *lower_i = ui_type::glyph(inspector_fonts::Barlow15, 'i');
    CHECK(upper_a != nullptr);
    CHECK(lower_i != nullptr);
    CHECK(upper_a->advance > lower_i->advance);
    CHECK(ui_type::glyph(inspector_fonts::Barlow15, '\n') == nullptr);
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, "A", 0) == upper_a->advance);
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, "AA", 1) >= upper_a->advance * 2);
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, "AV", 0) <=
          ui_type::text_width(inspector_fonts::Barlow15, "A", 0) +
              ui_type::text_width(inspector_fonts::Barlow15, "V", 0));
    CHECK(inspector_fonts::Barlow15.line_height == 18);
    CHECK(inspector_fonts::Barlow18.line_height == 22);
    return true;
}

int glyph_region_coverage(const ui_type::Font &font, char character, int x0, int y0, int x1, int y1) {
    const ui_type::Glyph *item = ui_type::glyph(font, character);
    if (!item) return 0;
    int coverage = 0;
    for (int y = y0; y < y1 && y < item->height; ++y) {
        for (int x = x0; x < x1 && x < item->width; ++x) {
            if (x < 0 || y < 0) continue;
            const uint32_t pixel = static_cast<uint32_t>(y) * item->width + x;
            const uint8_t packed = font.bitmap[item->bitmap_offset + pixel / 2];
            coverage += pixel & 1 ? packed & 0x0F : packed >> 4;
        }
    }
    return coverage;
}

bool upright_asymmetric_glyphs(const ui_type::Font &font, const char *name) {
    const ui_type::Glyph *f = ui_type::glyph(font, 'F');
    const ui_type::Glyph *p = ui_type::glyph(font, 'P');
    const ui_type::Glyph *l = ui_type::glyph(font, 'L');
    CHECK(f != nullptr);
    CHECK(p != nullptr);
    CHECK(l != nullptr);

    const int f_upper = glyph_region_coverage(font, 'F', 2, 0, f->width, (f->height + 1) / 2);
    const int f_lower = glyph_region_coverage(font, 'F', 2, (f->height + 1) / 2, f->width, f->height);
    const int p_upper = glyph_region_coverage(font, 'P', 2, 0, p->width, (p->height + 1) / 2);
    const int p_lower = glyph_region_coverage(font, 'P', 2, (p->height + 1) / 2, p->width, p->height);
    const int l_top = glyph_region_coverage(font, 'L', 2, 0, l->width, 3);
    const int l_bottom = glyph_region_coverage(font, 'L', 2, l->height - 3, l->width, l->height);
    if (f_upper <= f_lower || p_upper <= p_lower || l_bottom <= l_top) {
        fprintf(stderr,
                "orientation diagnostic: font=%s F(right upper/lower)=%d/%d P(right upper/lower)=%d/%d "
                "L(right top/bottom)=%d/%d\n",
                name, f_upper, f_lower, p_upper, p_lower, l_top, l_bottom);
        return false;
    }
    return true;
}

bool font_bitmap_orientation() {
    CHECK(upright_asymmetric_glyphs(inspector_fonts::Barlow15, "Barlow15"));
    CHECK(upright_asymmetric_glyphs(inspector_fonts::Barlow18, "Barlow18"));
    return true;
}

bool rgb565_alpha_blending() {
    CHECK(ui_type::blend_rgb565(0xFFFF, 0x0000, 0) == 0x0000);
    CHECK(ui_type::blend_rgb565(0xFFFF, 0x0000, 15) == 0xFFFF);
    const uint16_t midpoint = ui_type::blend_rgb565(0xFFFF, 0x0000, 8);
    CHECK(midpoint != 0x0000);
    CHECK(midpoint != 0xFFFF);
    return true;
}

struct PixelCapture {
    int writes = 0;
    bool outside_clip = false;
    bool outside_surface = false;
    ui_type::Rect clip{};
    int16_t surface_width = 0;
    int16_t surface_height = 0;
};

void capture_pixel(void *context, int16_t x, int16_t y, uint16_t) {
    PixelCapture *capture = static_cast<PixelCapture *>(context);
    capture->writes++;
    if (x < capture->clip.x || y < capture->clip.y || x >= capture->clip.x + capture->clip.width ||
        y >= capture->clip.y + capture->clip.height) {
        capture->outside_clip = true;
    }
    if (x < 0 || y < 0 || x >= capture->surface_width || y >= capture->surface_height) capture->outside_surface = true;
}

bool renderer_clipping() {
    static constexpr int16_t SURFACE_W = 16;
    static constexpr int16_t SURFACE_H = 16;
    static constexpr int16_t TEXT_X = 0;
    static constexpr int16_t TEXT_Y = 0;
    static constexpr ui_type::Rect FULL_CLIP = {0, 0, SURFACE_W, SURFACE_H};
    static constexpr ui_type::Rect PARTIAL_CLIP = {3, 2, 8, 9};
    const ui_type::Glyph *glyph = ui_type::glyph(inspector_fonts::Barlow15, 'A');
    CHECK(glyph != nullptr);

    const int glyph_x = TEXT_X + glyph->x_offset;
    const int glyph_y = TEXT_Y + inspector_fonts::Barlow15.ascent + glyph->y_offset;
    int expected_full = 0;
    int expected_clipped = 0;
    for (uint8_t row = 0; row < glyph->height; ++row) {
        for (uint8_t column = 0; column < glyph->width; ++column) {
            const uint32_t pixel = static_cast<uint32_t>(row) * glyph->width + column;
            const uint8_t packed = inspector_fonts::Barlow15.bitmap[glyph->bitmap_offset + pixel / 2];
            const uint8_t coverage = pixel & 1 ? packed & 0x0F : packed >> 4;
            if (!coverage) continue;
            const int px = glyph_x + column;
            const int py = glyph_y + row;
            const bool inside_surface = px >= 0 && py >= 0 && px < SURFACE_W && py < SURFACE_H;
            const bool inside_partial = px >= PARTIAL_CLIP.x && py >= PARTIAL_CLIP.y &&
                                        px < PARTIAL_CLIP.x + PARTIAL_CLIP.width &&
                                        py < PARTIAL_CLIP.y + PARTIAL_CLIP.height;
            if (inside_surface) ++expected_full;
            if (inside_surface && inside_partial) ++expected_clipped;
        }
    }

    PixelCapture full = {0, false, false, FULL_CLIP, SURFACE_W, SURFACE_H};
    const ui_type::Surface full_surface = {SURFACE_W, SURFACE_H, &full, capture_pixel};
    ui_type::draw_text(full_surface, FULL_CLIP, inspector_fonts::Barlow15, TEXT_X, TEXT_Y, "A", 0xFFFF, 0x0000, 0);

    PixelCapture clipped = {0, false, false, PARTIAL_CLIP, SURFACE_W, SURFACE_H};
    const ui_type::Surface clipped_surface = {SURFACE_W, SURFACE_H, &clipped, capture_pixel};
    ui_type::draw_text(clipped_surface, PARTIAL_CLIP, inspector_fonts::Barlow15, TEXT_X, TEXT_Y, "A", 0xFFFF, 0x0000,
                       0);

    if (expected_full <= 0 || expected_clipped <= 0 || expected_clipped >= expected_full ||
        full.writes != expected_full || clipped.writes != expected_clipped || full.outside_clip || full.outside_surface ||
        clipped.outside_clip || clipped.outside_surface) {
        fprintf(stderr,
                "clipping diagnostic: glyph=A box=(%d,%d %ux%u) origin=(%d,%d) ascent=%u "
                "clip=(%d,%d %dx%d) surface=%dx%d expected_full=%d expected_clipped=%d "
                "full_writes=%d clipped_writes=%d "
                "full_outside_clip=%d full_outside_surface=%d clipped_outside_clip=%d clipped_outside_surface=%d\n",
                glyph_x, glyph_y, glyph->width, glyph->height, TEXT_X, TEXT_Y, inspector_fonts::Barlow15.ascent,
                PARTIAL_CLIP.x, PARTIAL_CLIP.y, PARTIAL_CLIP.width, PARTIAL_CLIP.height, SURFACE_W, SURFACE_H,
                expected_full, expected_clipped, full.writes, clipped.writes, full.outside_clip, full.outside_surface,
                clipped.outside_clip, clipped.outside_surface);
        return false;
    }
    return true;
}

bool measured_ellipsis() {
    char output[24];
    const int limit = ui_type::text_width(inspector_fonts::Barlow15, "TEST...", 0);
    CHECK(ui_type::ellipsize(inspector_fonts::Barlow15, "TEST_PACKAGE.fwsc", limit, output, sizeof output, 0));
    CHECK(strlen(output) >= 3);
    CHECK(strcmp(output + strlen(output) - 3, "...") == 0);
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, output, 0) <= limit);
    char short_output[16];
    CHECK(!ui_type::ellipsize(inspector_fonts::Barlow15, "FWSC", 200, short_output, sizeof short_output, 0));
    CHECK(strcmp(short_output, "FWSC") == 0);
    char bounded_output[8];
    CHECK(ui_type::ellipsize(inspector_fonts::Barlow15, "A_VERY_LONG_IDENTIFIER", 200, bounded_output,
                             sizeof bounded_output, 0));
    CHECK(strlen(bounded_output) < sizeof bounded_output);
    CHECK(strcmp(bounded_output + strlen(bounded_output) - 3, "...") == 0);
    return true;
}

bool inspector_text_fits_screen() {
    CHECK(ui_type::text_width(inspector_fonts::Barlow18, "Firmware Inspector", 0) <= 150);
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, ";UP .DOWN ENTER ESC", 0) <= 228);
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, ";UP .DOWN ,LEFT /RIGHT ENTER ESC", 0) <= 228);
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, ";UP .DOWN SCROLL ESC", 0) <= 228);
    CHECK(ui_type::text_width(inspector_fonts::Barlow15, "UNVERIFIED COMPONENTS", 1) <= 220);
    return true;
}

bool enter_detail_and_esc_return() {
    inspector_ui::State state = inspector_ui::initial_state();
    state.entry_selection = 1;
    inspector_ui::transition(&state, inspector_ui::INPUT_ENTER);
    CHECK(state.view == inspector_ui::VIEW_DEMO);
    inspector_ui::transition(&state, inspector_ui::INPUT_ENTER);
    CHECK(state.view == inspector_ui::VIEW_DETAIL);
    CHECK(state.detail == inspector_ui::DETAIL_FILE);
    inspector_ui::transition(&state, inspector_ui::INPUT_ESCAPE);
    CHECK(state.view == inspector_ui::VIEW_DEMO);
    inspector_ui::transition(&state, inspector_ui::INPUT_ESCAPE);
    CHECK(state.view == inspector_ui::VIEW_ENTRY);
    CHECK(inspector_ui::transition(&state, inspector_ui::INPUT_ESCAPE) == inspector_ui::EFFECT_EXIT);
    return true;
}

bool section_selection_is_preserved() {
    inspector_ui::State state = inspector_ui::initial_state();
    state.view = inspector_ui::VIEW_DEMO;
    inspector_ui::transition(&state, inspector_ui::INPUT_DOWN);
    inspector_ui::transition(&state, inspector_ui::INPUT_RIGHT);
    inspector_ui::transition(&state, inspector_ui::INPUT_DOWN);
    inspector_ui::transition(&state, inspector_ui::INPUT_RIGHT);
    inspector_ui::transition(&state, inspector_ui::INPUT_LEFT);
    CHECK(state.section_selection[inspector_ui::SECTION_FILE] == 1);
    CHECK(state.section_selection[inspector_ui::SECTION_IDENTITY] == 1);
    return true;
}

bool component_detail_selection() {
    inspector_ui::State state = inspector_ui::initial_state();
    state.view = inspector_ui::VIEW_DEMO;
    state.section = inspector_ui::SECTION_PARTS;
    inspector_ui::transition(&state, inspector_ui::INPUT_DOWN);
    inspector_ui::transition(&state, inspector_ui::INPUT_ENTER);
    CHECK(state.detail == inspector_ui::DETAIL_PART);
    CHECK(state.detail_part == 1);
    return true;
}

bool detail_scroll_bounds() {
    inspector_ui::State state = inspector_ui::initial_state();
    state.view = inspector_ui::VIEW_DETAIL;
    state.detail = inspector_ui::DETAIL_SAFETY;
    CHECK(inspector_ui::transition(&state, inspector_ui::INPUT_UP) == inspector_ui::EFFECT_NONE);
    inspector_ui::transition(&state, inspector_ui::INPUT_DOWN);
    inspector_ui::transition(&state, inspector_ui::INPUT_DOWN);
    CHECK(state.detail_scroll == 2);
    CHECK(inspector_ui::transition(&state, inspector_ui::INPUT_DOWN) == inspector_ui::EFFECT_NONE);
    return true;
}

bool long_label_handling() {
    char output[12];
    CHECK(inspector_ui::truncate_label("TEST_PACKAGE_WITH_A_LONG_NAME.fwsc", output, sizeof output, 11));
    CHECK(strlen(output) == 11);
    CHECK(strcmp(output + 8, "...") == 0);
    char short_output[16];
    CHECK(!inspector_ui::truncate_label("Part 1", short_output, sizeof short_output, 15));
    CHECK(strcmp(short_output, "Part 1") == 0);
    return true;
}

bool demo_only_status() {
    const inspector_ui::DemoFixture &demo = inspector_ui::demo_fixture();
    CHECK(demo.demo_only);
    CHECK(strcmp(demo.file_name, "TEST_PACKAGE.fwsc") == 0);
    CHECK(strcmp(demo.device, "TEST_DEVICE_A") == 0);
    CHECK(strcmp(demo.safety_status, "NOT EVALUATED") == 0);
    CHECK(strstr(demo.safety_summary, "No real preflight") != nullptr);
    return true;
}

bool no_executable_actions() {
    CHECK(inspector_ui::executable_action_count() == 0);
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
    run_test("initial section", initial_section);
    run_test("left right navigation", left_right_navigation);
    run_test("up down navigation and bounds", up_down_navigation_and_bounds);
    run_test("physical arrow mapping", physical_arrow_mapping);
    run_test("direct punctuation navigation bounds", direct_punctuation_navigation_bounds);
    run_test("font lookup and measurement", font_lookup_and_measurement);
    run_test("font bitmap orientation", font_bitmap_orientation);
    run_test("rgb565 alpha blending", rgb565_alpha_blending);
    run_test("renderer clipping", renderer_clipping);
    run_test("measured ellipsis", measured_ellipsis);
    run_test("inspector text fits screen", inspector_text_fits_screen);
    run_test("enter detail and esc return", enter_detail_and_esc_return);
    run_test("section selection preserved", section_selection_is_preserved);
    run_test("component detail selection", component_detail_selection);
    run_test("detail scroll bounds", detail_scroll_bounds);
    run_test("long label handling", long_label_handling);
    run_test("demo only status", demo_only_status);
    run_test("no executable actions", no_executable_actions);
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}