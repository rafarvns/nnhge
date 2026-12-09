// Where a frame went (frame_parts.hpp, spec 038 FR-8): the pure split and the queries over the last frame's parts.

#include "measure/frame_parts.hpp"

#include "measure/frame_stamps.hpp"
#include "nnh/platform/video.hpp"

namespace nnh::detail {

profile::FrameParts split_frame(const FrameStamps& s, bool gpu_known, std::int64_t gpu_ns) {
    profile::FrameParts p;
    p.load = Duration{s.load};
    p.game = Duration{s.entry - s.previous_present - s.load};
    p.submit = Duration{s.submitted - s.entry};
    p.engine = Duration{s.before_wait - s.submitted};
    p.wait = Duration{s.present - s.before_wait};
    if (gpu_known) {
        std::int64_t gpu_wait = s.submitted + gpu_ns - s.before_wait; // the GPU still drew after the wait began
        if (gpu_wait < 0) gpu_wait = 0;
        if (gpu_wait > p.wait.ns) gpu_wait = p.wait.ns;
        p.gpu_measured = true;
        p.gpu = Duration{gpu_ns};
        p.gpu_wait = Duration{gpu_wait};
        p.idle = p.wait - p.gpu_wait;
    }
    return p;
}

} // namespace nnh::detail

namespace nnh::profile::detail::measure_api {

FrameParts frame_parts() { return nnh::detail::stamps_last_parts(); }

bool can_measure_gpu() {
    std::int64_t ns = 0;
    return platform::gpu_frame_time(ns);
}

} // namespace nnh::profile::detail::measure_api
