// Billboards at the frame's end (billboard_batch.hpp, spec 040 FR-2 – FR-5, D64): placed with the frame's camera, runs
// marked over the order as the pass draws it, quads written once (before the first eye) into the dynamic mesh of this
// frame's parity, each run one platform draw. -ffp-contract=off.

#include "gfx3d/billboard_batch.hpp"

#include "gfx3d/billboard_geometry.hpp"
#include "gfx3d/fades.hpp"
#include "nnh/platform/video3d.hpp"

namespace nnh::detail {
namespace {

bool same_colour(Color a, Color b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; }

bool billboard(const DrawRecord& r) { return (r.flags & kRecordBillboard) != 0; }

/// May record `b` join the run led by record `a`?
bool joins(const DrawRecord& a, const DrawRecord& b) {
    return record_group(a) == record_group(b) && record_group(a) != DrawGroup3D::Background &&
           a.near_fade == b.near_fade && a.fade_start == b.fade_start && a.fade_end == b.fade_end &&
           same_material(a.material, b.material);
}

} // namespace

bool same_material(const Material3D& a, const Material3D& b) {
    return same_colour(a.base_color, b.base_color) && same_colour(a.specular, b.specular) && a.texture == b.texture &&
           a.shininess == b.shininess && a.alpha == b.alpha && a.alpha_cutoff == b.alpha_cutoff &&
           a.filter == b.filter && a.wrap_u == b.wrap_u && a.wrap_v == b.wrap_v && a.lit == b.lit &&
           a.vertex_colors == b.vertex_colors && a.cull_back == b.cull_back;
}

void billboards_place(State3D& g, const Camera3D& cam, const Mat4& view) {
    const Mat4 relative = background_view(view, 1.0f); // a background billboard's position is camera-relative
    for (int i = 0; i < g.count; ++i) {
        const DrawRecord& r = g.records[i];
        if (!billboard(r)) continue;
        BillboardRecord& b = g.billboards[r.reserved];
        b.run = 0xFFFF;
        b.world = b.size;
        if (b.pixels) {
            const Mat4& v = record_group(r) == DrawGroup3D::Background ? relative : view;
            const float depth = -transform_point(v, b.position).z;
            b.world = pixels_to_world(cam, b.size, depth > cam.near_plane ? depth : cam.near_plane);
        }
        g.spheres[i] = {b.position, billboard_radius(b.world, b.pivot)};
    }
}

void billboards_batch(State3D& g, const Order& order, const Camera3D& cam) {
    g.run_count = 0;
    std::uint16_t* seq = g.scratch; // free after order_draws: the billboards in the pass's order
    int n = 0;
    const int lists[4] = {order.background, order.opaque, order.blended, order.overlay};
    const std::uint16_t* o = g.order;
    for (int list = 0; list < 4; ++list) {
        int lead = -1;
        for (int k = 0; k < lists[list]; ++k) {
            const int i = *o++;
            const DrawRecord& r = g.records[i];
            if (!billboard(r)) {
                lead = -1; // a mesh draw between them: a new run after it
                continue;
            }
            if (list == 1 && g.blended[i]) continue; // drawn with the blended draws
            if (lead < 0 || !joins(g.records[lead], r)) {
                lead = i;
                g.runs[g.run_count++] = {static_cast<std::uint16_t>(n), 0, static_cast<std::uint16_t>(i)};
            }
            BatchRun& run = g.runs[g.run_count - 1];
            ++run.count;
            g.billboards[r.reserved].run = static_cast<std::uint16_t>(g.run_count - 1);
            seq[n++] = static_cast<std::uint16_t>(i);
        }
    }
    if (n == 0) return;
    const std::uintptr_t mesh = g.dynamic[g.parity];
    auto* vertices = static_cast<std::uint8_t*>(platform::mesh_dynamic_vertices(mesh));
    if (vertices == nullptr) return;
    for (int k = 0; k < g.run_count; ++k) write_run(g, cam, seq + g.runs[k].first, g.runs[k], vertices);
    platform::mesh_dynamic_written(mesh, static_cast<std::uint32_t>(n) * 4);
    g.billboards_written = true;
}

bool billboard_batch_draw(const State3D& g, int i, const Mat4& view, platform::Draw3D& d) {
    const DrawRecord& r = g.records[i];
    const std::uint16_t run_index = g.billboards[r.reserved].run;
    if (run_index == 0xFFFF || !g.billboards_written) return false;
    const BatchRun& run = g.runs[run_index];
    if (run.lead != i) return false;
    fold_decode(view, run.pos_scale, run.pos_offset, d.model_view);
    normal_matrix(view, d.normal);
    d.mesh = g.dynamic[g.parity];
    d.first_index = static_cast<std::uint32_t>(run.first) * 6;
    d.index_count = static_cast<std::uint32_t>(run.count) * 6;
    d.uv_scale[0] = d.uv_scale[1] = kBillboardUvScale;
    d.uv_offset[0] = d.uv_offset[1] = kBillboardUvOffset;
    resolve_material(r.material, colors::white, d.material);
    return true;
}

void billboard_run_fades(const DrawRecord& r, float near_plane, float out[4]) {
    out[0] = 0, out[1] = 1, out[2] = 0, out[3] = 1;
    if (r.near_fade > 0.0f) near_fade_pair(near_plane, r.near_fade, out);
    if (r.fade_end > r.fade_start) far_fade_pair(r.fade_start, r.fade_end, out + 2);
}

} // namespace nnh::detail
