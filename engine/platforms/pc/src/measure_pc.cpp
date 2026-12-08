// PC simulator: spec 038's contract queries — its frame times say nothing about the console's, it does not model the
// console's GPU, and it reports the VRAM the 3DS's render targets would hold for the targets it simulates (D4).

#include "nnh/platform/memory.hpp"
#include "nnh/platform/system.hpp"
#include "nnh/platform/video.hpp"
#include "target_bytes.hpp"
#include "video3d_pc.hpp"

namespace nnh::platform {

bool frame_times_judged() { return false; }

bool gpu_frame_time(std::int64_t&) { return false; }

std::size_t region_reserved(MemRegion region) {
    if (region != MemRegion::Vram) return 0;
    return shared::vram_target_bytes(pc::video3d_on());
}

} // namespace nnh::platform
