// make_quad (nnh/mesh.hpp, spec 040 FR-1): a rectangle in the x/y plane facing +z, two counter-clockwise triangles,
// the texture region's coordinates over the material's texture size (billboard_geometry.hpp's region_uv, shared with
// billboards), handed to create_mesh. Load time only. -ffp-contract=off.

#include <bit>
#include <cstdint>

#include "gfx/gfx_state.hpp"
#include "gfx3d/billboard_geometry.hpp"
#include "mesh/mesh_internal.hpp"

namespace nnh {
namespace {

bool positive(float f) {
    return (std::bit_cast<std::uint32_t>(f) & 0x7F800000u) != 0x7F800000u && f > 1e-6f && f < 1048576.0f;
}

} // namespace

Result<Mesh> make_quad(const QuadDesc& q, const Material3D& material) {
    if (!detail::mesh_table_ready()) return detail::mesh_3d_off("make_quad()");
    if (!positive(q.size.x) || !positive(q.size.y))
        return Error::make(ErrorCode::InvalidArgument, "make_quad(): the size must be positive");
    int width = 0, height = 0;
    if (material.texture.slot >= 0) {
        const detail::TextureData* t = detail::gfx_state().textures.get(material.texture.slot, material.texture.generation);
        if (t != nullptr) width = t->width, height = t->height;
    }
    float uv[4];
    detail::region_uv(q.region, width, height, uv);
    const float x0 = -q.pivot.x * q.size.x, x1 = (1.0f - q.pivot.x) * q.size.x;
    const float y0 = q.pivot.y * q.size.y, y1 = (q.pivot.y - 1.0f) * q.size.y;
    const Vec3 positions[4] = {{x0, y0, 0}, {x1, y0, 0}, {x1, y1, 0}, {x0, y1, 0}}; // TL, TR, BR, BL
    const Vec3 normals[4] = {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 0, 1}};
    const Vec2 uvs[4] = {{uv[0], uv[1]}, {uv[2], uv[1]}, {uv[2], uv[3]}, {uv[0], uv[3]}};
    const std::uint16_t indices[6] = {3, 2, 1, 3, 1, 0};
    Material3D m = material;
    if (q.two_sided) m.cull_back = false;
    const SubmeshDesc sub{0, 6, m};
    return create_mesh({.positions = positions, .vertex_count = 4, .normals = normals, .uvs = uvs, .indices = indices,
                        .index_count = 6, .submeshes = &sub, .submesh_count = 1});
}

} // namespace nnh
