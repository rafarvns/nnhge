// Billboard geometry (billboard_geometry.hpp, spec 040 FR-3/FR-4) and gfx3d::facing_rotation. Angles through sin_cos,
// -ffp-contract=off: the same bits on PC and 3DS.

#include "gfx3d/billboard_geometry.hpp"

namespace nnh {
namespace detail {
namespace {

constexpr float kTopHeight = 240.0f;

Vec3 unit(Vec3 v) {
    const float l = __builtin_sqrtf(dot(v, v));
    return {v.x / l, v.y / l, v.z / l};
}

} // namespace

BillboardBasis billboard_basis(const Camera3D& camera, Facing3D facing, Vec3 axis, float rotation) {
    const Mat4 r = to_mat4(camera.rotation); // columns: the camera's right, up and back in the world
    const Vec3 right{r.m[0], r.m[1], r.m[2]}, up{r.m[4], r.m[5], r.m[6]}, back{r.m[8], r.m[9], r.m[10]};
    BillboardBasis b{right, up, back};
    if (facing == Facing3D::Axis) {
        const Vec3 a = unit(axis);
        const Vec3 x = cross(a, back);
        if (dot(x, x) > 1e-6f) { // else the axis lies along the view: Screen facing
            b.up = a;
            b.right = unit(x);
            b.normal = cross(b.right, b.up);
        }
        return b;
    }
    if (rotation != 0.0f) {
        const SinCos t = sin_cos(rotation);
        b.right = right * t.cos + up * t.sin;
        b.up = up * t.cos - right * t.sin;
    }
    return b;
}

Vec2 pixels_to_world(const Camera3D& camera, Vec2 pixels, float depth) {
    if (camera.projection == Projection::Orthographic) {
        const float k = camera.ortho_height / kTopHeight;
        return {pixels.x * k, pixels.y * k};
    }
    const SinCos h = sin_cos(camera.fov_y * 0.5f);
    const float k = (depth * (2.0f * (h.sin / h.cos))) / kTopHeight;
    return {pixels.x * k, pixels.y * k};
}

void billboard_corners(Vec3 p, Vec2 size, Vec2 pivot, const BillboardBasis& b, Vec3 out[4]) {
    const float x0 = -pivot.x * size.x, x1 = (1.0f - pivot.x) * size.x;
    const float y0 = pivot.y * size.y, y1 = (pivot.y - 1.0f) * size.y; // top, bottom
    out[0] = p + b.right * x0 + b.up * y0;
    out[1] = p + b.right * x1 + b.up * y0;
    out[2] = p + b.right * x1 + b.up * y1;
    out[3] = p + b.right * x0 + b.up * y1;
}

float billboard_radius(Vec2 size, Vec2 pivot) {
    const float dx0 = pivot.x * size.x, dx1 = (1.0f - pivot.x) * size.x;
    const float dy0 = pivot.y * size.y, dy1 = (1.0f - pivot.y) * size.y;
    const float dx = dx0 > dx1 ? dx0 : dx1, dy = dy0 > dy1 ? dy0 : dy1;
    return __builtin_sqrtf(dx * dx + dy * dy);
}

void region_uv(Region region, int width, int height, float out[4]) {
    if (region.empty() || width <= 0 || height <= 0) {
        out[0] = out[1] = 0.0f, out[2] = out[3] = 1.0f;
        return;
    }
    const float w = static_cast<float>(width), h = static_cast<float>(height);
    out[0] = static_cast<float>(region.x) / w;
    out[1] = static_cast<float>(region.y) / h;
    out[2] = static_cast<float>(region.x + region.w) / w;
    out[3] = static_cast<float>(region.y + region.h) / h;
}

} // namespace detail

Quat gfx3d::facing_rotation(const Camera3D& camera, Vec3 position, Facing3D facing, Vec3 axis) {
    static_cast<void>(position); // every billboard faces the camera's orientation (parallel to the picture)
    if (facing == Facing3D::Screen) return camera.rotation;
    const detail::BillboardBasis b = detail::billboard_basis(camera, facing, axis, 0);
    return look_rotation(b.normal * -1.0f, b.up);
}

} // namespace nnh
