#pragma once
// The 3D pass's pieces (spec 026): lights in view space, culling, order, draws for the platform. Internal; pure
// functions of their inputs (tested in tests/gfx3d/).

#include <cstdint>

#include "gfx3d/gfx3d_state.hpp"
#include "nnh/platform/video3d.hpp"

namespace nnh::detail {

/// eye_setup.cpp (FR-14, plan P12): the pictures a frame draws for a camera at a slider value (0..1). One eye — the
/// camera's own matrices, bit for bit — when the slider is 0, the camera is orthographic or its stereo is off; else
/// two, moved by ∓separation/2 along the camera's right (separation = slider × strength, strength 0 = focal / 20),
/// each with the camera's perspective made off-axis so the focal plane lands on the same pixels in both eyes.
struct EyeView {
    Mat4 view;
    Mat4 projection;
    float offset = 0;     ///< along the camera's right, world units (left eye negative)
    float near_plane = 0; ///< the projection's near plane: the camera's, or spec 041's comfort depth (the fog's table)
};
struct Eyes {
    int count = 1;
    EyeView eye[2];
};
Eyes make_eyes(const Camera3D& camera, float slider);

/// lighting.cpp: ambient and lights (directions normalised, positions moved) into the pass, in view space.
void lights_to_view(const Lighting& lighting, const Mat4& view, platform::Pass3D& pass);

/// cull.cpp: a view-space frustum of a camera; a sphere (view-space centre) inside it or straddling it.
struct Frustum {
    bool ortho = false;
    float near_plane = 0, far_plane = 0;
    float tx = 0, ty = 0; ///< perspective: tan(half fov) × aspect, tan(half fov); ortho: half width, half height
    float kx = 1, ky = 1; ///< perspective: √(1 + tx²), √(1 + ty²)
    // An eye's off-axis frustum (stereo): x − ahead·sx lies within ±ahead·tx; the side planes' √(1 + slope²).
    float sx = 0;         ///< 0 for the centre camera (then the symmetric test, bit for bit)
    float kl = 1, kr = 1;
};
Frustum make_frustum(const Camera3D& camera);
bool sphere_visible(const Frustum& f, Vec3 view_center, float radius);

/// The frame's culling (FR-20, plan P11): the centre camera's frustum in mono; in stereo each eye's off-axis frustum,
/// a sphere kept when either eye sees it. Spheres are given in the centre camera's view space.
struct EyeCull {
    int count = 1;
    Frustum frustum[2];
    float offset[2] = {0, 0}; ///< each eye's x in the centre view
};
EyeCull make_eye_cull(const Camera3D& camera, const Eyes& eyes);
bool sphere_in_eyes(const EyeCull& cull, Vec3 view_center, float radius);

/// order.cpp: writes the submission order of `count` draws (up to 2 × count entries): the visible background draws
/// (group 1, spec 040) in call order; every visible world draw (group 0) in call order (its opaque and cut-out parts);
/// the world draws with `blended[i]` sorted back to front by `depth` (view z, most negative first), ties in call order;
/// the visible overlays (group 2) in call order. `group` null = every draw in the world (spec 026's order, bit for bit).
struct Order {
    int background = 0; ///< order[0, background): call order (spec 040)
    int opaque = 0;     ///< order[background, + opaque): call order
    int blended = 0;    ///< then: back to front
    int overlay = 0;    ///< then: call order (spec 040)
};
Order order_draws(const bool* visible, const bool* blended, const float* depth, int count, std::uint16_t* order,
                  std::uint16_t* scratch, const std::uint8_t* group = nullptr);

/// background.cpp (spec 040 FR-12): the factor that scales a background draw's sphere (relative to the camera's
/// position) about the eye to lie within 0.9 × far (the picture doesn't change).
float background_scale(const Sphere& sphere, float far_plane);
/// The view of a background draw: `eye_view`'s rotation alone (its translation, the eye's offset included, dropped, so
/// both eyes see it at the parallax of infinity) × a uniform scale `scale`.
Mat4 background_view(const Mat4& eye_view, float scale);

/// submit3d.cpp: the platform draw of `submesh` of a record: model-view with the quantisation decode folded in,
/// normal matrix, uv decode, material resolved (override or the submesh's, tint, texture handle). @return false when
/// the mesh or texture is gone (the draw is skipped; a stale texture draws untextured instead).
struct MeshRecord;
bool make_draw(const DrawRecord& record, const MeshRecord& mesh, int submesh, const Mat4& view, platform::Draw3D& out);
/// The material a record draws `submesh` with.
const Material3D& draw_material(const DrawRecord& record, const MeshRecord& mesh, int submesh);
/// Spec 040's part of a platform draw: depth mode 1 for background and overlay draws, the fade pairs, for a draw that
/// fades this frame (kRecordFading) an opaque or cut-out state turned blended; part B: the saturation (the record's or
/// `screen_saturation`) and no fog for a background draw.
void apply_presentation(const DrawRecord& record, const float fade[4], float screen_saturation, platform::Draw3D& out);
/// The normal matrix of `m` (inverse transpose of its 3×3, rows), identity when singular.
void normal_matrix(const Mat4& m, float out[9]);
/// A model-view's rows 0..2 with a quantisation decode folded in: mv × T(offset) × S(scale).
void fold_decode(const Mat4& model_view, const float scale[3], const float offset[3], float out[12]);
/// A material for the platform: the tint multiplied into the base colour, the texture's platform handle (a destroyed
/// texture draws untextured and asserts).
void resolve_material(const Material3D& material, Color tint, platform::Material3DGpu& out);

/// fog.cpp (spec 040 part B, D65): the pass's fog fields from the screen's fog and the planes of the eye's projection
/// (near_plane: EyeView::near_plane, which the 3DS's depth map follows; fog off: the pass as before).
void fog_to_pass(const Fog3D& fog, float near_plane, float far_plane, platform::Pass3D& pass);
/// The contract's saturation of a record: its own factor (≥ 0) or else the screen's, as round(s × 255).
std::uint8_t saturation_byte(float record_saturation, float screen_saturation);

/// pass_draws.cpp: one eye's 3D pass: begin with its projection and lights, background draws (rotation-only, scaled
/// views), world opaque and cut-out parts, world blended and additive parts, overlays, end. Counts triangles per eye
/// and, for eye 0, submissions.
void eye_pass(State3D& g, Screen screen, const EyeView& eye_view, int eye, const Order& order, bool below_2d);

} // namespace nnh::detail
