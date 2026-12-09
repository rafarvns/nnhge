// The overlay's Frame page (spec 038 T6.1, FR-11, AC-10): its place in the SELECT + R cycle, the lost slots counted
// since it was opened, drawn without taking the game's controls.

#include "debug/overlay_pages.hpp"
#include "measure/frame_page.hpp"
#include "nnh/app.hpp"
#include "nnh/build.hpp"
#include "nnh/debug.hpp"
#include "nnh/input.hpp"
#include "nnh/platform_fake.hpp"
#include "test.hpp"

namespace fake = nnh::platform_fake;
using nnh::Button;

namespace {

constexpr std::uint32_t bit(Button b) { return static_cast<std::uint32_t>(b); }

void restart() {
    nnh::shutdown();
    fake::reset();
    CHECK(nnh::init({}));
}

void chord(Button b) {
    fake::set_held_buttons(bit(Button::Select));
    CHECK(nnh::frame());
    fake::set_held_buttons(bit(Button::Select) | bit(b));
    CHECK(nnh::frame());
    fake::set_held_buttons(0);
    CHECK(nnh::frame());
}

} // namespace

NNH_TEST(frame_page_cycle_stats_frame_tunables_watches) {
    if constexpr (!nnh::build::kDevToolsEnabled) return;
    restart();
    chord(Button::L);
    chord(Button::R);
    CHECK(nnh::detail::overlay_page() == nnh::detail::kPageFrame);
    fake::set_held_buttons(bit(Button::A)); // the Frame page leaves the game its controls
    CHECK(nnh::frame());
    CHECK(nnh::input::pressed(Button::A));
    fake::set_held_buttons(0);
    CHECK(nnh::frame());
    CHECK(fake::state().last_frame_item_count > 0); // drawn
    nnh::shutdown();
}

NNH_TEST(frame_page_lost_slots_since_opened) {
    if constexpr (!nnh::build::kDevToolsEnabled) return;
    restart();
    fake::set_begin_frame_wait(nnh::Duration::from_us(16'000));
    nnh::detail::overlay_show_page(nnh::detail::kPageStats);
    for (int i = 0; i < 5; ++i) {
        fake::advance_time(nnh::Duration::from_ms(30)); // lost slots before the page opens: not counted
        CHECK(nnh::frame());
    }
    nnh::detail::overlay_show_page(nnh::detail::kPageFrame);
    for (int i = 0; i < 10; ++i) {
        fake::advance_time(nnh::Duration::from_us(i == 4 ? 18'000 : 500)); // one 34 ms frame
        CHECK(nnh::frame());
    }
    const nnh::profile::MeterCounts& c = nnh::detail::frame_page_counts();
    CHECK(c.frames == 9); // each draw reads the frame before it: the first one (before the page opened) is left out
    CHECK(c.slots_lost == 1);
    CHECK(c.stalls == 0);
    nnh::detail::overlay_show_page(nnh::detail::kPageStats);
    nnh::detail::overlay_show_page(nnh::detail::kPageFrame); // opened again: from zero
    CHECK(nnh::detail::frame_page_counts().frames == 0);
    nnh::shutdown();
}
