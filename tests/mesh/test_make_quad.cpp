// make_quad (spec 040 FR-1, T3.1, AC-1): two triangles facing +z, the region's texture coordinates over the texture's
// size, the pivot at the origin, refusals, and one-sided quads culled from behind while two-sided ones are drawn.

#include <cmath>
#include <cstring>
#include <utility>

#include "../gfx3d/gfx3d_fixture.hpp"
#include "mesh/mesh_internal.hpp"
#include "nnh/texture.hpp"

using namespace gfx3d_test;

namespace {

struct QuadVertex {
    nnh::Vec3 p, n;
    nnh::Vec2 uv;
};

/// Vertex `v` of a created quad (stride 16: position, normal, uv), decoded as the GPU would.
QuadVertex quad_vertex(const nnh::Mesh& m, int v) {
    const nnh::detail::MeshRecord* r = nnh::detail::mesh_get(m);
    std::size_t size = 0;
    const std::uint8_t* data = fake::mesh_data(r->handle, size);
    std::int16_t q[4], uv[2];
    std::int8_t n[4];
    std::memcpy(q, data + 16 * v, 8);
    std::memcpy(n, data + 16 * v + 8, 4);
    std::memcpy(uv, data + 16 * v + 12, 4);
    const nnh::detail::SubmeshRuntime& s = r->submeshes[0];
    return {{q[0] * r->pos_scale[0] + r->pos_offset[0], q[1] * r->pos_scale[1] + r->pos_offset[1],
             q[2] * r->pos_scale[2] + r->pos_offset[2]},
            {n[0] / 127.0f, n[1] / 127.0f, n[2] / 127.0f},
            {uv[0] * s.uv_scale[0] + s.uv_offset[0], uv[1] * s.uv_scale[1] + s.uv_offset[1]}};
}

bool close(float a, float b) { return std::fabs(a - b) < 1e-4f; }

nnh::Mesh g_quad;

} // namespace

NNH_TEST(quad_two_triangles_normals_plus_z) {
    restart();
    auto r = nnh::make_quad({.size = {2, 1}});
    CHECK(r.ok() && r.value().vertex_count() == 4 && r.value().triangle_count() == 2);
    const nnh::Mesh& m = r.value();
    for (int v = 0; v < 4; ++v) CHECK(quad_vertex(m, v).n == (nnh::Vec3{0, 0, 1}));
    const nnh::detail::MeshRecord* rec = nnh::detail::mesh_get(m);
    std::size_t size = 0;
    const std::uint8_t* data = fake::mesh_data(rec->handle, size);
    for (int t = 0; t < 2; ++t) {
        std::uint16_t i[3];
        std::memcpy(i, data + 16 * 4 + 6 * t, 6);
        const nnh::Vec3 a = quad_vertex(m, i[0]).p, b = quad_vertex(m, i[1]).p, c = quad_vertex(m, i[2]).p;
        CHECK(nnh::cross(b - a, c - a).z > 0); // counter-clockwise seen from +z
    }
    CHECK(close(m.bounds().min.x, -1) && close(m.bounds().max.x, 1) && close(m.bounds().max.y, 0.5f));
    nnh::shutdown();
}

NNH_TEST(quad_region_uv_over_texture_size) {
    restart();
    auto t = nnh::load_texture("hero"); // 64 × 32
    CHECK(t.ok());
    const nnh::Material3D m{.texture = nnh::texture_id(t.value())};
    auto r = nnh::make_quad({.region = {16, 8, 32, 16}}, m);
    CHECK(r.ok());
    float umin = 9, umax = -9, vmin = 9, vmax = -9;
    for (int v = 0; v < 4; ++v) {
        const QuadVertex x = quad_vertex(r.value(), v);
        umin = std::fmin(umin, x.uv.x), umax = std::fmax(umax, x.uv.x);
        vmin = std::fmin(vmin, x.uv.y), vmax = std::fmax(vmax, x.uv.y);
        // The top edge (y > 0) shows the region's top row (v = 0.25): the engine's v is 0 at the image's top.
        CHECK(close(x.uv.y, x.p.y > 0 ? 0.25f : 0.75f) && close(x.uv.x, x.p.x < 0 ? 0.25f : 0.75f));
    }
    CHECK(close(umin, 0.25f) && close(umax, 0.75f) && close(vmin, 0.25f) && close(vmax, 0.75f));
    auto whole = nnh::make_quad({}, m); // empty region: the whole texture
    CHECK(whole.ok());
    for (int v = 0; v < 4; ++v) {
        const QuadVertex x = quad_vertex(whole.value(), v);
        CHECK(close(x.uv.x, x.p.x < 0 ? 0 : 1) && close(x.uv.y, x.p.y > 0 ? 0 : 1));
    }
    nnh::shutdown();
}

NNH_TEST(quad_pivot_at_origin) {
    restart();
    auto r = nnh::make_quad({.size = {4, 2}, .pivot = {0, 1}}); // the bottom-left corner at the origin
    CHECK(r.ok());
    const nnh::Aabb3 b = r.value().bounds();
    CHECK(close(b.min.x, 0) && close(b.max.x, 4) && close(b.min.y, 0) && close(b.max.y, 2));
    auto top = nnh::make_quad({.size = {1, 1}, .pivot = {0.5f, 0}}); // the top edge's middle
    CHECK(top.ok() && close(top.value().bounds().max.y, 0) && close(top.value().bounds().min.y, -1));
    nnh::shutdown();
}

NNH_TEST(bad_size_refused) {
    restart();
    CHECK(!nnh::make_quad({.size = {0, 1}}).ok());
    CHECK(!nnh::make_quad({.size = {1, -2}}).ok());
    CHECK(nnh::make_quad({.size = {NAN, 1}}).error().code == nnh::ErrorCode::InvalidArgument);
    nnh::shutdown();
    restart(0);
    CHECK(nnh::make_quad().error().code == nnh::ErrorCode::Unsupported);
    nnh::shutdown();
}

NNH_TEST(one_sided_culled_from_behind) {
    restart();
    fake::enable_pixels_3d(true);
    nnh::gfx::set_clear_color(nnh::Screen::Top, {0, 0, 0, 255});
    auto r = nnh::make_quad({.size = {2, 2}}, {.base_color = {255, 0, 0, 255}, .lit = false});
    CHECK(r.ok());
    g_quad = std::move(r.value());
    next_frame();
    nnh::gfx3d::draw(nnh::Screen::Top, g_quad, at({}));
    next_frame();
    CHECK(fake::pixel_3d(200, 120).r == 255); // from the front
    nnh::gfx3d::draw(nnh::Screen::Top, g_quad,
                     nnh::Transform3D{.rotation = nnh::quat_axis_angle({0, 1, 0}, nnh::kHalfTurn)});
    next_frame();
    CHECK(fake::pixel_3d(200, 120).r == 0); // from behind: culled
    g_quad.reset();
    nnh::shutdown();
}

NNH_TEST(two_sided_drawn_from_behind) {
    restart();
    fake::enable_pixels_3d(true);
    nnh::gfx::set_clear_color(nnh::Screen::Top, {0, 0, 0, 255});
    auto r = nnh::make_quad({.size = {2, 2}, .two_sided = true}, {.base_color = {255, 0, 0, 255}, .lit = false});
    CHECK(r.ok() && !r.value().material(0).cull_back);
    g_quad = std::move(r.value());
    next_frame();
    nnh::gfx3d::draw(nnh::Screen::Top, g_quad,
                     nnh::Transform3D{.rotation = nnh::quat_axis_angle({0, 1, 0}, nnh::kHalfTurn)});
    next_frame();
    CHECK(fake::pixel_3d(200, 120).r == 255);
    g_quad.reset();
    nnh::shutdown();
}
