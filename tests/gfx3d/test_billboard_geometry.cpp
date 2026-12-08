// Billboard geometry (spec 040 FR-3, FR-4, T3.2, AC-1): the facing basis for screen and axis facing (and the fallback),
// rotation and pivot, sizes in pixels through to_screen, per-eye centres, and facing_rotation for a make_quad mesh.

#include <cmath>

#include "gfx3d/billboard_geometry.hpp"
#include "gfx3d/gfx3d_state.hpp"
#include "mesh/mesh_internal.hpp"
#include "test.hpp"

using nnh::Camera3D;
using nnh::Facing3D;
using nnh::Vec2;
using nnh::Vec3;
namespace d = nnh::detail;

namespace {

bool close(Vec3 a, Vec3 b, float eps = 1e-5f) {
    return std::fabs(a.x - b.x) < eps && std::fabs(a.y - b.y) < eps && std::fabs(a.z - b.z) < eps;
}

Camera3D camera_turned(float yaw, float pitch, float roll) {
    Camera3D c;
    c.position = {1, 2, 3};
    c.rotation = nnh::quat_euler(yaw, pitch, roll);
    return c;
}

const float kTurns[5][3] = {{0, 0, 0}, {0.7f, 0, 0}, {-1.2f, 0.4f, 0}, {2.5f, -0.9f, 0.3f}, {0.1f, 1.3f, -2}};

} // namespace

NNH_TEST(screen_facing_normal_is_view_axis) {
    for (const auto& t : kTurns) {
        const Camera3D c = camera_turned(t[0], t[1], t[2]);
        const d::BillboardBasis b = d::billboard_basis(c, Facing3D::Screen, {0, 1, 0}, 0);
        CHECK(close(b.normal, nnh::rotate(c.rotation, {0, 0, 1})));
        CHECK(close(b.right, nnh::rotate(c.rotation, {1, 0, 0})) && close(b.up, nnh::rotate(c.rotation, {0, 1, 0})));
    }
}

NNH_TEST(axis_facing_keeps_axis) {
    for (const auto& t : kTurns) {
        const Camera3D c = camera_turned(t[0], t[1] * 0.5f, t[2]);
        const Vec3 axis{0.2f, 1, -0.1f};
        const d::BillboardBasis b = d::billboard_basis(c, Facing3D::Axis, axis, 0.7f); // rotation is ignored
        CHECK(close(b.up, nnh::normalize(axis)));
        CHECK(std::fabs(nnh::dot(b.normal, b.up)) < 1e-5f && std::fabs(nnh::dot(b.right, b.up)) < 1e-5f);
        CHECK(nnh::dot(b.normal, nnh::rotate(c.rotation, {0, 0, 1})) > 0); // towards the camera
        CHECK(close(nnh::cross(b.right, b.up), b.normal));               // right-handed
    }
}

NNH_TEST(axis_parallel_to_view_falls_back) {
    const Camera3D c = camera_turned(0.3f, -0.4f, 0);
    const Vec3 forward = nnh::rotate(c.rotation, {0, 0, -1});
    const d::BillboardBasis a = d::billboard_basis(c, Facing3D::Axis, forward * 3.0f, 0);
    const d::BillboardBasis s = d::billboard_basis(c, Facing3D::Screen, {0, 1, 0}, 0);
    CHECK(close(a.right, s.right) && close(a.up, s.up) && close(a.normal, s.normal));
}

NNH_TEST(rotation_and_pivot_move_corners) {
    const Camera3D c; // looking down −z: right +x, up +y
    Vec3 k[4];
    d::billboard_corners({0, 0, 0}, {2, 1}, {0.5f, 0.5f}, d::billboard_basis(c, Facing3D::Screen, {}, 0), k);
    CHECK(close(k[0], {-1, 0.5f, 0}) && close(k[1], {1, 0.5f, 0}) && close(k[2], {1, -0.5f, 0}) &&
          close(k[3], {-1, -0.5f, 0})); // TL, TR, BR, BL
    d::billboard_corners({5, 0, 0}, {2, 1}, {0, 1}, d::billboard_basis(c, Facing3D::Screen, {}, 0), k);
    CHECK(close(k[3], {5, 0, 0}) && close(k[1], {7, 1, 0})); // the bottom-left corner at the position
    d::billboard_corners({0, 0, 0}, {2, 1}, {0.5f, 0.5f}, d::billboard_basis(c, Facing3D::Screen, {}, nnh::kQuarterTurn), k);
    CHECK(close(k[1], {-0.5f, 1, 0})); // a quarter turn counter-clockwise: the top-right corner goes up-left
    CHECK(std::fabs(d::billboard_radius({2, 1}, {0.5f, 0.5f}) - std::sqrt(1.25f)) < 1e-6f);
    CHECK(std::fabs(d::billboard_radius({2, 1}, {0, 1}) - std::sqrt(5.0f)) < 1e-6f);
}

NNH_TEST(pixel_size_16_at_three_distances) {
    for (int ortho = 0; ortho < 2; ++ortho) {
        Camera3D c = camera_turned(0.4f, -0.2f, 0);
        if (ortho == 1) c.projection = nnh::Projection::Orthographic;
        const Vec3 forward = nnh::rotate(c.rotation, {0, 0, -1}), right = nnh::rotate(c.rotation, {1, 0, 0});
        for (const float dist : {2.0f, 15.0f, 80.0f}) {
            const Vec3 p = c.position + forward * dist + right * 0.1f;
            const float depth = nnh::gfx3d::to_screen(c, p).depth;
            const Vec2 w = d::pixels_to_world(c, {16, 16}, depth);
            Vec3 k[4];
            d::billboard_corners(p, w, {0.5f, 0.5f}, d::billboard_basis(c, Facing3D::Screen, {}, 0), k);
            const nnh::ScreenPoint tl = nnh::gfx3d::to_screen(c, k[0]), tr = nnh::gfx3d::to_screen(c, k[1]),
                                   bl = nnh::gfx3d::to_screen(c, k[3]);
            CHECK(std::fabs((tr.pixel.x - tl.pixel.x) - 16) < 0.01f);
            CHECK(std::fabs((bl.pixel.y - tl.pixel.y) - 16) < 0.01f);
        }
    }
}

NNH_TEST(pixel_size_keeps_position_depth) {
    const Camera3D c = camera_turned(-0.6f, 0.1f, 0.2f);
    const Vec3 p = c.position + nnh::rotate(c.rotation, {0.3f, -0.2f, -12});
    const nnh::ScreenPoint at = nnh::gfx3d::to_screen(c, p);
    Vec3 k[4];
    d::billboard_corners(p, d::pixels_to_world(c, {16, 16}, at.depth), {0.5f, 0.5f},
                         d::billboard_basis(c, Facing3D::Screen, {}, 0), k);
    for (const Vec3 corner : k) CHECK(std::fabs(nnh::gfx3d::to_screen(c, corner).depth - at.depth) < 1e-4f);
}

NNH_TEST(per_eye_center_equals_point) {
    Camera3D c = camera_turned(0.2f, 0.1f, 0);
    c.stereo.strength = 0.5f;
    const Vec3 p = c.position + nnh::rotate(c.rotation, {0.5f, 0.2f, -7});
    Vec3 k[4];
    d::billboard_corners(p, {1.5f, 1}, {0.5f, 0.5f}, d::billboard_basis(c, Facing3D::Screen, {}, 0.3f), k);
    for (const nnh::Eye eye : {nnh::Eye::Left, nnh::Eye::Right}) {
        Vec2 sum{};
        for (const Vec3 corner : k) sum = sum + nnh::gfx3d::to_screen(c, corner, eye, 1).pixel * 0.25f;
        const nnh::ScreenPoint want = nnh::gfx3d::to_screen(c, p, eye, 1);
        CHECK(std::fabs(sum.x - want.pixel.x) < 1e-3f && std::fabs(sum.y - want.pixel.y) < 1e-3f);
    }
}

NNH_TEST(facing_rotation_matches_corners) {
    for (const auto& t : kTurns) {
        const Camera3D c = camera_turned(t[0], t[1] * 0.5f, t[2]);
        const Vec3 p{4, -1, -6};
        for (const Facing3D f : {Facing3D::Screen, Facing3D::Axis}) {
            const Vec3 axis{0.1f, 1, 0.3f};
            const nnh::Quat q = nnh::gfx3d::facing_rotation(c, p, f, axis);
            Vec3 k[4];
            d::billboard_corners(p, {2, 1}, {0.5f, 0.5f}, d::billboard_basis(c, f, axis, 0), k);
            // make_quad's corners (size 2 × 1, pivot centred): TL (−1, ½, 0), TR, BR, BL.
            const Vec3 local[4] = {{-1, 0.5f, 0}, {1, 0.5f, 0}, {1, -0.5f, 0}, {-1, -0.5f, 0}};
            for (int i = 0; i < 4; ++i) CHECK(close(p + nnh::rotate(q, local[i]), k[i], 1e-4f));
        }
    }
}

NNH_TEST(region_uv_over_the_texture) {
    float uv[4];
    d::region_uv({16, 8, 32, 16}, 64, 32, uv);
    CHECK(uv[0] == 0.25f && uv[1] == 0.25f && uv[2] == 0.75f && uv[3] == 0.75f);
    d::region_uv({}, 64, 32, uv);
    CHECK(uv[0] == 0 && uv[1] == 0 && uv[2] == 1 && uv[3] == 1);
    d::region_uv({4, 4, 8, 8}, 0, 0, uv); // no texture: the whole 0..1
    CHECK(uv[0] == 0 && uv[3] == 1);
}
