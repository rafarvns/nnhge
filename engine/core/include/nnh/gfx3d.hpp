#pragma once
/// @file nnh/gfx3d.hpp
/// 3D drawing on the top screen (spec 026, decision D43): a 3D camera, an ambient colour and up to 4 lights per screen,
/// and draws of meshes (<nnh/mesh.hpp>) recorded like 2D and submitted at the end of the frame between the 2D layers:
/// layers below the screen's world layer (default 8) are drawn first (a sky), then the 3D world, then the layers from
/// it up (the HUD), then the debug pass. See docs/api/gfx3d.md.
///
/// Experimental in 1.x: this header may change in a minor release; every change is listed in the changelog
/// (docs/api/stability.md).
///
/// 3D is enabled by a capacity: AppConfig::gfx.max_draws_3d (default 0 = off). Recording is O(1) and allocates
/// nothing; culling, order (spec 040's background draws, opaque and cut-out in call order, then blended and additive
/// back to front, then overlays) and submission happen at the end of the frame. Spec 040 (experimental) adds
/// billboards, draw groups, additive blending and fades: docs/api/gfx3d.md#presentation. Everything a game reads
/// (to_screen, screen_ray, stats) gives the same bits on PC and 3DS.
/// The bottom screen draws no 3D in this version: draws there assert and do nothing.
///
/// Note: 2D drawn on layers below the world layer (text's default layer 0 included) is under the 3D world in frames
/// with 3D draws; draw the HUD on layer 8 or above.
///
/// @code
/// nnh::Camera3D cam;
/// cam.position = {0, 2, 6};
/// nnh::gfx3d::point_at(cam, {0, 0, 0});
/// nnh::gfx3d::set_camera(nnh::Screen::Top, cam);
/// nnh::gfx3d::draw(nnh::Screen::Top, ship, nnh::Transform3D{.rotation = nnh::quat_axis_angle({0, 1, 0}, t)});
/// @endcode

#include <cstddef>
#include <cstdint>

#include "nnh/mesh.hpp"

namespace nnh {

enum class Eye : std::uint8_t { Left, Right };
enum class Projection : std::uint8_t { Perspective, Orthographic };

/// Stereo settings of a camera (FR-14). With the 3D slider (system::stereo_slider()) above 0 on a system with
/// Capability::Stereo3D, a perspective camera draws the top screen once per eye: each eye moved by ∓slider × strength / 2
/// along the camera's right, with an off-axis projection that keeps points `focal_distance` ahead at screen depth.
/// Orthographic cameras are always mono. Invalid values (strength < 0, focal_distance ≤ 0, not finite) make
/// set_camera() assert and keep the previous camera. See docs/api/gfx3d.md#stereo.
struct StereoSettings {
    bool enabled = true;
    float strength = 0;        ///< eye separation at slider 1, world units; 0 = focal_distance / 20
    float focal_distance = 5;  ///< points this far ahead appear at screen depth
};

/// A 3D camera: looks down its −z with +y up. Plain value.
struct Camera3D {
    Vec3 position{0, 0, 5};
    Quat rotation{};
    Projection projection = Projection::Perspective;
    float fov_y = 1.04719758f;  ///< vertical field of view, radians (60°), 0 < fov_y < π
    float ortho_height = 10;    ///< world units shown vertically (orthographic)
    float near_plane = 0.1f;    ///< > 0
    float far_plane = 100.0f;   ///< > near_plane
    StereoSettings stereo{};
};

enum class LightKind : std::uint8_t { Directional, Point };

/// A light in world space. Directional: `vector` points towards the light. Point: `vector` is its position and the
/// light falls off as (1 − d/range)², zero at `range`.
struct Light3D {
    LightKind kind = LightKind::Directional;
    Vec3 vector{-1, 1, 1};
    Color color = colors::white;
    float range = 10;
};

/// A screen's lights: an ambient colour and up to 4 lights (`count` of `lights`). The default (also with nothing set):
/// ambient 0.3 grey and one white directional light from the upper front left.
struct Lighting {
    Color ambient{77, 77, 77, 255};
    Light3D lights[4] = {Light3D{}};
    int count = 1;
};

/// Where a draw goes in the 3D pass (spec 040 FR-7, FR-12; experimental).
enum class DrawGroup3D : std::uint8_t {
    World,      ///< depth tested; opaque and cut-out in call order, then blended and additive back to front
    Background, ///< drawn first: its model is relative to the camera's position, so only the camera's rotation moves
                ///< it; never cut by the far plane, hides nothing, at the parallax of infinity in stereo; no fades
    Overlay,    ///< drawn last, in call order, without the depth test: hidden by no 3D draw (2D above still covers it)
};

/// Per-draw options: one submesh (−1 = all), a material replacing every drawn submesh's, a tint multiplied in.
struct DrawOptions3D {
    int submesh = -1;
    const Material3D* material = nullptr; ///< copied at the call
    Color tint = colors::white;
    // Spec 040 (experimental): see docs/api/gfx3d.md#presentation.
    DrawGroup3D group = DrawGroup3D::World;
    float near_fade = 0;  ///< FR-10: > 0 = alpha 0 at the near plane rising to 1 this far in front of it
    float fade_start = 0; ///< FR-9: with fade_end > fade_start, alpha 1 at fade_start falling to 0 at fade_end
    float fade_end = 0;   ///< (depths along the view axis). A draw that can fade this frame is drawn blended
};

/// How a billboard turns to the camera (spec 040 FR-3).
enum class Facing3D : std::uint8_t {
    Screen, ///< parallel to the picture (markers, halos, sparks)
    Axis,   ///< turns only about `axis` (flames, trees, beams)
};

/// A camera-facing textured quad at a world point (spec 040 FR-2 – FR-4; experimental). Plain value.
struct Billboard {
    Vec3 position{};
    Vec2 size{1, 1};              ///< world units, or screen pixels with size_in_pixels; > 0
    bool size_in_pixels = false;  ///< FR-4: the same size on screen at any distance; its depth stays the position's
    TextureId texture{};          ///< used when material is null: unlit, cut-out (128), both faces
    const Material3D* material = nullptr; ///< copied at the call (vertex colours on: the tint rides on them)
    Region region{};              ///< pixels of the texture; empty = all
    Color tint = colors::white;
    float rotation = 0;           ///< radians about the view axis (Screen facing only)
    Vec2 pivot{0.5f, 0.5f};       ///< the point of the quad at `position`, 0..1 from its top-left corner
    Facing3D facing = Facing3D::Screen;
    Vec3 axis{0, 1, 0};           ///< Axis facing: the world axis it turns about (non-zero)
};

/// Where a world point lands on the screen (centre eye).
struct ScreenPoint {
    Vec2 pixel{};          ///< screen pixels, (0, 0) top-left
    float depth = 0;       ///< distance along the camera's view axis (negative behind it)
    bool in_front = false; ///< at least near_plane ahead
    bool in_view = false;  ///< in front, between the planes and inside the screen
};

struct Stats3D {
    int draws = 0;          ///< recorded last frame
    int culled = 0;         ///< skipped last frame (outside the view)
    int dropped_total = 0;  ///< past max_draws_3d since init
    int peak_draws = 0;
    int max_draws = 0;
    int triangles[2] = {0, 0}; ///< submitted last frame per eye
    int eyes = 0;           ///< eyes drawn last frame (0 without 3D)
    int meshes = 0;
    std::size_t mesh_bytes = 0;
    int submissions = 0;    ///< spec 040: what the GPU received in the frame's first picture (one per drawn submesh,
                            ///< one per billboard batch)
    int max_billboards = 0; ///< spec 040: reserve_billboards()'s capacity
};

/// A pixel to read back (request_probes).
struct Probe {
    std::int16_t x = 0;
    std::int16_t y = 0;
};

namespace gfx3d {

/// Turns `camera` to look at `target` (look_rotation of target − position).
void point_at(Camera3D& camera, Vec3 target, Vec3 up = {0, 1, 0});
/// The camera of `screen` for this frame's draws (used when the frame ends). An invalid camera (not finite, bad
/// planes or field of view, zero rotation) asserts and keeps the previous one.
void set_camera(Screen screen, const Camera3D& camera);
Camera3D camera(Screen screen);
/// The screen's lights (count clamped to 0..4, asserts above 4).
void set_lighting(Screen screen, const Lighting& lighting);
Lighting lighting(Screen screen);
/// The 2D layer the 3D world is drawn at (0..16, default 8): layers below it are drawn before the 3D, the rest after.
void set_world_layer(Screen screen, int layer);
int world_layer(Screen screen);

/// Records a draw of `mesh` with `model` (an affine matrix: bottom row 0, 0, 0, 1). Inside a frame, with 3D on, on
/// the top screen. Misuse (outside a frame, 3D off, a stale mesh, a submesh out of range, a non-finite or non-affine
/// matrix, an invalid material) asserts in Debug/Development and records nothing in Release. Full: dropped, counted,
/// asserts. No allocation.
void draw(Screen screen, const Mesh& mesh, const Mat4& model, const DrawOptions3D& options = {});
void draw(Screen screen, const Mesh& mesh, const Transform3D& transform, const DrawOptions3D& options = {});

/// Where `world_point` lands with the screen's current camera (pure math, the same bits everywhere).
ScreenPoint to_screen(Screen screen, Vec3 world_point);
/// The world ray under a screen pixel (origin on the camera, unit direction).
Ray3 screen_ray(Screen screen, Vec2 pixel);
/// The same for any camera on the top screen (400×240): usable without init (tools, tests, self-checks).
ScreenPoint to_screen(const Camera3D& camera, Vec3 world_point);
Ray3 screen_ray(const Camera3D& camera, Vec2 pixel);
/// Where `world_point` lands in one eye's picture with the slider at `slider` (0..1; stereo, docs/api/gfx3d.md#stereo).
/// When the frame would draw one picture (slider 0, orthographic, stereo off) both eyes give to_screen(camera, point).
/// Pure: the same bits everywhere.
ScreenPoint to_screen(const Camera3D& camera, Vec3 world_point, Eye eye, float slider);
/// The engine's culling test (FR-20): true when a world-space sphere is inside the view — in either eye when the
/// slider (0..1) makes the frame stereo. Draws whose bounds fail it are skipped. Pure: the same bits everywhere.
bool in_view(const Camera3D& camera, const Sphere& world_sphere, float slider);

/// Spec 040 (experimental): reserves `max_per_frame` (1..4096) billboards a frame: their records and two vertex buffers
/// (linear memory on the 3DS). Load time only (allocates); 0 frees. `Unsupported` with 3D off; `OutOfMemory`.
/// Billboards also count against AppConfig::gfx.max_draws_3d.
Result<void> reserve_billboards(int max_per_frame);
/// Spec 040 (experimental): records a billboard (FR-2): culled, ordered, counted and limited like a draw, in the group
/// its material's alpha mode and `options.group` put it; consecutive billboards in the order with the same material,
/// group and fades are one submission (FR-5). Reads only group and fades from `options`. Misuse (no reservation, a
/// bad value) asserts in Debug/Development and records nothing in Release. No allocation.
void draw_billboard(Screen screen, const Billboard& billboard, const DrawOptions3D& options = {});
/// Spec 040 (experimental): the rotation that turns a make_quad() mesh at `position` to face `camera` as
/// draw_billboard() does (FR-3): the centre camera's orientation, whatever the eye. Pure: the same bits everywhere.
Quat facing_rotation(const Camera3D& camera, Vec3 position, Facing3D facing = Facing3D::Screen,
                     Vec3 axis = {0, 1, 0});

/// Last frame's numbers (FR-28).
Stats3D stats();
/// Debug/Development: draws each draw's bounds and the world axes as 2D lines on layer 15. Release: nothing.
void set_debug_draw(bool on);
/// Debug/Development: asks for up to 32 pixels of `eye`; they are read three frame ends after the request, so keep
/// drawing the same picture until probe_results() answers. A new request discards the previous answer. Either screen;
/// `Eye::Right` only on the top one. @return false (nothing asked) in Release or when invalid.
bool request_probes(Screen screen, Eye eye, const Probe* points, int count);
/// The colours of the last answered request; @return how many (0 until it is answered).
int probe_results(Color* out, int capacity);

} // namespace gfx3d
} // namespace nnh
