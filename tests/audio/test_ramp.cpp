// Ramps in whole frames and seconds → frames (audio/ramp.hpp, spec 035 FR-2, FR-4, Q7).

#include <initializer_list>

#include "audio/ramp.hpp"
#include "test.hpp"

using nnh::detail::frames_from_seconds;
using nnh::detail::Ramp;

NNH_TEST(ramp_lands_exactly_on_its_last_frame) {
    Ramp r = Ramp::between(1.0f, 0.3f, 12);
    for (int i = 0; i < 11; ++i) {
        r.step();
        CHECK(r.value() != 0.3f && !r.finished());
    }
    r.step();
    CHECK(r.value() == 0.3f && r.finished());
    r.step(); // past the end: stays
    CHECK(r.value() == 0.3f);
    Ramp up = Ramp::between(0.3f, 1.0f, 40);
    for (int i = 0; i < 40; ++i) up.step();
    CHECK(up.value() == 1.0f);
}

NNH_TEST(ramp_never_overshoots) {
    const float starts[] = {0.0f, 0.1f, 0.3f, 0.7f, 1.0f};
    for (float from : starts) {
        for (float to : starts) {
            for (std::uint32_t frames : {1u, 3u, 7u, 12u, 61u, 997u}) {
                Ramp r = Ramp::between(from, to, frames);
                const float lo = from < to ? from : to;
                const float hi = from < to ? to : from;
                float last = r.value();
                for (std::uint32_t i = 0; i < frames; ++i) {
                    r.step();
                    const float v = r.value();
                    CHECK(v >= lo && v <= hi);
                    CHECK(from <= to ? v >= last : v <= last); // monotonic
                    last = v;
                }
                CHECK(r.value() == to);
            }
        }
    }
}

NNH_TEST(ramp_zero_frames_is_at_target) {
    const Ramp r = Ramp::between(0.2f, 0.9f, 0);
    CHECK(r.value() == 0.9f && r.finished());
    const Ramp idle;
    CHECK(idle.value() == 1.0f && idle.finished());
}

NNH_TEST(frames_from_seconds_rounds_to_60hz) {
    CHECK(frames_from_seconds(0.0f) == 0);
    CHECK(frames_from_seconds(0.2f) == 12);
    CHECK(frames_from_seconds(0.15f) == 9);
    CHECK(frames_from_seconds(0.5f) == 30);
    CHECK(frames_from_seconds(50.0f / 60.0f) == 50);
    CHECK(frames_from_seconds(0.0083f) == 0);  // 0.498 frames
    CHECK(frames_from_seconds(0.0084f) == 1);  // 0.504 frames
    CHECK(frames_from_seconds(1.0f) == 60);
}

NNH_TEST(frames_from_seconds_clamps_an_hour) {
    CHECK(frames_from_seconds(3600.0f) == 216000);
    CHECK(frames_from_seconds(1.0e9f) == 216000);
    CHECK(frames_from_seconds(3599.0f) == 215940);
}
