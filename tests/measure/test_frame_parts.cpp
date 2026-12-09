// Where a frame went (spec 038 T3.1, T3.2, FR-8, AC-5): the pure split, then the parts of the fake platform's frames.

#include "measure/frame_parts.hpp"
#include "nnh/app.hpp"
#include "nnh/build.hpp"
#include "nnh/platform_fake.hpp"
#include "nnh/profile.hpp"
#include "test.hpp"

namespace fake = nnh::platform_fake;
using nnh::Duration;
using nnh::detail::FrameStamps;
using nnh::detail::split_frame;

namespace {

constexpr std::int64_t kMs = 1'000'000;

// ④ prev at 0, a 1 ms load, the game until 7, submit until 9, engine until 10, the wait until 16.7.
FrameStamps stamps() {
    return FrameStamps{.previous_present = 0,
                       .entry = 7 * kMs,
                       .submitted = 9 * kMs,
                       .before_wait = 10 * kMs,
                       .present = 16'700'000,
                       .load = 1 * kMs};
}

void restart() {
    nnh::shutdown();
    fake::reset();
    CHECK(nnh::init({}));
}

} // namespace

NNH_TEST(frame_parts_add_up_to_interval) {
    const auto p = split_frame(stamps(), false, 0);
    CHECK(p.game.ns == 6 * kMs);
    CHECK(p.load.ns == 1 * kMs);
    CHECK(p.submit.ns == 2 * kMs);
    CHECK(p.engine.ns == 1 * kMs);
    CHECK(p.wait.ns == 6'700'000);
    CHECK(p.total().ns == 16'700'000);
}

NNH_TEST(frame_parts_gpu_split_wait) {
    const auto p = split_frame(stamps(), true, 4 * kMs); // the GPU drew from 9 to 13
    CHECK(p.gpu_measured);
    CHECK(p.gpu.ns == 4 * kMs);
    CHECK(p.gpu_wait.ns == 3 * kMs);
    CHECK(p.idle.ns == 3'700'000);
    CHECK(p.gpu_wait + p.idle == p.wait);
    CHECK(p.total().ns == 16'700'000);
    CHECK(split_frame(stamps(), true, kMs / 2).gpu_wait.ns == 0); // done before the wait began
}

NNH_TEST(frame_parts_gpu_beyond_wait_clamped) {
    const auto p = split_frame(stamps(), true, 30 * kMs);
    CHECK(p.gpu_wait == p.wait);
    CHECK(p.idle.ns == 0);
}

NNH_TEST(frame_parts_gpu_unknown_wait_one_part) {
    const auto p = split_frame(stamps(), false, 4 * kMs);
    CHECK(!p.gpu_measured);
    CHECK(p.gpu.ns == 0);
    CHECK(p.gpu_wait.ns == 0);
    CHECK(p.idle.ns == 0);
    CHECK(p.wait.ns == 6'700'000);
}

NNH_TEST(frame_parts_load_reported_apart) {
    FrameStamps s = stamps();
    s.load = 3 * kMs;
    const auto p = split_frame(s, false, 0);
    CHECK(p.load.ns == 3 * kMs);
    CHECK(p.game.ns == 4 * kMs);
    CHECK(p.total().ns == 16'700'000);
}

NNH_TEST(frame_parts_fake_frames_parts_add_up) {
    restart();
    fake::set_begin_frame_wait(Duration{5 * kMs});
    fake::set_gpu_frame_time(2 * kMs);
    CHECK(nnh::frame());
    fake::advance_time(Duration{8 * kMs}); // the game's update and draw
    CHECK(nnh::frame());
    const auto p = nnh::profile::frame_parts();
    if constexpr (!nnh::build::kDevToolsEnabled) {
        CHECK(p.total().ns == 0); // Release: zeros
        CHECK(!nnh::profile::can_measure_gpu());
        return;
    }
    CHECK(p.total() == nnh::profile::last_frame_interval());
    CHECK(p.total().ns == 13 * kMs);
    CHECK(p.game.ns == 8 * kMs);
    CHECK(p.wait.ns == 5 * kMs);
    CHECK(p.gpu_measured);
    CHECK(p.gpu_wait.ns == 2 * kMs); // the clock doesn't move between ② and ③ here
    CHECK(p.idle.ns == 3 * kMs);
    CHECK(nnh::profile::can_measure_gpu());
    nnh::shutdown();
}

NNH_TEST(frame_parts_fake_gpu_unknown_capability_false) {
    restart();
    CHECK(nnh::frame());
    fake::advance_time(Duration{8 * kMs});
    CHECK(nnh::frame());
    const auto p = nnh::profile::frame_parts();
    CHECK(!nnh::profile::can_measure_gpu());
    CHECK(!p.gpu_measured);
    CHECK(p.gpu_wait.ns == 0);
    CHECK(p.idle.ns == 0);
    nnh::shutdown();
}
