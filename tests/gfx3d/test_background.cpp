// Spec 040 FR-12 (T1.4, AC-7): a background draw's view — the camera's rotation alone, scaled about the eye so its
// sphere lies between the planes — moves only with the camera's rotation, keeps its picture, and in stereo sits at the
// parallax of infinity.

#include <cmath>

#include "gfx3d/gfx3d_state.hpp"
#include "gfx3d/pass3d.hpp"
#include "test.hpp"

using nnh::Mat4;
using nnh::Vec3;
using nnh::Vec4;

namespace {

/// Pixel x, y of a view-space point through a projection (the top screen's 400×240).
nnh::Vec2 pixel(const Mat4& projection, const Mat4& view, Vec3 p) {
    const Vec3 v = nnh::transform_point(view, p);
    const Vec4 c = projection * Vec4{v.x, v.y, v.z, 1};
    return {(c.x / c.w + 1.0f) * 200.0f, (1.0f - c.y / c.w) * 120.0f};
}

nnh::Camera3D turned_camera() {
    nnh::Camera3D cam;
    cam.rotation = nnh::quat_euler(0.4f, -0.2f, 0.05f);
    return cam;
}

} // namespace

NNH_TEST(rotation_only_view_ignores_position) {
    nnh::Camera3D a = turned_camera(), b = turned_camera();
    a.position = {0, 0, 0};
    b.position = {40, -7, 300};
    const Mat4 va = nnh::detail::background_view(nnh::detail::camera_view(a), 1.0f);
    const Mat4 vb = nnh::detail::background_view(nnh::detail::camera_view(b), 1.0f);
    for (int i = 0; i < 16; ++i) CHECK(std::fabs(va.m[i] - vb.m[i]) < 1e-6f);
    const Mat4 p = nnh::detail::camera_projection(a);
    const nnh::Vec2 pa = pixel(p, va, {0.3f, 0.2f, -1}), pb = pixel(p, vb, {0.3f, 0.2f, -1});
    CHECK(std::fabs(pa.x - pb.x) < 1e-3f && std::fabs(pa.y - pb.y) < 1e-3f);
}

NNH_TEST(scaled_sphere_inside_planes_radius_1_and_10000) {
    for (const float radius : {1.0f, 10000.0f}) {
        const float k = nnh::detail::background_scale({{0, 0, 0}, radius}, 100.0f);
        CHECK(radius * k <= 100.0f * 0.9f + 1e-3f && radius * k > 50.0f); // far from the near plane, inside the far
    }
    const float k = nnh::detail::background_scale({{0, 30, 0}, 10}, 100.0f); // a sun off to the side
    CHECK((30 + 10) * k <= 90.0f + 1e-3f);
}

NNH_TEST(scaled_picture_unchanged) {
    const nnh::Camera3D cam = turned_camera();
    const Mat4 p = nnh::detail::camera_projection(cam);
    const Mat4 v1 = nnh::detail::background_view(nnh::detail::camera_view(cam), 1.0f);
    const Mat4 vk = nnh::detail::background_view(nnh::detail::camera_view(cam), 0.009f);
    const Vec3 points[3] = {{0.2f, 0.1f, -1}, {-0.4f, 0.3f, -0.8f}, {0.05f, -0.5f, -0.6f}};
    for (const Vec3 q : points) {
        const nnh::Vec2 a = pixel(p, v1, q), b = pixel(p, vk, q);
        CHECK(std::fabs(a.x - b.x) < 1e-3f && std::fabs(a.y - b.y) < 1e-3f);
    }
}

NNH_TEST(eyes_differ_by_parallax_of_infinity) {
    nnh::Camera3D cam;
    cam.position = {3, 1, 8};
    const nnh::detail::Eyes eyes = nnh::detail::make_eyes(cam, 1.0f);
    CHECK(eyes.count == 2);
    // A direction far away (the limit of infinity) through the eyes' full views, against the background's views of a
    // small sphere around the camera: the same pixels in each eye.
    const Vec3 dir = nnh::normalize(Vec3{0.2f, 0.1f, -1});
    for (int e = 0; e < 2; ++e) {
        const Mat4 bg = nnh::detail::background_view(eyes.eye[e].view, 0.5f);
        const nnh::Vec2 near_px = pixel(eyes.eye[e].projection, bg, dir);
        const nnh::Vec2 far_px = pixel(eyes.eye[e].projection, eyes.eye[e].view, cam.position + dir * 1.0e6f);
        CHECK(std::fabs(near_px.x - far_px.x) < 0.05f && std::fabs(near_px.y - far_px.y) < 0.05f);
    }
    const nnh::Vec2 l = pixel(eyes.eye[0].projection, nnh::detail::background_view(eyes.eye[0].view, 1), dir);
    const nnh::Vec2 r = pixel(eyes.eye[1].projection, nnh::detail::background_view(eyes.eye[1].view, 1), dir);
    CHECK(l.x != r.x); // the eyes differ (by the parallax of infinity)
}
