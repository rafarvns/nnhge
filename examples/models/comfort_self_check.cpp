// The comfort self-check (comfort_self_check.hpp). -ffp-contract=off (CMakeLists.txt): the console prints the PC's
// bits.

#include "comfort_self_check.hpp"

#include <nnh/checksum.hpp>
#include <nnh/gfx3d.hpp>
#include <nnh/random.hpp>
#include <nnh/stereo.hpp>

namespace models {

std::uint32_t comfort_sum() {
    nnh::Random rng(0x041u);
    nnh::Checksum sum;
    for (int i = 0; i < kComfortOps; ++i) {
        nnh::Camera3D c;
        c.fov_y = rng.range(0.6f, 1.6f);
        c.near_plane = rng.range(0.05f, 0.5f);
        c.far_plane = rng.range(50.0f, 400.0f);
        if (i % 3 == 0) {
            // Two draws in one call's arguments would run in the compiler's order (right to left on the PC's GCC, left
            // to right on the 3DS's): named first, they run in one order everywhere.
            const float screen_depth = rng.range(2.0f, 12.0f);
            const float max_infinity_pixels = rng.range(4.0f, 14.0f);
            nnh::gfx3d::set_stereo_intent(c, screen_depth, max_infinity_pixels);
        } else {
            c.stereo.focal_distance = rng.range(2.0f, 12.0f);
            c.stereo.strength = rng.range(0.0f, 0.8f);
        }
        c.stereo.max_pop_out = i % 2 == 0 ? rng.range(2.0f, 12.0f) : 0.0f;
        c.stereo.max_behind = i % 5 == 0 ? rng.range(3.0f, 10.0f) : 0.0f;
        c.stereo.comfort_fade = rng.range(0.0f, 4.0f);
        sum.add(c.stereo.strength);
        const float slider = rng.unit();
        const float depth = rng.range(0.2f, 80.0f);
        const float p = nnh::gfx3d::parallax(c, depth, slider);
        sum.add(p);
        float back = -1;
        sum.add(nnh::gfx3d::depth_at_parallax(c, p, slider, back));
        sum.add(back);
        sum.add(nnh::gfx3d::pixels_per_unit(c, depth));
        const nnh::Vec2 v = nnh::gfx3d::visible_size(c, depth);
        sum.add(v.x), sum.add(v.y);
        sum.add(nnh::gfx3d::comfort_depth(c, slider));
        const nnh::stereo::EyeShift s = nnh::stereo::eye_shift(p);
        sum.add(s.left), sum.add(s.right);
    }
    return sum.value();
}

} // namespace models
