// One eye's 3D pass (pass3d.hpp eye_pass; spec 026 FR-19, spec 040 D64): background draws first with the camera's
// rotation alone, scaled into the frustum (depth mode 1); the world's opaque and cut-out parts in call order; its
// blended, additive and fading parts back to front; overlays last in call order (depth mode 1). A billboard batch is one
// platform draw at its run's first record; the run's other records draw nothing. Submissions are the platform draws of
// eye 0 (the frame's first picture).

#include "gfx/gfx_internal.hpp"
#include "gfx3d/billboard_batch.hpp"
#include "gfx3d/fades.hpp"
#include "gfx3d/pass3d.hpp"
#include "mesh/mesh_internal.hpp"
#include "nnh/platform/video3d.hpp"

namespace nnh::detail {
namespace {

enum class Parts : std::uint8_t { Opaque, Blended, All };

void submit(State3D& g, const platform::Draw3D& d, int eye) {
    platform::draw_3d(d);
    g.frame_triangles[eye] += static_cast<int>(d.index_count / 3);
    if (eye == 0) ++g.frame_submissions;
}

bool blended_alpha(AlphaMode a) { return a == AlphaMode::Blend || a == AlphaMode::Add; }

/// Draws the parts of record `i` that `which` selects, with the view its group asks for.
void draw_parts(State3D& g, int i, Parts which, const EyeView& e, int eye) {
    const DrawRecord& r = g.records[i];
    const Camera3D& cam = g.cameras[0];
    const bool fading = (r.flags & kRecordFading) != 0;
    float fade[4] = {0, 1, 0, 1};
    const ComfortPair comfort = record_group(r) == DrawGroup3D::Background ? ComfortPair{}
                                                                           : ComfortPair{g.comfort_cut, g.comfort_full};
    if (fading) record_fades(r, cam.near_plane, -g.keys[i], g.spheres[i].radius, fade, comfort);
    const Mat4 view = record_group(r) == DrawGroup3D::Background
                          ? background_view(e.view, background_scale(g.spheres[i], cam.far_plane))
                          : e.view;
    if ((r.flags & kRecordBillboard) != 0) { // spec 040: a batch, drawn by its run's first record
        const bool part = fading || blended_alpha(r.material.alpha);
        if (which != Parts::All && part != (which == Parts::Blended)) return;
        platform::Draw3D d;
        if (!billboard_batch_draw(g, i, view, d)) return;
        if (part) billboard_run_fades(r, cam.near_plane, fade, comfort); // an opaque run can't fade: {0, 1, 0, 1}
        apply_presentation(r, fade, g.saturation[0], d);
        submit(g, d, eye);
        return;
    }
    const MeshRecord* mesh = mesh_get(r.mesh_slot, r.mesh_generation);
    if (mesh == nullptr) return;
    const int first = r.submesh < 0 ? 0 : r.submesh, last = r.submesh < 0 ? mesh->submesh_count : r.submesh + 1;
    for (int s = first; s < last; ++s) {
        const bool part = fading || blended_alpha(draw_material(r, *mesh, s).alpha);
        if (which != Parts::All && part != (which == Parts::Blended)) continue;
        platform::Draw3D d;
        if (!make_draw(r, *mesh, s, view, d)) continue;
        apply_presentation(r, fade, g.saturation[0], d);
        submit(g, d, eye);
    }
}

} // namespace

void eye_pass(State3D& g, Screen screen, const EyeView& e, int eye, const Order& order, bool below_2d) {
    platform::Pass3D p;
    p.eye = static_cast<std::uint8_t>(eye);
    for (int i = 0; i < 16; ++i) p.projection[i] = e.projection.m[i];
    lights_to_view(g.lighting[0], e.view, p);
    fog_to_pass(g.fog[0], e.near_plane, g.cameras[0].far_plane, p); // spec 040 part B
    p.below_2d = below_2d;
    p.clear = clear_color(screen);
    platform::begin_3d(screen, p);
    const std::uint16_t* o = g.order;
    for (int k = 0; k < order.background; ++k) draw_parts(g, *o++, Parts::All, e, eye);
    for (int k = 0; k < order.opaque; ++k) draw_parts(g, *o++, Parts::Opaque, e, eye);
    for (int k = 0; k < order.blended; ++k) draw_parts(g, *o++, Parts::Blended, e, eye);
    for (int k = 0; k < order.overlay; ++k) draw_parts(g, *o++, Parts::All, e, eye);
    platform::end_3d();
}

} // namespace nnh::detail
