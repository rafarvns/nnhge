// PC platform only (spec 038 FR-2, FR-8, FR-13, D71): the simulator's frame times are not judged, it can't tell the GPU's
// time, and it reports the VRAM the 3DS's render targets would hold. Linked into nnh_conformance_pc (headless).

#include "nnh/platform/memory.hpp"
#include "nnh/platform/system.hpp"
#include "nnh/platform/video.hpp"
#include "target_bytes.hpp"
#include "test.hpp"

namespace platform = nnh::platform;

NNH_TEST(pc_frame_times_not_judged_gpu_unknown) {
    CHECK(!platform::frame_times_judged());
    std::int64_t ns = 7;
    CHECK(!platform::gpu_frame_time(ns));
    CHECK(ns == 7);
}

NNH_TEST(pc_reports_3ds_target_bytes) {
    // 2D only (no video3d_init here): citro2d's two screen targets, RGBA8 + a 16-bit depth buffer each.
    CHECK(platform::region_reserved(nnh::MemRegion::Vram) == 240u * 400u * 6u + 240u * 320u * 6u);
    CHECK(platform::region_reserved(nnh::MemRegion::Heap) == 0);
    CHECK(platform::region_reserved(nnh::MemRegion::Linear) == 0);
    // With 3D on, the 3DS replaces the top one with two eye targets (RGBA8 + DEPTH24_STENCIL8).
    CHECK(platform::shared::vram_target_bytes(true) == 2u * 240u * 400u * 8u + 240u * 320u * 6u);
}
