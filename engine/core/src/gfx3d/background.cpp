// Background draws (pass3d.hpp, spec 040 FR-12, D64): the camera's rotation alone, scaled uniformly about the eye so
// the draw's sphere lies inside the far plane. A uniform scale about the eye leaves every projected point where it was;
// dropping the view's translation (the eye's offset with it) leaves the eyes' off-axis projections to separate the
// pictures by exactly the parallax of infinity. -ffp-contract=off.

#include "gfx3d/pass3d.hpp"

namespace nnh::detail {

float background_scale(const Sphere& s, float far_plane) {
    const float reach = __builtin_sqrtf(dot(s.center, s.center)) + s.radius;
    return reach > 1e-6f ? (0.9f * far_plane) / reach : 1.0f;
}

Mat4 background_view(const Mat4& eye_view, float scale) {
    Mat4 v = eye_view;
    v.m[12] = v.m[13] = v.m[14] = 0.0f;
    for (int col = 0; col < 3; ++col)
        for (int row = 0; row < 3; ++row) v.m[col * 4 + row] = v.m[col * 4 + row] * scale;
    return v;
}

} // namespace nnh::detail
