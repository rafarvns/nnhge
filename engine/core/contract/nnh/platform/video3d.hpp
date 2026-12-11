#pragma once
/// @file nnh/platform/video3d.hpp
/// Platform contract — 3D (spec 026, decision D43). Implemented by every platform library, called only by nnh::core's
/// 3D module (so a 2D-only game links none of it). Not for games. See docs/architecture/rendering.md.
///
/// Core does every decision (culling, order, matrices, materials resolved, lights in view space) and calls, per frame
/// and screen with 3D draws: begin_3d → draw_3d × n (spec 040's background draws first, then opaque and cut-out, then
/// blended and additive back to front, then overlays) → end_3d, between the screen's draw_2d calls. Nothing here
/// allocates after video3d_init, mesh_create and mesh_create_dynamic.

#include <cstddef>
#include <cstdint>

#include "nnh/gfx.hpp"
#include "nnh/platform/video.hpp"

namespace nnh::platform {

/// A mesh as the platform knows it (0 = none).
using MeshHandle = std::uintptr_t;

struct Video3DConfig {
    int max_draws = 0; ///< 3D draws per frame (AppConfig::gfx.max_draws_3d), > 0
};

/// Sets up 3D for the top screen: depth targets, shader, lighting tables, per-eye buffers. Called once by core's gfx
/// init when 3D is on. @return false (and last_error()) when it can't (no memory).
bool video3d_init(const Video3DConfig& config);
/// Undoes video3d_init (core destroys every mesh first).
void video3d_shutdown();
/// Debug/Development: the backend's own check of its fixed transforms, as a log line core prints after
/// video3d_init ("3d tilt: PASS ..." / "3d tilt: FAIL ..."), or nullptr when it has none.
const char* video3d_self_test();

/// Quantised vertices and 16-bit indices in the .nnhmesh layout (D42): position int16×4 · normal int8×4 ·
/// [uv int16×2 when flags & 1] · [colour u8×4 when flags & 2]; stride 12, 16 or 20.
struct MeshUpload {
    const void* vertices = nullptr;
    std::uint32_t vertex_count = 0;
    std::uint8_t stride = 12;
    std::uint8_t flags = 0;
    const std::uint16_t* indices = nullptr;
    std::uint32_t index_count = 0;
};
struct MeshInfo {
    MeshHandle handle = 0;
    std::size_t bytes = 0; ///< memory the console uses for it (core accounts it as Linear, tag meshes)
};
/// Copies a mesh's data where the GPU reads it (3DS: linear memory, cache flushed). Load time only (may allocate).
/// @return false (and last_error()) when out of memory.
bool mesh_create(const MeshUpload& upload, MeshInfo& out);
/// Frees a mesh. Core calls it only when no submitted frame uses it.
void mesh_destroy(MeshHandle handle);

/// Spec 040: a mesh whose vertices core rewrites every frame (billboard quads): room for `vertex_capacity` vertices of
/// the 20-byte layout (flags 3: position, normal, uv, colour) and the fixed `indices`. Load time only (may allocate).
/// mesh_destroy() frees it. @return false (and last_error()) when out of memory.
bool mesh_create_dynamic(std::uint32_t vertex_capacity, const std::uint16_t* indices, std::uint32_t index_count,
                         MeshInfo& out);
/// The memory core writes this frame's vertices into, before the frame's first begin_3d. Core alternates two dynamic
/// meshes by frame, so a mesh is never written while the GPU may read it.
void* mesh_dynamic_vertices(MeshHandle handle);
/// The first `vertex_count` vertices were written (3DS: the data cache is flushed for the GPU).
void mesh_dynamic_written(MeshHandle handle, std::uint32_t vertex_count);

inline constexpr int kMaxLights3D = 4;

/// A light in view space. Directional: `vector` = unit direction towards the light. Point: `vector` = position; the
/// falloff is (1 − d/range)², zero beyond `range` (inv_range = 1 / range).
struct Light3DGpu {
    std::uint8_t kind = 0; ///< 0 directional, 1 point
    float vector[3] = {0, 0, 1};
    float color[3] = {1, 1, 1}; ///< diffuse and specular colour, 0..1
    float inv_range = 0;
};

/// One eye's 3D pass on a screen.
struct Pass3D {
    std::uint8_t eye = 0;   ///< 0 left (and mono), 1 right
    float projection[16] = {}; ///< column-major, OpenGL clip space (depth −1..1); the backend maps depth and rotation
    float ambient[3] = {0.3f, 0.3f, 0.3f};
    Light3DGpu lights[kMaxLights3D];
    int light_count = 0;
    bool below_2d = false; ///< 2D was drawn on this screen before the pass (the colour buffer isn't just the clear)
    Color clear{};         ///< the screen's clear colour
    /// Spec 040 part B (FR-8): linear fog towards `fog_color` from view depth `fog_start` to `fog_end`, through the
    /// shared table (raster3d/fog_table.hpp) over `fog_near`..`fog_far`, the planes of this pass's projection (the
    /// eye's near plane: spec 041's comfort depth when it moves it); draws whose material has
    /// `fog = false` aren't fogged. false = no fog (the pass as before).
    bool fog = false;
    Color fog_color{};
    float fog_start = 0, fog_end = 1;
    float fog_near = 0, fog_far = 1;
};

/// A resolved material (FR-9/FR-10): textures as platform handles, colours 0..1 with the tint folded into base.
struct Material3DGpu {
    TextureHandle texture = 0; ///< 0 = untextured
    float base[4] = {1, 1, 1, 1};
    float specular[3] = {0, 0, 0};
    std::uint8_t shininess = 3;    ///< level 0..7: exponent 2^(level + 1)
    std::uint8_t alpha = 0;        ///< 0 opaque, 1 cut-out, 2 blend, 3 add (spec 040: colour × alpha added, no write)
    std::uint8_t cutoff = 128;
    std::uint8_t filter = 0;       ///< 0 nearest, 1 linear
    std::uint8_t wrap_u = 0;       ///< 0 repeat, 1 clamp, 2 mirror
    std::uint8_t wrap_v = 0;
    bool lit = true;
    bool vertex_colors = true;
    bool cull_back = true;
    bool fog = true;               ///< spec 040 part B: fogged when the pass has fog (false: a sky, a marker, background)
};

/// One draw: a submesh's index range with its model-view (the mesh's quantisation decode folded in, so it applies to
/// the raw int16 positions) and normal matrices, both rows 0..2 (row-major), and the texture coordinate decode.
struct Draw3D {
    MeshHandle mesh = 0;
    std::uint32_t first_index = 0;
    std::uint32_t index_count = 0;
    float model_view[12] = {}; ///< 3 rows × 4: view × model × T(offset) × S(scale)
    float normal[9] = {};      ///< 3 rows × 3: inverse transpose of view × model (3×3), applied to int8 normals
    float uv_scale[2] = {0, 0};
    float uv_offset[2] = {0, 0};
    Material3DGpu material{};
    /// Spec 040: 0 = depth tested (less-than; written by opaque and cut-out draws), 1 = neither tested nor written
    /// (background and overlay draws).
    std::uint8_t depth = 0;
    /// Spec 040: the alpha is multiplied by clamp01(z·fade[0] + fade[1]) × clamp01(z·fade[2] + fade[3]) computed per
    /// vertex (z = the vertex's view z, negative ahead) and interpolated; {0, 1, 0, 1} = no fade (core then sends an
    /// alpha mode that ignores it as before). A draw with a fade always arrives blended (alpha 2) or additive (3).
    float fade[4] = {0, 1, 0, 1};
    /// Spec 040 part B (FR-11): s = 0 (grey) .. 255 (its colours, the default) applied to the lit colour, before fog
    /// and blending: grey = (77 r + 150 g + 29 b + 128)/256, then (grey · (255 − s) + c · s + 127)/255 (3DS: combiner
    /// stages 3–5, only while s < 255).
    std::uint8_t saturation = 255;
};

/// Starts a 3D pass on `screen` (only Top in spec 026), between its draw_2d calls: depth cleared, lights set.
void begin_3d(Screen screen, const Pass3D& pass);
/// Draws one submesh range. Must not allocate.
void draw_3d(const Draw3D& draw);
/// Ends the pass and restores the 2D state (draw_2d works again).
void end_3d();

// ---- Stereo (spec 026b, FR-14/FR-15) -----------------------------------------------------------------------------
// Core calls set_stereo once per frame with 3D on, before the top screen's pass. In a stereo frame it then draws the
// top screen once per eye: select_eye(0) → 2D below → 3D → 2D above → select_eye(1) → the same again →
// select_eye(0); the debug pass draws the top screen's items in both eyes the same way. A frame without
// set_stereo(true) draws the top screen once, as before.

/// This frame shows two pictures on the top screen (true) or one for both eyes (false). 3DS: gfxSet3D only when it
/// changes; PC: the eye view (F8) applies to this frame.
void set_stereo(bool on);
/// The following top-screen draws (draw_2d, draw_tiles, begin_3d…end_3d) go to `eye`'s picture (0 left, 1 right).
/// The right one is cleared to `top_clear` (colour and depth) at its first selection in a frame. Only in a frame
/// after set_stereo(true).
void select_eye(std::uint8_t eye, Color top_clear);

} // namespace nnh::platform
