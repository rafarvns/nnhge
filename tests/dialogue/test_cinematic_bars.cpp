// The cinematic mode's bars (spec 036 FR-13, AC-6): the pure rectangles at progress 0, 0.5 and 1; drawn on layer 13 in
// screen pixels, on the bottom screen only on request; nothing drawn when the mode is gone.

#include <vector>

#include "dialogue_fixture.hpp"

using namespace dialogue_test;
using nnh::Cinematic;
using nnh::Screen;
namespace cinematic = nnh::cinematic;
using Item = nnh::platform::DrawItem2D;

namespace {

bool rect_is(const nnh::Rect& r, float x, float y, float w, float h) { return r.x == x && r.y == y && r.w == w && r.h == h; }

std::vector<Item> drawn(const Cinematic& c) {
    frame();
    c.draw();
    frame();
    const auto& s = fake::state();
    return std::vector<Item>(s.last_frame_items, s.last_frame_items + s.last_frame_item_count);
}

} // namespace

NNH_TEST(bars_at_0_half_1) {
    cinematic::Bars b = cinematic::bar_rects(Screen::Top, 0.0f, 24);
    CHECK(rect_is(b.top, 0, 0, 400, 0) && rect_is(b.bottom, 0, 240, 400, 0));
    b = cinematic::bar_rects(Screen::Top, 0.5f, 24);
    CHECK(rect_is(b.top, 0, 0, 400, 12) && rect_is(b.bottom, 0, 228, 400, 12));
    b = cinematic::bar_rects(Screen::Top, 1.0f, 24);
    CHECK(rect_is(b.top, 0, 0, 400, 24) && rect_is(b.bottom, 0, 216, 400, 24));
    b = cinematic::bar_rects(Screen::Bottom, 0.5f, 25); // 12.5 rounds to 13
    CHECK(rect_is(b.top, 0, 0, 320, 13) && rect_is(b.bottom, 0, 227, 320, 13));
    b = cinematic::bar_rects(Screen::Top, 2.0f, 24); // clamped
    CHECK(b.top.h == 24);
}

NNH_TEST(bars_layer_13_ignore_camera) {
    start();
    nnh::gfx::set_camera(Screen::Top, {{100, 50}, 2.0f}); // the bars ignore it
    Cinematic c;
    c.begin({.frames_in = 0});
    const auto items = drawn(c);
    CHECK(items.size() == 2);
    if (items.size() != 2) return;
    for (const Item& it : items) {
        CHECK(it.kind == Item::Kind::FillRect && it.layer == 13);
        CHECK(it.color.r == 0 && it.color.a == 255 && it.w == 400.0f && it.h == 24.0f);
    }
    CHECK(items[0].x == 0.0f && items[0].y == 0.0f && items[1].y == 216.0f);
    c.end();
}

NNH_TEST(bars_bottom_on_request) {
    start();
    Cinematic c;
    c.begin({.bar_height = 10, .frames_in = 0, .bottom = true, .layer = 9});
    const auto items = drawn(c);
    CHECK(items.size() == 4);
    if (items.size() == 4) CHECK(items[2].w == 320.0f && items[3].y == 230.0f); // the bottom screen (320 wide)
    for (const Item& it : items) CHECK(it.layer == 9);
    c.end();
}

NNH_TEST(inactive_draws_nothing) {
    start();
    Cinematic c;
    CHECK(drawn(c).empty() && c.progress() == 0.0f && !c.active());
    c.begin({.frames_in = 4, .frames_out = 4});
    CHECK(drawn(c).empty()); // progress 0 on the frame it begins
    c.update();
    CHECK(drawn(c).size() == 2 && c.progress() > 0.0f);
    c.end();
    for (int i = 0; i < 4; ++i) c.update();
    CHECK(c.progress() == 0.0f && drawn(c).empty());
}
