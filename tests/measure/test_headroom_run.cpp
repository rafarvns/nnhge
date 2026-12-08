// The headroom probe on the fake platform (spec 038 T4.3, T4.1, FR-4, FR-5, FR-7, AC-3): the busy load, the load after
// the present point in game frames and paused ticks, the search's result and its line.

#include <cstring>

#include "crash/crash_internal.hpp"
#include "nnh/app.hpp"
#include "nnh/build.hpp"
#include "nnh/platform/system.hpp"
#include "nnh/platform/time.hpp"
#include "nnh/platform_fake.hpp"
#include "nnh/profile.hpp"
#include "test.hpp"

namespace fake = nnh::platform_fake;
using nnh::Duration;
using nnh::profile::HeadroomDesc;
using nnh::profile::HeadroomState;

namespace {

constexpr std::int64_t kMs = 1'000'000;

void restart() {
    nnh::shutdown();
    fake::reset();
    fake::set_time_step_per_read(10'000); // 10 µs per clock read: a busy loop ends
    CHECK(nnh::init({}));
}

/// A probe that ends in a few hundred frames: windows of 10, grid 1 ms (or `grid`), one confirmation.
HeadroomDesc quick(std::int64_t grid = kMs, int confirmations = 1, int settle = 1) {
    return HeadroomDesc{.window = 10, .settle = settle, .grid = Duration{grid}, .max = Duration{16 * kMs},
                        .confirmations = confirmations};
}

/// Game frames of `cost` until the probe ends (at most `limit` frames). @return the frames run.
int run_frames(std::int64_t cost, int limit = 3000) {
    int n = 0;
    while (nnh::profile::headroom_result().state == HeadroomState::Running && n < limit) {
        fake::advance_time(Duration{cost});
        CHECK(nnh::frame());
        ++n;
    }
    return n;
}

} // namespace

NNH_TEST(busy_500us_within_one_step) {
    restart();
    const std::int64_t start = nnh::platform::ticks_ns();
    nnh::profile::busy(Duration::from_us(500));
    const std::int64_t spent = nnh::platform::ticks_ns() - start;
    if constexpr (!nnh::build::kDevToolsEnabled) {
        CHECK(spent <= 20'000); // Release: nothing but the two reads
        return;
    }
    CHECK(spent >= 500'000);
    CHECK(spent <= 500'000 + 3 * 10'000); // its own reads, one step each
    nnh::shutdown();
}

NNH_TEST(busy_over_100ms_asserts) {
    if constexpr (!nnh::build::kAssertsEnabled) return;
    restart();
    nnh::detail::crash_install();
    CHECK(fake::run_expecting_crash([] { nnh::profile::busy(Duration::from_ms(101)); }));
    nnh::shutdown();
}

NNH_TEST(busy_with_a_stopped_clock_ends) {
    if constexpr (!nnh::build::kDevToolsEnabled) return;
    nnh::shutdown();
    fake::reset(); // no step per read: the clock never moves
    nnh::profile::busy(Duration::from_us(500)); // gives up instead of hanging
    CHECK(true);
}

NNH_TEST(headroom_probe_on_fake_frames_finds_headroom) {
    restart();
    CHECK(nnh::frame());
    const bool started = nnh::profile::headroom_start(quick());
    if constexpr (!nnh::build::kDevToolsEnabled) {
        CHECK(!started); // Release: no probe
        CHECK(nnh::profile::headroom_result().state == HeadroomState::Idle);
        return;
    }
    CHECK(started);
    CHECK(nnh::profile::headroom_result().state == HeadroomState::Running);
    const int frames = run_frames(10 * kMs); // 10 ms of game: 15.07 ms below 1.5 slots, minus the clock reads
    const auto r = nnh::profile::headroom_result();
    CHECK(r.state == HeadroomState::Done);
    CHECK(!r.losing);
    CHECK(r.headroom.ns == 15 * kMs);
    CHECK(r.grid.ns == kMs);
    CHECK(r.confirmations == 1);
    CHECK(r.frames == frames);
    CHECK(r.verdict == nnh::profile::Verdict::MeasuredOnly);
    CHECK(frames < 200);
    nnh::shutdown();
}

NNH_TEST(headroom_probe_load_sits_after_the_present_point) {
    if constexpr (!nnh::build::kDevToolsEnabled) return;
    restart();
    CHECK(nnh::frame());
    CHECK(nnh::profile::headroom_start(quick(kMs, 1, 0)));
    // The search's second trial loads 8 ms; the frame's parts report it apart from the game's time.
    for (int i = 0; i < 12; ++i) {
        fake::advance_time(Duration{2 * kMs});
        CHECK(nnh::frame());
    }
    const auto p = nnh::profile::frame_parts();
    CHECK(p.load.ns >= 8 * kMs);
    CHECK(p.load.ns < 8 * kMs + kMs);
    CHECK(p.game.ns >= 2 * kMs);
    CHECK(p.game.ns < 3 * kMs);
    CHECK(p.total() == nnh::profile::last_frame_interval());
    nnh::profile::headroom_cancel();
    nnh::shutdown();
}

NNH_TEST(headroom_probe_while_paused_uses_ticks) {
    if constexpr (!nnh::build::kDevToolsEnabled) return;
    restart();
    fake::set_begin_frame_wait(Duration{10 * kMs}); // each display frame, paused or not, costs 10 ms
    CHECK(nnh::frame());
    CHECK(nnh::profile::headroom_start(quick(2 * kMs, 0, 0)));
    const std::uint64_t game_frames = nnh::frame_count();
    fake::queue_dev_requests({nnh::platform::kDevTogglePause, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                              0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                              0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, nnh::platform::kDevTogglePause});
    CHECK(nnh::frame()); // ~60 paused ticks, then one game frame
    CHECK(nnh::frame_count() == game_frames + 1);
    const auto r = nnh::profile::headroom_result();
    CHECK(r.state == HeadroomState::Done); // finished on paused ticks alone
    CHECK(r.headroom.ns == 14 * kMs);      // 10 + 14 fits 1.5 slots, 10 + 16 does not
    CHECK(r.frames >= 50);
    nnh::shutdown();
}

NNH_TEST(headroom_probe_overshooting_load_inconclusive) {
    if constexpr (!nnh::build::kDevToolsEnabled) return;
    nnh::shutdown();
    fake::reset();
    fake::set_time_step_per_read(3 * kMs); // a coarse clock: an 8 ms load takes 9 ms, over a 0.5 ms grid step
    CHECK(nnh::init({}));
    CHECK(nnh::frame());
    CHECK(nnh::profile::headroom_start(quick(kMs / 2, 1, 0)));
    for (int i = 0; i < 400 && nnh::profile::headroom_result().state == HeadroomState::Running; ++i) CHECK(nnh::frame());
    CHECK(nnh::profile::headroom_result().state == HeadroomState::Inconclusive);
    CHECK(nnh::profile::headroom_result().windows == 2); // the baseline, then the first load: it overshot
    nnh::shutdown();
}

namespace {

/// A probe (grid 1 ms, settle 1, window 10, no confirmation) over 2 ms frames, but the frame at `slow_position` of every
/// trial (0 = the settle frame, 1 = the window's first) takes 40 ms: two slots lost.
nnh::profile::HeadroomResult probe_with_slow_frame(int slow_position) {
    restart();
    CHECK(nnh::frame());
    CHECK(nnh::profile::headroom_start(quick(kMs, 0, 1)));
    // Present point n (0 = the one that started it) closes the interval run before it; trials hold 11 of them from n = 1.
    for (int n = 0; n < 3000 && nnh::profile::headroom_result().state == HeadroomState::Running; ++n) {
        const bool slow = n >= 1 && (n - 1) % 11 == slow_position;
        fake::advance_time(Duration{slow ? 40 * kMs : 2 * kMs});
        CHECK(nnh::frame());
    }
    const auto r = nnh::profile::headroom_result();
    nnh::shutdown();
    return r;
}

} // namespace

NNH_TEST(headroom_settle_frames_left_out) {
    if constexpr (!nnh::build::kDevToolsEnabled) return;
    const auto settled = probe_with_slow_frame(0); // the settle frame isn't measured: every trial holds
    CHECK(settled.state == HeadroomState::Done);
    CHECK(!settled.losing);
    CHECK(settled.headroom.ns == 16 * kMs);
    const auto measured = probe_with_slow_frame(1); // the window's first frame is: even the baseline loses slots
    CHECK(measured.state == HeadroomState::Done);
    CHECK(measured.losing);
    CHECK(measured.windows == 2);
}

NNH_TEST(headroom_start_twice_refused) {
    if constexpr (!nnh::build::kDevToolsEnabled) return;
    restart();
    CHECK(nnh::frame());
    CHECK(nnh::profile::headroom_start(quick()));
    CHECK(!nnh::profile::headroom_start(quick()));
    nnh::profile::headroom_cancel();
    CHECK(nnh::profile::headroom_result().state == HeadroomState::Cancelled);
    CHECK(nnh::profile::headroom_start(quick())); // after the end, again
    HeadroomDesc bad = quick();
    nnh::profile::headroom_cancel();
    bad.window = 5;
    CHECK(!nnh::profile::headroom_start(bad));
    bad = quick();
    bad.max = Duration{20 * kMs}; // over one slot
    CHECK(!nnh::profile::headroom_start(bad));
    nnh::shutdown();
    CHECK(!nnh::profile::headroom_start(quick())); // not initialised
}

NNH_TEST(headroom_result_line_measured_only) {
    using nnh::profile::HeadroomResult;
    char line[nnh::profile::kMeterLineChars];
    HeadroomResult r{.state = HeadroomState::Done, .headroom = Duration{3'250'000}, .grid = Duration{250'000},
                     .confirmations = 2, .windows = 9, .frames = 640, .verdict = nnh::profile::Verdict::MeasuredOnly};
    nnh::profile::format(line, sizeof line, r);
    CHECK(std::strcmp(line, "headroom: 3.25 ms (grid 0.25 ms, 2 confirmations, 9 windows, 640 frames) measured only") == 0);
    r.verdict = nnh::profile::Verdict::Pass;
    nnh::profile::format(line, sizeof line, r);
    CHECK(std::strcmp(line, "headroom: 3.25 ms (grid 0.25 ms, 2 confirmations, 9 windows, 640 frames)") == 0);
    r.losing = true;
    r.headroom = Duration{};
    nnh::profile::format(line, sizeof line, r);
    CHECK(std::strcmp(line, "headroom: none, the frame loses slots without load (9 windows, 640 frames)") == 0);
    r.state = HeadroomState::Inconclusive;
    nnh::profile::format(line, sizeof line, r);
    CHECK(std::strcmp(line, "headroom: inconclusive (grid 0.25 ms, 9 windows, 640 frames)") == 0);
    r.state = HeadroomState::Cancelled;
    nnh::profile::format(line, sizeof line, r);
    CHECK(std::strcmp(line, "headroom: cancelled") == 0);
}

NNH_TEST(headroom_release_start_false) {
    restart();
    CHECK(nnh::frame());
    const bool started = nnh::profile::headroom_start(quick());
    CHECK(started == nnh::build::kDevToolsEnabled);
    nnh::profile::headroom_cancel();
    nnh::shutdown();
}
