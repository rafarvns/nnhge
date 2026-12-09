#pragma once
// Where a frame went (spec 038 FR-8, D71), pure: the four stamps of a frame, the probe's load and the platform's GPU
// time split into parts that add up to the frame interval exactly. Tested in tests/measure/test_frame_parts.cpp.

#include <cstdint>

#include "nnh/profile.hpp"

namespace nnh::detail {

/// The stamps of frame n, in ns on the platform clock (plan 038, "The frame's timeline").
struct FrameStamps {
    std::int64_t previous_present = 0; ///< ④ of frame n-1
    std::int64_t entry = 0;            ///< ① frame() entry (a paused tick: before its replay)
    std::int64_t submitted = 0;        ///< ② after platform::end_frame()
    std::int64_t before_wait = 0;      ///< ③ before platform::begin_frame()
    std::int64_t present = 0;          ///< ④ after it: the present point
    std::int64_t load = 0;             ///< the probe's busy time after ④ of frame n-1
};

/// Splits `s` into parts. With `gpu_known`, `gpu_ns` (the GPU's time of the frame submitted at ②) splits the wait into
/// the GPU's part (clamped to the wait) and idle; without it the wait stays one part.
profile::FrameParts split_frame(const FrameStamps& s, bool gpu_known, std::int64_t gpu_ns);

} // namespace nnh::detail
