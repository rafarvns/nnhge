// One platform draw (pass3d.hpp, FR-10/FR-17): the model-view with the mesh's quantisation decode folded in (the GPU
// reads raw int16 positions), the normal matrix (inverse transpose by cofactors over the determinant), the uv decode,
// the material resolved with the tint and the texture's platform handle. -ffp-contract=off.

#include "gfx/gfx_state.hpp"
#include "gfx3d/pass3d.hpp"
#include "mesh/mesh_internal.hpp"
#include "nnh/assert.hpp"

namespace nnh::detail {
namespace {

Mat4 model_of(const DrawRecord& r) {
    Mat4 m;
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 4; ++col) m.m[col * 4 + row] = r.model[row * 4 + col];
    return m;
}

float unit(std::uint8_t v) { return static_cast<float>(v) / 255.0f; }

} // namespace

void normal_matrix(const Mat4& m, float out[9]) {
    auto a = [&m](int r, int c) { return m.m[c * 4 + r]; };
    float c[9]; // cofactors, row-major: c[r * 3 + k] = C(r, k)
    c[0] = a(1, 1) * a(2, 2) - a(2, 1) * a(1, 2);
    c[1] = a(2, 0) * a(1, 2) - a(1, 0) * a(2, 2);
    c[2] = a(1, 0) * a(2, 1) - a(2, 0) * a(1, 1);
    c[3] = a(2, 1) * a(0, 2) - a(0, 1) * a(2, 2);
    c[4] = a(0, 0) * a(2, 2) - a(2, 0) * a(0, 2);
    c[5] = a(2, 0) * a(0, 1) - a(0, 0) * a(2, 1);
    c[6] = a(0, 1) * a(1, 2) - a(1, 1) * a(0, 2);
    c[7] = a(1, 0) * a(0, 2) - a(0, 0) * a(1, 2);
    c[8] = a(0, 0) * a(1, 1) - a(1, 0) * a(0, 1);
    const float det = (a(0, 0) * c[0] + a(0, 1) * c[1]) + a(0, 2) * c[2];
    const bool usable = det > 1e-30f || det < -1e-30f;
    for (int i = 0; i < 9; ++i) out[i] = usable ? c[i] / det : (i % 4 == 0 ? 1.0f : 0.0f);
}

void apply_presentation(const DrawRecord& r, const float fade[4], float screen_saturation, platform::Draw3D& d) {
    d.depth = record_group(r) == DrawGroup3D::World ? 0 : 1;
    for (int i = 0; i < 4; ++i) d.fade[i] = fade[i];
    if ((r.flags & kRecordFading) != 0 && d.material.alpha < 2) d.material.alpha = 2; // drawn blended while it fades
    d.saturation = saturation_byte(r.saturation, screen_saturation); // part B (FR-11)
    if (record_group(r) == DrawGroup3D::Background) d.material.fog = false; // part B: a background is never fogged
}

const Material3D& draw_material(const DrawRecord& r, const MeshRecord& mesh, int submesh) {
    return (r.flags & kRecordHasMaterial) != 0 ? r.material : mesh.submeshes[submesh].material;
}

void fold_decode(const Mat4& mv, const float scale[3], const float offset[3], float out[12]) {
    const Vec4 t = mv * Vec4{offset[0], offset[1], offset[2], 1};
    const float tc[3] = {t.x, t.y, t.z};
    for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 3; ++col) out[row * 4 + col] = mv.m[col * 4 + row] * scale[col];
        out[row * 4 + 3] = tc[row];
    }
}

bool make_draw(const DrawRecord& r, const MeshRecord& mesh, int submesh, const Mat4& view, platform::Draw3D& d) {
    const SubmeshRuntime& sm = mesh.submeshes[submesh];
    const Mat4 mv = view * model_of(r);
    fold_decode(mv, mesh.pos_scale, mesh.pos_offset, d.model_view);
    normal_matrix(mv, d.normal);
    d.mesh = mesh.handle;
    d.first_index = sm.first_index;
    d.index_count = sm.index_count;
    d.uv_scale[0] = sm.uv_scale[0], d.uv_scale[1] = sm.uv_scale[1];
    d.uv_offset[0] = sm.uv_offset[0], d.uv_offset[1] = sm.uv_offset[1];
    resolve_material(draw_material(r, mesh, submesh), r.tint, d.material);
    return true;
}

void resolve_material(const Material3D& m, Color tint, platform::Material3DGpu& g) {
    g.base[0] = unit(m.base_color.r) * unit(tint.r);
    g.base[1] = unit(m.base_color.g) * unit(tint.g);
    g.base[2] = unit(m.base_color.b) * unit(tint.b);
    g.base[3] = unit(m.base_color.a) * unit(tint.a);
    g.specular[0] = unit(m.specular.r), g.specular[1] = unit(m.specular.g), g.specular[2] = unit(m.specular.b);
    g.shininess = m.shininess;
    g.alpha = static_cast<std::uint8_t>(m.alpha);
    g.cutoff = m.alpha_cutoff;
    g.filter = static_cast<std::uint8_t>(m.filter);
    g.wrap_u = static_cast<std::uint8_t>(m.wrap_u);
    g.wrap_v = static_cast<std::uint8_t>(m.wrap_v);
    g.lit = m.lit, g.vertex_colors = m.vertex_colors, g.cull_back = m.cull_back;
    g.fog = m.fog;
    g.texture = 0;
    if (m.texture.slot >= 0) {
        const TextureData* tex = gfx_state().textures.get(m.texture.slot, m.texture.generation);
        NNH_ASSERT(tex != nullptr, "a 3D material uses a texture destroyed earlier (drawn untextured)");
        if (tex != nullptr) g.texture = tex->platform;
    }
}

} // namespace nnh::detail
