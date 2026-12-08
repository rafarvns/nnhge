// A screen's pass with 3D (spec 026 FR-14/FR-15/FR-18/FR-19/FR-20, D43): 2D below the world layer, the 3D pass
// (culled once — both eyes' union in stereo —, opaque and cut-out parts in call order, blended parts back to front by
// the centre camera), 2D from the world layer up. The 2D slices are exactly the 2D-only submission's
// (gfx_submit_slice). In a stereo frame the whole sequence runs once per eye, each eye with its own view, projection
// and lights; the tile and particle budgets are spent once. Spec 041 (D66, D67): in a stereo frame the 2D slices are
// moved per eye where 2D has a depth, the comfort limit fades and cuts the 3D, and (Debug/Development) the readout
// is taken from the visible draws' spheres.

#include "gfx/gfx_internal.hpp"
#include "gfx/gfx_state.hpp"
#include "gfx/particle_batches.hpp"
#include "gfx/world_split.hpp"
#include "gfx3d/billboard_batch.hpp"
#include "gfx3d/comfort.hpp"
#include "gfx3d/fades.hpp"
#include "gfx3d/pass3d.hpp"
#include "gfx3d/stereo_2d.hpp"
#include "gfx3d/stereo_readout.hpp"
#include "mesh/mesh_internal.hpp"
#include "nnh/build.hpp"
#include "nnh/platform/video3d.hpp"
#include "nnh/profile.hpp"
#include "nnh/system.hpp"

namespace nnh::detail {
namespace {

bool blended_alpha(AlphaMode a) { return a == AlphaMode::Blend || a == AlphaMode::Add; }

/// Spec 041 (Debug/Development stereo frames): the visible records' spheres into the stereo readout. Its own loop, so
/// the "stereo readout" scope measures it alone (Development).
void read_stereo(const State3D& g, const Mat4& view) {
#if defined(NNH_FLAVOR_DEVELOPMENT)
    NNH_PROFILE_SCOPE("stereo readout"); // the comfort bench reads it (examples/models comfort_bench.cpp)
#endif
    for (int i = 0; i < g.count; ++i) {
        if (!g.visible[i]) continue;
        const bool background = g.groups[i] == static_cast<std::uint8_t>(DrawGroup3D::Background);
        const Vec3 c = transform_point(view, g.spheres[i].center);
        stereo_readout_add(c, g.spheres[i].radius, background, g.records[i].call);
    }
    stereo_readout_finish();
}

/// Culls every record (background ones never), marks the ones drawn blended (a blended or additive part, or a fade that
/// can bite this frame, spec 040 and spec 041's comfort fade), their view depths and groups, and orders them.
Order prepare(State3D& g, const Camera3D& cam, const Mat4& view, const EyeCull& cull) {
#if defined(NNH_FLAVOR_DEVELOPMENT)
    NNH_PROFILE_SCOPE("gfx3d prepare"); // inside "gfx submit"; AC-8's CPU-alone case reads it (examples/models bench)
#endif
    if (g.billboard_count > 0) billboards_place(g, cam, view); // their spheres need the frame's camera
    const ComfortPair comfort{g.comfort_cut, g.comfort_full};
    const bool comfort_fades = comfort.full > comfort.cut;
    for (int i = 0; i < g.count; ++i) {
        DrawRecord& r = g.records[i];
        const MeshRecord* mesh = mesh_get(r.mesh_slot, r.mesh_generation);
        const DrawGroup3D group = record_group(r);
        const Vec3 c = transform_point(view, g.spheres[i].center);
        const bool billboard = (r.flags & kRecordBillboard) != 0;
        const bool present = mesh != nullptr || billboard;
        g.visible[i] = present && (group == DrawGroup3D::Background || sphere_in_eyes(cull, c, g.spheres[i].radius));
        g.frame_culled += present && !g.visible[i] ? 1 : 0;
        g.keys[i] = c.z;
        g.groups[i] = static_cast<std::uint8_t>(group);
        bool blend = billboard && blended_alpha(r.material.alpha);
        if (mesh != nullptr) {
            const int first = r.submesh < 0 ? 0 : r.submesh, last = r.submesh < 0 ? mesh->submesh_count : r.submesh + 1;
            for (int s = first; s < last; ++s) blend = blend || blended_alpha(draw_material(r, *mesh, s).alpha);
        }
        float fade[4];
        const bool fading = group != DrawGroup3D::Background &&
                            (r.near_fade > 0.0f || r.fade_end > r.fade_start || comfort_fades) &&
                            record_fades(r, cam.near_plane, -c.z, g.spheres[i].radius, fade, comfort);
        r.flags = static_cast<std::uint8_t>(fading ? (r.flags | kRecordFading) : (r.flags & ~kRecordFading));
        g.blended[i] = blend || fading;
    }
    const Order order = order_draws(g.visible, g.blended, g.keys, g.count, g.order, g.scratch, g.groups);
    if (g.billboard_count > 0) billboards_batch(g, order, cam); // written once, before the first eye
    return order;
}

} // namespace

namespace {

/// The frame's comfort pair (spec 041, stereo frames only), prepare() with the centre camera's view, then the stereo
/// readout (Debug/Development stereo frames; otherwise it records a one-picture frame).
Order prepare_frame(State3D& g, const Camera3D& cam, float slider, const Eyes& eyes) {
    const bool stereo = eyes.count == 2;
    const ComfortPair comfort = stereo ? comfort_pair(cam, slider) : ComfortPair{};
    g.comfort_cut = comfort.cut;
    g.comfort_full = comfort.full;
    const Mat4 view = camera_view(cam);
    const Order order = prepare(g, cam, view, make_eye_cull(cam, eyes));
    if (build::kDevToolsEnabled && stereo && stereo_readout_begin(readout_view(cam, slider))) read_stereo(g, view);
    else stereo_readout_mono();
    return order;
}

} // namespace

bool gfx3d_submit_screen(Screen screen) {
    State3D& g = state3d();
    if (!g.ready || screen != Screen::Top) return false;
    if (g.count == 0) {
        platform::set_stereo(false); // a frame without 3D shows one picture
        stereo_readout_mono();
        return false;
    }
    gfx3d_debug_lines(screen); // into the 2D list before it is built (Debug/Development)
    const Pass2D pass = gfx_build_pass(screen);
    GfxState& g2 = gfx_state();
    const WorldSplit split = world_split(g2.pass, pass.items, g2.splits, pass.splits, g.world_layer[0]);
    const Camera3D& cam = g.cameras[0];
    const float slider = system::stereo_slider();
    const Eyes eyes = make_eyes(cam, slider);
    const bool stereo = eyes.count == 2;
    const Order order = prepare_frame(g, cam, slider, eyes);
    std::int16_t split_dx[2][kMaxTileBatches + kMaxParticleBatches];
    const bool shift_2d = stereo && stereo_2d_left(cam, slider, pass, split_dx[0], split_dx[1]);
    platform::set_stereo(stereo);
    const TileBatches::Spent tiles = g2.tiles.spent();
    if (stereo && g_gfx_particle_ops != nullptr) g_gfx_particle_ops->budget_mark();
    int stale_tiles = 0;
    for (int eye = 0; eye < eyes.count; ++eye) {
        if (stereo) platform::select_eye(static_cast<std::uint8_t>(eye), clear_color(screen));
        if (eye == 1) { // the same 2D again: its budgets were spent by the first eye
            g2.tiles.rewind(tiles);
            if (g_gfx_particle_ops != nullptr) g_gfx_particle_ops->budget_rewind();
            if (shift_2d) stereo_2d_right(pass);
        }
        const std::int16_t* dx = shift_2d ? split_dx[eye] : nullptr;
        stale_tiles += gfx_submit_slice(screen, 0, split.item, 0, split.split, dx);
        eye_pass(g, screen, eyes.eye[eye], eye, order, split.item > 0 || split.split > 0);
        stale_tiles += gfx_submit_slice(screen, split.item, pass.items, split.split, pass.splits, dx);
    }
    if (stereo) platform::select_eye(0, clear_color(screen)); // what follows (the debug pass) starts on the left
    g.frame_eyes = eyes.count;
    gfx_check_stale(pass, stale_tiles);
    return true;
}

} // namespace nnh::detail
