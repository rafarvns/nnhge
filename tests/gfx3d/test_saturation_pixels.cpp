// Spec 040 part B saturation pixels through core and the fake platform's rasteriser (T9.3; FR-11, AC-6): a lit pure blue
// at 0 is the grey of its lit colour, at 1 unchanged; the screen's factor with a draw's override; half way; the grey
// taken before the fog.

#include "gfx3d_fixture.hpp"
#include "presentation_fixture.hpp"

using namespace gfx3d_test;
using namespace presentation_test;
using nnh::Screen;

namespace {

const nnh::Material3D kBlue{.base_color = {0, 0, 255, 255}}; // lit by the default lights

/// One frame of the lit blue cube at the centre with `options`; @return the centre pixel.
nnh::Color blue_centre(const nnh::DrawOptions3D& options) {
    nnh::DrawOptions3D o = options;
    o.material = &kBlue;
    nnh::gfx3d::draw(Screen::Top, g_a, at({}), o);
    next_frame();
    return fake::pixel_3d(200, 120);
}

int grey_of(nnh::Color c) { return (77 * c.r + 150 * c.g + 29 * c.b + 128) / 256; }

} // namespace

NNH_TEST(blue_at_0_is_its_grey) {
    restart_pixels();
    g_a = cube(2);
    next_frame();
    const nnh::Color lit = blue_centre({});
    const nnh::Color grey = blue_centre({.saturation = 0});
    CHECK(lit.b > 100 && lit.r == 0 && lit.g == 0);
    CHECK(grey.r == grey.g && grey.g == grey.b);
    CHECK(grey.r == grey_of(lit));
    release();
}

NNH_TEST(at_1_unchanged) {
    restart_pixels();
    g_a = cube(2);
    next_frame();
    const nnh::Color plain = blue_centre({});
    CHECK(same(blue_centre({.saturation = 1}), plain));
    nnh::gfx3d::set_saturation(Screen::Top, 1);
    CHECK(same(blue_centre({}), plain));
    release();
}

NNH_TEST(screen_0_draw_override_1_keeps_colour) {
    restart_pixels();
    g_a = cube(2);
    next_frame();
    const nnh::Color plain = blue_centre({});
    nnh::gfx3d::set_saturation(Screen::Top, 0);
    const nnh::Color world = blue_centre({});
    const nnh::Color ship = blue_centre({.saturation = 1});
    CHECK(world.r == world.g && world.g == world.b && world.r == grey_of(plain));
    CHECK(same(ship, plain));
    release();
}

NNH_TEST(half_saturation_mixes_grey_and_colour) {
    restart_pixels();
    g_a = cube(2);
    next_frame();
    const nnh::Color plain = blue_centre({});
    const nnh::Color half = blue_centre({.saturation = 0.5f}); // s = 128
    const int g = grey_of(plain);
    CHECK(half.r == (g * 127 + plain.r * 128 + 127) / 255);
    CHECK(half.b == (g * 127 + plain.b * 128 + 127) / 255);
    release();
}

NNH_TEST(saturation_comes_before_the_fog) {
    restart_pixels();
    g_a = cube(2);
    next_frame();
    const nnh::Color grey = blue_centre({.saturation = 0});
    nnh::gfx3d::set_fog(Screen::Top, {.enabled = true, .color = {200, 0, 0, 255}, .start = 0.2f, .end = 0.5f});
    const nnh::Color fogged = blue_centre({.saturation = 0});
    CHECK(grey.r == grey.b && fogged.r == 200 && fogged.g == 0 && fogged.b == 0); // the fog colour is not desaturated
    release();
}

NNH_TEST(any_colour_at_0_is_its_rec601_grey) {
    restart_pixels();
    g_a = cube(2);
    next_frame();
    const nnh::Material3D orange = unlit({200, 120, 40, 255});
    nnh::gfx3d::draw(Screen::Top, g_a, at({}), {.material = &orange, .saturation = 0});
    next_frame();
    const nnh::Color grey = fake::pixel_3d(200, 120);
    CHECK(grey.r == grey_of({200, 120, 40, 255}) && grey.g == grey.r && grey.b == grey.r); // (77·200 + 150·120 + 29·40)/256
    release();
}
