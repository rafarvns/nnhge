// Fake platform: what spec 038's contract queries report (system.hpp frame_times_judged, video.hpp gpu_frame_time,
// memory.hpp region_reserved), set by tests.

#include "fake_internal.hpp"
#include "nnh/platform/memory.hpp"
#include "nnh/platform/system.hpp"
#include "nnh/platform/video.hpp"

namespace nnh {

bool platform::frame_times_judged() { return platform_fake::detail::controls().frame_times_judged; }

bool platform::gpu_frame_time(std::int64_t& ns) {
    const std::int64_t v = platform_fake::detail::controls().gpu_frame_ns;
    if (v < 0) return false;
    ns = v;
    return true;
}

std::size_t platform::region_reserved(MemRegion region) {
    return platform_fake::detail::controls().region_reserved[static_cast<int>(region)];
}

void platform_fake::set_frame_times_judged(bool judged) { detail::controls().frame_times_judged = judged; }
void platform_fake::set_gpu_frame_time(std::int64_t ns) { detail::controls().gpu_frame_ns = ns < 0 ? -1 : ns; }
void platform_fake::set_region_reserved(MemRegion region, std::size_t bytes) {
    detail::controls().region_reserved[static_cast<int>(region)] = bytes;
}
void platform_fake::set_time_step_per_read(std::int64_t ns) { detail::controls().time_step_per_read = ns < 0 ? 0 : ns; }
void platform_fake::set_begin_frame_wait(Duration elapsed) {
    detail::controls().begin_frame_wait = elapsed.ns < 0 ? 0 : elapsed.ns;
}

} // namespace nnh
