// Writing a billboard run's quads (billboard_batch.hpp write_run, spec 040 FR-5, D42 layout): corners from the facing
// basis, the run's bounds, positions quantised over them like a mesh (mesh_quantize.hpp), the facing normal, the region's
// texture coordinates over 0..1 and the tint as the vertex colour; 20 bytes per vertex, 4 vertices per quad (TL, TR,
// BR, BL: the indices reserve_billboards() wrote). -ffp-contract=off.

#include <cstring>

#include "gfx3d/billboard_batch.hpp"
#include "gfx3d/billboard_geometry.hpp"
#include "mesh/mesh_quantize.hpp"

namespace nnh::detail {
namespace {

void corners_of(const BillboardRecord& b, const Camera3D& cam, Vec3 out[4]) {
    const BillboardBasis basis = billboard_basis(cam, static_cast<Facing3D>(b.facing), b.axis, b.rotation);
    billboard_corners(b.position, b.world, b.pivot, basis, out);
}

} // namespace

void write_run(const State3D& g, const Camera3D& cam, const std::uint16_t* members, BatchRun& run,
               std::uint8_t* vertices) {
    Vec3 lo{}, hi{};
    for (int m = 0; m < run.count; ++m) {
        Vec3 k[4];
        corners_of(g.billboards[g.records[members[m]].reserved], cam, k);
        for (int c = 0; c < 4; ++c) {
            if (m == 0 && c == 0) lo = hi = k[0];
            lo = {k[c].x < lo.x ? k[c].x : lo.x, k[c].y < lo.y ? k[c].y : lo.y, k[c].z < lo.z ? k[c].z : lo.z};
            hi = {k[c].x > hi.x ? k[c].x : hi.x, k[c].y > hi.y ? k[c].y : hi.y, k[c].z > hi.z ? k[c].z : hi.z};
        }
    }
    const mesh::Axis axes[3] = {mesh::axis_for(lo.x, hi.x), mesh::axis_for(lo.y, hi.y), mesh::axis_for(lo.z, hi.z)};
    for (int a = 0; a < 3; ++a) run.pos_scale[a] = axes[a].scale, run.pos_offset[a] = axes[a].offset;
    const mesh::Axis uv_axis{kBillboardUvScale, kBillboardUvOffset};
    std::uint8_t* out = vertices + static_cast<std::size_t>(run.first) * 4 * 20;
    for (int m = 0; m < run.count; ++m) {
        const DrawRecord& r = g.records[members[m]];
        const BillboardRecord& b = g.billboards[r.reserved];
        Vec3 k[4];
        corners_of(b, cam, k);
        std::int8_t n[4] = {0, 0, 0, 0};
        mesh::quantize_normal(billboard_basis(cam, static_cast<Facing3D>(b.facing), b.axis, b.rotation).normal, n);
        const float u[4] = {b.uv[0], b.uv[2], b.uv[2], b.uv[0]}, v[4] = {b.uv[1], b.uv[1], b.uv[3], b.uv[3]};
        const std::uint8_t colour[4] = {r.tint.r, r.tint.g, r.tint.b, r.tint.a};
        for (int c = 0; c < 4; ++c, out += 20) {
            const std::int16_t q[4] = {mesh::quantize(k[c].x, axes[0]), mesh::quantize(k[c].y, axes[1]),
                                       mesh::quantize(k[c].z, axes[2]), 0};
            const std::int16_t t[2] = {mesh::quantize(u[c], uv_axis), mesh::quantize(v[c], uv_axis)};
            std::memcpy(out, q, 8);
            std::memcpy(out + 8, n, 4);
            std::memcpy(out + 12, t, 4);
            std::memcpy(out + 16, colour, 4);
        }
    }
}

} // namespace nnh::detail
