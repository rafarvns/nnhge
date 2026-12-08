// The present point and the verdict's system (spec 038 T1.4, T1.5, FR-1, FR-2, D70) on the fake platform: intervals
// between present points, in game frames and paused ticks; frames_judged() = the system's answer and not Debug.

#include "nnh/app.hpp"
#include "nnh/build.hpp"
#include "nnh/platform/system.hpp"
#include "nnh/platform_fake.hpp"
#include "nnh/profile.hpp"
#include "test.hpp"

namespace fake = nnh::platform_fake;
using nnh::Duration;
using nnh::profile::FrameMeter;
using nnh::profile::Verdict;

namespace {

Duration us(std::int64_t v) { return Duration::from_us(v); }

void restart() {
    nnh::shutdown();
    fake::reset();
    CHECK(nnh::init({}));
}

} // namespace

NNH_TEST(frame_stamps_fake_simulator_measured_only) {
    fake::reset();
    CHECK(!nnh::profile::frames_judged());
    FrameMeter m;
    m.add(us(34'000));
    CHECK(m.verdict() == Verdict::MeasuredOnly);
}

NNH_TEST(frame_stamps_strict_fails_the_34_ms_window) {
    fake::reset();
    FrameMeter m({.strict = true});
    for (int i = 0; i < 599; ++i) m.add(us(16'700));
    m.add(us(34'000));
    CHECK(m.verdict() == Verdict::Fail);
}

NNH_TEST(frame_stamps_debug_flavour_not_judged) {
    fake::reset();
    fake::set_frame_times_judged(true); // a console
    const bool judged = nnh::build::flavor() != nnh::build::Flavor::Debug;
    CHECK(nnh::profile::frames_judged() == judged);
    FrameMeter m;
    m.add(us(34'000));
    CHECK(m.verdict() == (judged ? Verdict::Fail : Verdict::MeasuredOnly));
    fake::reset();
}

NNH_TEST(frame_stamps_interval_between_present_points) {
    restart();
    fake::set_begin_frame_wait(us(10'000));
    CHECK(nnh::frame());
    fake::advance_time(us(6'000)); // the game's frame
    CHECK(nnh::frame());
    if constexpr (!nnh::build::kDevToolsEnabled) {
        CHECK(nnh::profile::last_frame_interval() == Duration{}); // Release takes no stamp
        return;
    }
    CHECK(nnh::profile::last_frame_interval() == us(16'000));
    fake::advance_time(us(30'000));
    CHECK(nnh::frame());
    CHECK(nnh::profile::last_frame_interval() == us(40'000));
    nnh::shutdown();
}

NNH_TEST(frame_stamps_paused_ticks_give_intervals) {
    if constexpr (!nnh::build::kDevToolsEnabled) return;
    restart();
    fake::set_begin_frame_wait(us(16'000));
    CHECK(nnh::frame());
    fake::advance_time(us(1'000));
    fake::queue_dev_requests({nnh::platform::kDevTogglePause, 0, 0, nnh::platform::kDevTogglePause});
    CHECK(nnh::frame()); // three paused ticks, then the game frame: each a display frame of 16 ms
    CHECK(nnh::profile::last_frame_interval() == us(16'000));
    nnh::shutdown();
}

NNH_TEST(frame_stamps_meter_update_reads_interval) {
    restart();
    fake::set_begin_frame_wait(us(16'000));
    FrameMeter m({.strict = true});
    CHECK(nnh::frame());
    m.update(); // frame 1: no interval yet
    for (int i = 0; i < 10; ++i) {
        fake::advance_time(us(i == 5 ? 20'000 : 500)); // one 36 ms frame
        CHECK(nnh::frame());
        m.update();
    }
    if constexpr (!nnh::build::kDevToolsEnabled) {
        CHECK(m.counts().frames == 0); // Release: update() reads nothing
        return;
    }
    CHECK(m.counts().frames == 10);
    CHECK(m.counts().slots_lost == 1);
    CHECK(m.counts().worst == us(36'000));
    CHECK(m.verdict() == Verdict::Fail);
    nnh::shutdown();
}
