// 3DS: spec 038's contract queries — frame times are the console's, the GPU's drawing time from citro3d (Q1: the
// console spike in examples/models/tests/parts.nnhs decides whether it is usable; if not, gpu_frame_time() returns
// false), and the VRAM the render targets hold.

#include "context_3ds.hpp"
#include "nnh/platform/memory.hpp"
#include "nnh/platform/system.hpp"
#include "nnh/platform/video.hpp"
#include "target_bytes.hpp"

namespace nnh::platform {

bool frame_times_judged() { return true; }

bool gpu_frame_time(std::int64_t& ns) {
    // citro3d's time between starting the frame's command list and the GPU's end-of-drawing interrupt, in ms.
    const float ms = C3D_GetDrawingTime();
    if (!(ms >= 0.0f)) return false;
    ns = static_cast<std::int64_t>(ms * 1'000'000.0f);
    return true;
}

std::size_t region_reserved(MemRegion region) {
    if (region != MemRegion::Vram) return 0;
    return shared::vram_target_bytes(ctr::context().right_target != nullptr);
}

} // namespace nnh::platform
