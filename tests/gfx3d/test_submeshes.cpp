// Submissions in the 3D stats (spec 038 T3.4, FR-10, AC-6): a mesh of four submeshes drawn once is one draw recorded
// and four submissions, each submesh costing what a draw costs on the GPU.

#include "gfx3d_fixture.hpp"
#include "nnh/gfx3d.hpp"
#include "nnh/mesh.hpp"

using namespace gfx3d_test;

NNH_TEST(four_submeshes_one_draw_four_submissions) {
    restart();
    // Four separate triangles, each its own submesh with its own colour (so no two merge).
    const nnh::Vec3 positions[12] = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {2, 0, 0}, {3, 0, 0}, {2, 1, 0},
                                     {4, 0, 0}, {5, 0, 0}, {4, 1, 0}, {6, 0, 0}, {7, 0, 0}, {6, 1, 0}};
    nnh::SubmeshDesc parts[4];
    for (int i = 0; i < 4; ++i) {
        parts[i].first_index = i * 3;
        parts[i].index_count = 3;
        parts[i].material.base_color = nnh::rgb(static_cast<std::uint8_t>(60 * i), 100, 200);
        parts[i].material.lit = false;
    }
    auto made = nnh::create_mesh({.positions = positions, .vertex_count = 12, .submeshes = parts, .submesh_count = 4});
    CHECK(made.ok());
    if (!made.ok()) return;
    const nnh::Mesh mesh = std::move(made.value());
    CHECK(mesh.submesh_count() == 4);
    next_frame();
    nnh::gfx3d::draw(nnh::Screen::Top, mesh, at({-3.5f, -0.5f, -8}));
    next_frame();
    CHECK(nnh::gfx3d::stats().draws == 1);
    CHECK(nnh::gfx3d::stats().submissions == 4);
    const nnh::platform::Draw3D* d[8];
    CHECK(last_draws(d, 8) == 4);
    nnh::shutdown();
}
