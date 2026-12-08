#pragma once
// Billboard geometry (spec 040 FR-3, FR-4, D64): the facing basis, sizes in pixels, corners, the bounding radius and a
// texture region's coordinates. Internal; pure (billboard_geometry.cpp), the same bits everywhere (-ffp-contract=off).
// Every billboard faces the centre camera's orientation, whatever the eye (stereo: flat at its position's depth).

#include "nnh/gfx3d.hpp"

namespace nnh::detail {

/// The directions a billboard's quad spans: x along `right`, y along `up`, facing along `normal` (towards the camera).
struct BillboardBasis {
    Vec3 right{1, 0, 0};
    Vec3 up{0, 1, 0};
    Vec3 normal{0, 0, 1};
};

/// Screen facing: the camera's right, up and back vectors, right and up turned by `rotation` (radians,
/// counter-clockwise on the screen). Axis facing: up along `axis` (normalised), right = up × the camera's back vector
/// (normalised), normal = right × up; `rotation` is ignored; an axis within ~0.06° of the view axis falls back to
/// Screen facing without rotation.
BillboardBasis billboard_basis(const Camera3D& camera, Facing3D facing, Vec3 axis, float rotation);

/// FR-4: the world size that `pixels` measure on the top screen at view depth `depth` (perspective:
/// px × depth × 2·tan(fov/2) / 240; orthographic: px × ortho_height / 240).
Vec2 pixels_to_world(const Camera3D& camera, Vec2 pixels, float depth);

/// The quad's corners: top-left, top-right, bottom-right, bottom-left; `pivot` (0..1 from the top-left) at `position`.
void billboard_corners(Vec3 position, Vec2 size, Vec2 pivot, const BillboardBasis& basis, Vec3 out[4]);

/// The distance from the pivot to the farthest corner (the bounding sphere's radius about the position).
float billboard_radius(Vec2 size, Vec2 pivot);

/// A region's texture coordinates over a `width` × `height` texture: u0, v0, u1, v1 (v = 0 at the image's top). An
/// empty region, or no texture (a size of 0), gives the whole 0..1.
void region_uv(Region region, int width, int height, float out[4]);

} // namespace nnh::detail
