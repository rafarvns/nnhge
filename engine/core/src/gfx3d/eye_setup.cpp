// Per-eye cameras (pass3d.hpp make_eyes, spec 026 FR-14, plan P12). An eye at `d` along the camera's right sees the
// world through view_e = T(−d) × view (one subtraction on the view's x translation) and an off-axis projection: the
// mono perspective with P[0][2] = −P[0][0] × d / focal, so a point on the focal plane (view z = −focal) lands on the
// same NDC x in both eyes; nearer points cross (in front of the screen), farther ones don't (behind it).
// Spec 041 (D67): the separation is capped by max_behind (comfort.cpp), and with max_pop_out each eye's projection
// uses the comfort depth as its near plane, so nothing nearer is drawn. Without limits: spec 026's matrices bit for
// bit. -ffp-contract=off: the same bits on PC and 3DS.

#include "gfx3d/comfort.hpp"
#include "gfx3d/pass3d.hpp"

namespace nnh::detail {

Eyes make_eyes(const Camera3D& c, float slider) {
    Eyes e;
    e.eye[0].view = camera_view(c);
    e.eye[0].projection = camera_projection(c);
    e.eye[0].near_plane = c.near_plane;
    const float half = stereo_separation(c, slider) * 0.5f;
    if (!(half > 0.0f)) return e;
    e.count = 2;
    const ComfortPair comfort = comfort_pair(c, slider);
    if (comfort.cut > 0.0f) {
        const float far_cap = c.far_plane * 0.999f; // a comfort depth past the far plane leaves an empty picture
        e.eye[0].near_plane = comfort.cut < far_cap ? comfort.cut : far_cap;
        e.eye[0].projection = perspective(c.fov_y, 400.0f / 240.0f, e.eye[0].near_plane, c.far_plane);
    }
    e.eye[1] = e.eye[0];
    for (int i = 0; i < 2; ++i) {
        EyeView& v = e.eye[i];
        v.offset = i == 0 ? -half : half;
        v.view.m[12] = v.view.m[12] - v.offset;
        v.projection.m[8] = -(v.projection.m[0] * v.offset) / c.stereo.focal_distance;
    }
    return e;
}

} // namespace nnh::detail
