#pragma once
// A linear ramp in whole frames (spec 035 FR-2, FR-4, Q7): ducks and voice fades move once per nnh::frame(). It lands
// exactly on its target on its last frame and never passes it. Times given in seconds become whole 60 Hz frames when a
// call is made. Pure; tested in tests/audio/test_ramp.cpp.

#include <cstdint>
#include <limits>

#include "nnh/assert.hpp"

namespace nnh::detail {

/// The longest time a duck or fade takes: one hour (FR-11).
inline constexpr std::uint32_t kMaxRampFrames = 60u * 3600u;

/// round(seconds × 60), at most an hour. A negative or non-finite time asserts in Debug/Development and is 0 in Release.
inline std::uint32_t frames_from_seconds(float seconds) {
    NNH_ASSERT(seconds >= 0.0f && seconds <= std::numeric_limits<float>::max(),
               "a time of %f s: it must be finite and not negative", static_cast<double>(seconds));
    if (!(seconds > 0.0f)) return 0; // negative or NaN
    if (seconds >= 3600.0f) return kMaxRampFrames;
    return static_cast<std::uint32_t>(seconds * 60.0f + 0.5f);
}

struct Ramp {
    float from = 1.0f;
    float to = 1.0f;
    std::uint32_t total = 0;
    std::uint32_t done = 0;

    static Ramp between(float start, float target, std::uint32_t frames) { return Ramp{start, target, frames, 0}; }

    float value() const {
        if (done >= total) return to;
        const float v = from + (to - from) * (static_cast<float>(done) / static_cast<float>(total));
        const float lo = from < to ? from : to;
        const float hi = from < to ? to : from;
        return v < lo ? lo : (v > hi ? hi : v);
    }
    bool finished() const { return done >= total; }
    void step() {
        if (done < total) ++done;
    }
};

} // namespace nnh::detail
