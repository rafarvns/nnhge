// PC simulator: spec 038's contract queries — its frame times say nothing about the console's, it does not model the
// console's GPU, and it reports the VRAM the 3DS's render targets would hold for the targets it simulates (D4).

#include "nnh/platform/memory.hpp"
#include "nnh/platform/system.hpp"
#include "nnh/platform/video.hpp"
#include "target_bytes.hpp"
#include "video3d_pc.hpp"

namespace nnh::platform {

namespace {
bool g_eye_targets_on = false; // here, not in video3d_pc.cpp: asking pulls no 3D code into a 2D game
} // namespace

bool pc::eye_targets_on() { return g_eye_targets_on; }
void pc::set_eye_targets_on(bool on) { g_eye_targets_on = on; }

bool frame_times_judged() { return false; }

bool gpu_frame_time(std::int64_t&) { return false; }

std::size_t region_reserved(MemRegion region) {
    if (region != MemRegion::Vram) return 0;
    return shared::vram_target_bytes(pc::eye_targets_on());
}

} // namespace nnh::platform
