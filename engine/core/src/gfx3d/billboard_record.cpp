// Recording billboards (nnh/gfx3d.hpp draw_billboard, spec 040 FR-2, FR-15): checks, a draw record flagged as a
// billboard (no mesh: its quad is placed and written at the frame's end, billboard_batch.cpp) and the billboard's own
// values. O(1), no allocation. Misuse asserts in Debug/Development and records nothing in Release.

#include "gfx/gfx_state.hpp"
#include "gfx3d/billboard_geometry.hpp"
#include "gfx3d/draw_options_check.hpp"
#include "gfx3d/gfx3d_state.hpp"
#include "mesh/mesh_internal.hpp"
#include "nnh/assert.hpp"

namespace nnh {
namespace {

/// The material a billboard draws with: its own (vertex colours on) or, from a texture alone, unlit cut-out at 128
/// with both faces.
Material3D billboard_material(const Billboard& b) {
    if (b.material != nullptr) {
        Material3D m = *b.material;
        m.vertex_colors = true; // the tint rides on the vertex colours, so tints don't break a batch
        return m;
    }
    return {.texture = b.texture, .alpha = AlphaMode::Cutout, .alpha_cutoff = 128, .lit = false, .cull_back = false};
}

bool usable(detail::State3D& g, Screen screen) {
    if (!g.ready) {
        NNH_ASSERT(false, "gfx3d::draw_billboard(): 3D is off (set AppConfig::gfx.max_draws_3d)");
        return false;
    }
    if (!detail::gfx_drawing()) {
        NNH_ASSERT(false, "gfx3d::draw_billboard() outside a frame");
        return false;
    }
    if (screen != Screen::Top) {
        NNH_ASSERT(false, "gfx3d::draw_billboard(): only the top screen draws 3D");
        return false;
    }
    if (g.max_billboards == 0) {
        NNH_ASSERT(false, "gfx3d::draw_billboard(): call gfx3d::reserve_billboards() first");
        return false;
    }
    return true;
}

} // namespace

void gfx3d::draw_billboard(Screen screen, const Billboard& b, const DrawOptions3D& options) {
    detail::gfx3d_link();
    detail::State3D& g = detail::state3d();
    if (!usable(g, screen)) return;
    const char* problem = detail::billboard_problem(b);
    if (problem == nullptr) problem = detail::draw_options_problem(options);
    if (problem != nullptr) {
        NNH_ASSERT(false, "gfx3d::draw_billboard(): %s", problem);
        return;
    }
    if (g.count >= g.max_draws || g.billboard_count >= g.max_billboards) {
        ++g.dropped;
        NNH_ASSERT(g.count < g.max_draws, "more than %d 3D draws in a frame: raise AppConfig::gfx.max_draws_3d",
                   g.max_draws);
        NNH_ASSERT(false, "more than %d billboards in a frame: raise gfx3d::reserve_billboards()", g.max_billboards);
        return;
    }
    detail::DrawRecord& d = g.records[g.count];
    d.material = billboard_material(b);
    const bool valid = detail::check_material(d.material);
    NNH_ASSERT(valid, "gfx3d::draw_billboard(): a material value is out of range (clamped)");
    static_cast<void>(valid);
    d.flags = static_cast<std::uint8_t>(detail::kRecordHasMaterial | detail::kRecordBillboard |
                                        (static_cast<unsigned>(options.group) << detail::kRecordGroupShift));
    d.mesh_slot = -1;
    d.mesh_generation = 0;
    d.submesh = -1;
    d.tint = b.tint;
    d.call = static_cast<std::uint16_t>(g.count);
    d.reserved = static_cast<std::uint16_t>(g.billboard_count);
    d.near_fade = options.near_fade;
    d.fade_start = options.fade_start;
    d.fade_end = options.fade_end;
    d.saturation = options.saturation;
    detail::BillboardRecord& r = g.billboards[g.billboard_count];
    r.position = b.position;
    r.size = b.size;
    r.world = b.size;
    r.rotation = b.rotation;
    r.pivot = b.pivot;
    r.axis = b.axis;
    r.facing = static_cast<std::uint8_t>(b.facing);
    r.pixels = b.size_in_pixels;
    r.run = 0xFFFF;
    int width = 0, height = 0;
    const TextureId t = d.material.texture;
    if (t.slot >= 0)
        if (const detail::TextureData* tex = detail::gfx_state().textures.get(t.slot, t.generation))
            width = tex->width, height = tex->height;
    detail::region_uv(b.region, width, height, r.uv);
    g.spheres[g.count] = {b.position, 0}; // placed with the frame's camera (billboard_batch.cpp)
    ++g.billboard_count;
    ++g.count;
}

} // namespace nnh
