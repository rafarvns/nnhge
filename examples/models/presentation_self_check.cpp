// The presentation self-check (presentation_self_check.hpp). -ffp-contract=off (CMakeLists.txt): the console prints the
// PC's bits.

#include "presentation_self_check.hpp"

#include <nnh/checksum.hpp>
#include <nnh/gfx3d.hpp>
#include <nnh/random.hpp>

namespace models {

std::uint32_t presentation_sum() {
    nnh::Random rng(0x040u);
    nnh::Checksum sum;
    const nnh::Vec3 local[4] = {{-1, 0.5f, 0}, {1, 0.5f, 0}, {1, -0.5f, 0}, {-1, -0.5f, 0}}; // a 2 × 1 make_quad
    for (int i = 0; i < kPresentationOps; ++i) {
        nnh::Camera3D c;
        c.position = {rng.range(-20.0f, 20.0f), rng.range(-5.0f, 5.0f), rng.range(-20.0f, 20.0f)};
        const float yaw = rng.range(-3.1f, 3.1f), pitch = rng.range(-1.4f, 1.4f), roll = rng.range(-0.5f, 0.5f);
        c.rotation = nnh::quat_euler(yaw, pitch, roll); // (draws in sequence: argument order is unspecified)
        c.stereo.strength = rng.range(0.0f, 1.0f);
        const nnh::Vec3 ahead = nnh::rotate(c.rotation, {rng.range(-2.0f, 2.0f), rng.range(-1.0f, 1.0f), -rng.range(1.0f, 60.0f)});
        const nnh::Vec3 p = c.position + ahead;
        const nnh::Facing3D facing = i % 2 == 0 ? nnh::Facing3D::Screen : nnh::Facing3D::Axis;
        const nnh::Vec3 axis{rng.range(-0.3f, 0.3f), 1, rng.range(-0.3f, 0.3f)};
        const nnh::Quat q = nnh::gfx3d::facing_rotation(c, p, facing, axis);
        sum.add(q.x), sum.add(q.y), sum.add(q.z), sum.add(q.w);
        const float slider = rng.unit();
        for (const nnh::Vec3 corner : local) {
            const nnh::Vec3 w = p + nnh::rotate(q, corner);
            for (const nnh::Eye eye : {nnh::Eye::Left, nnh::Eye::Right}) {
                const nnh::ScreenPoint s = nnh::gfx3d::to_screen(c, w, eye, slider);
                sum.add(s.pixel.x), sum.add(s.pixel.y), sum.add(s.depth), sum.add(s.in_view);
            }
        }
    }
    return sum.value();
}

} // namespace models
