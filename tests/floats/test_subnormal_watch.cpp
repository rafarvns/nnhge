// The subnormal watch (spec 037 FR-15; T6.3) on the fake platform: a game frame whose arithmetic met a subnormal is
// counted with its frame number; one warning under `once`, one per frame under `all`, none under `off`; engine work
// and paused ticks are not the game's; take_subnormal() answers "since the last call". Release: nothing is watched.

#include "nnh/app.hpp"
#include "nnh/build.hpp"
#include "nnh/floats.hpp"
#include "nnh/platform/float_env.hpp"
#include "nnh/platform/system.hpp"
#include "nnh/platform_fake.hpp"
#include "test.hpp"

#include <cstring>

namespace fake = nnh::platform_fake;
namespace floats = nnh::floats;
using nnh::platform::kFloatSubnormalOperand;
using nnh::platform::kFloatTinyResult;
using nnh::platform::SubnormalWarning;

namespace {

void restart(SubnormalWarning policy) {
    nnh::shutdown();
    fake::reset();
    fake::set_subnormal_warning(policy);
    CHECK(nnh::init({}));
}

/// The game's update of this frame "underflows".
void game_meets_a_subnormal(std::uint32_t flags = kFloatTinyResult) { fake::add_float_flags(flags); }

bool last_line_mentions(const char* text) {
    return std::strstr(fake::state().last_console_line, text) != nullptr;
}

} // namespace

NNH_TEST(watch_counts_the_frame) {
    if constexpr (!nnh::build::kDevToolsEnabled) return;
    restart(SubnormalWarning::Once);
    CHECK(floats::subnormal_stats().frames == 0);
    for (int i = 0; i < 5; ++i) CHECK(nnh::frame()); // frames 1..5 run clean
    CHECK(floats::subnormal_stats().frames == 0);
    game_meets_a_subnormal(); // during frame 5
    CHECK(floats::subnormal_stats().frames == 0); // counted when the next frame starts
    CHECK(nnh::frame());
    floats::SubnormalStats stats = floats::subnormal_stats();
    CHECK(stats.frames == 1 && stats.first_frame == 5 && stats.last_frame == 5);
    CHECK(nnh::frame());
    CHECK(nnh::frame()); // frames 6 and 7 clean
    game_meets_a_subnormal(kFloatSubnormalOperand); // during frame 8
    CHECK(nnh::frame());
    stats = floats::subnormal_stats();
    CHECK(stats.frames == 2 && stats.first_frame == 5 && stats.last_frame == 8);
    restart(SubnormalWarning::Once); // a new run starts from nothing
    CHECK(floats::subnormal_stats().frames == 0 && floats::subnormal_stats().first_frame == 0);
    nnh::shutdown();
}

NNH_TEST(watch_warns_once) {
    if constexpr (!nnh::build::kDevToolsEnabled) return;
    restart(SubnormalWarning::Once);
    for (int i = 0; i < 3; ++i) CHECK(nnh::frame());
    const int quiet = fake::state().console_lines;
    game_meets_a_subnormal();
    CHECK(nnh::frame());
    CHECK(fake::state().console_lines == quiet + 1);
    CHECK(last_line_mentions("frame 3:"));
    CHECK(last_line_mentions("too small for the 3DS"));
    CHECK(last_line_mentions("docs/guides/determinism.md"));
    game_meets_a_subnormal();
    CHECK(nnh::frame()); // counted, not said again
    CHECK(fake::state().console_lines == quiet + 1);
    CHECK(floats::subnormal_stats().frames == 2);
    nnh::shutdown();
}

NNH_TEST(watch_all_and_off) {
    if constexpr (!nnh::build::kDevToolsEnabled) return;
    restart(SubnormalWarning::All);
    CHECK(nnh::frame());
    const int quiet = fake::state().console_lines;
    for (int i = 0; i < 3; ++i) {
        game_meets_a_subnormal();
        CHECK(nnh::frame());
    }
    CHECK(fake::state().console_lines == quiet + 3);
    CHECK(last_line_mentions("frame 3:"));
    CHECK(floats::subnormal_stats().frames == 3);
    restart(SubnormalWarning::Off);
    CHECK(nnh::frame());
    const int off_lines = fake::state().console_lines;
    game_meets_a_subnormal();
    CHECK(nnh::frame());
    CHECK(fake::state().console_lines == off_lines);
    CHECK(floats::subnormal_stats().frames == 0); // nothing is counted either (the 3DS for now)
    nnh::shutdown();
}

NNH_TEST(watch_ignores_paused_ticks) {
    if constexpr (!nnh::build::kDevToolsEnabled) return;
    restart(SubnormalWarning::All);
    CHECK(nnh::frame());
    // The platform's own arithmetic in every begin_frame() (drawing, the window), and three paused ticks.
    fake::set_float_flags_per_begin_frame(kFloatTinyResult);
    fake::queue_dev_requests({nnh::platform::kDevTogglePause, 0, 0, nnh::platform::kDevTogglePause});
    const int begun = fake::state().frames_begun;
    CHECK(nnh::frame());
    CHECK(fake::state().frames_begun == begun + 4);
    CHECK(nnh::frame());
    CHECK(nnh::frame());
    CHECK(floats::subnormal_stats().frames == 0);
    CHECK(!floats::take_subnormal());
    game_meets_a_subnormal(); // the game's own is still seen among them
    CHECK(nnh::frame());
    CHECK(floats::subnormal_stats().frames == 1);
    nnh::shutdown();
}

NNH_TEST(take_subnormal_since_last_call) {
    if constexpr (!nnh::build::kDevToolsEnabled) return;
    restart(SubnormalWarning::Once);
    CHECK(nnh::frame());
    CHECK(!floats::take_subnormal());
    game_meets_a_subnormal();
    CHECK(floats::take_subnormal());
    CHECK(!floats::take_subnormal()); // answered once
    CHECK(nnh::frame());              // ... and the frame's count still saw it
    CHECK(floats::subnormal_stats().frames == 1);
    game_meets_a_subnormal();
    CHECK(nnh::frame()); // counted by the frame first
    CHECK(floats::take_subnormal()); // and still answered here
    CHECK(!floats::take_subnormal());
    nnh::shutdown();
    // Without the engine, with real arithmetic (hosts with the mode).
    if (!floats::flush_supported()) return;
    const floats::FlushScope like_the_console;
    (void)floats::take_subnormal();
    volatile float a = 1e-20f, b = 1e-20f;
    volatile float c = a * b;
    CHECK(c == 0.0f);
    CHECK(floats::take_subnormal());
    volatile float d = a + b;
    (void)d;
    CHECK(!floats::take_subnormal());
}

NNH_TEST(watch_is_empty_in_release) {
    if constexpr (nnh::build::kDevToolsEnabled) return;
    restart(SubnormalWarning::All);
    CHECK(nnh::frame());
    const int lines = fake::state().console_lines;
    game_meets_a_subnormal();
    CHECK(nnh::frame());
    CHECK(fake::state().console_lines == lines);
    CHECK(floats::subnormal_stats().frames == 0);
    CHECK(!floats::take_subnormal());
    nnh::shutdown();
}
