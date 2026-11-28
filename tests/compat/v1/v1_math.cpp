// Frozen 1.x compatibility check (spec 034 FR-12; README.md): 2D values (<nnh/math.hpp>) and 3D math as plain
// values
// (<nnh/math3d.hpp>, spec 026; stable, unlike the experimental 3D drawing), written against docs/api/math.md
// and math3d.md. Compiled, never run.

#include <nnh/math.hpp>
#include <nnh/math3d.hpp>

namespace compat_v1 {

float flat(nnh::Vec2 a, nnh::Vec2 b) {
    nnh::Vec2 c = a + b * 2.0f - (-a);
    c += {1, 1};
    const nnh::Rect box{0, 0, 16, 16};
    const nnh::Region frame{0, 0, 8, 8};
    return c.x + c.y + box.w + static_cast<float>(frame.w);
}

float space() {
    const nnh::Transform3D ship{.position = {0, 1, 0},
                                .rotation = nnh::quat_axis_angle({0, 1, 0}, nnh::kQuarterTurn)};
    const nnh::Mat4 model = nnh::to_mat4(ship);
    const nnh::Vec3 nose = nnh::transform_point(model, {0, 0, -1});
    const nnh::Mat4 view = nnh::look_at({0, 2, 5}, {0, 0, 0});
    const nnh::Mat4 projection = nnh::perspective(1.0f, 400.0f / 240.0f, 0.1f, 100.0f);
    const nnh::Quat half = nnh::slerp(ship.rotation, nnh::Quat{}, 0.5f);
    (void)(projection * view);
    return nnh::dot(nose, nnh::cross({1, 0, 0}, {0, 1, 0})) + nnh::length(nnh::normalize(nose)) + half.w;
}

} // namespace compat_v1
