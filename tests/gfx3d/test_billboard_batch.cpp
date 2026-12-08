// Billboard batches (spec 040 FR-5, T4.3, AC-2): consecutive billboards in the order with the same material, group and
// fades are one submission; their quads are written into this frame's dynamic mesh in order (back to front when
// blended), quantised over the run's bounds; the two dynamic meshes alternate by frame.

#include <cmath>
#include <cstring>

#include "gfx3d/billboard_geometry.hpp"
#include "gfx3d/gfx3d_state.hpp"
#include "gfx3d_fixture.hpp"

using namespace gfx3d_test;
using nnh::Screen;
using nnh::Vec3;

namespace {

nnh::Mesh g_cube;

void reserve(int n) { CHECK(nnh::gfx3d::reserve_billboards(n).ok()); }

/// The view-space position of vertex `v` of the dynamic mesh a draw reads, through the draw's model-view.
Vec3 view_vertex(const nnh::platform::Draw3D& d, int v) {
    std::size_t size = 0;
    const std::uint8_t* data = fake::mesh_data(d.mesh, size);
    std::int16_t q[4];
    std::memcpy(q, data + 20 * v, 8);
    const float* m = d.model_view;
    Vec3 out;
    float* o[3] = {&out.x, &out.y, &out.z};
    for (int r = 0; r < 3; ++r) *o[r] = ((m[r * 4] * q[0] + m[r * 4 + 1] * q[1]) + m[r * 4 + 2] * q[2]) + m[r * 4 + 3];
    return out;
}

} // namespace

NNH_TEST(sixteen_same_material_one_submission) {
    restart();
    reserve(32);
    next_frame();
    for (int i = 0; i < 16; ++i)
        nnh::gfx3d::draw_billboard(Screen::Top, {.position = {static_cast<float>(i % 4) - 1.5f, static_cast<float>(i / 4) - 1.5f, 0},
                                                 .size = {0.4f, 0.4f}});
    next_frame();
    CHECK(nnh::gfx3d::stats().draws == 16 && nnh::gfx3d::stats().submissions == 1);
    const nnh::platform::Draw3D* d[4];
    CHECK(last_draws(d, 4) == 1 && d[0]->index_count == 16 * 6 && d[0]->first_index == 0);
    CHECK(fake::pass3d_log().last_dynamic_count == 16 * 4);
    nnh::shutdown();
}

NNH_TEST(sixteen_alternating_sixteen_submissions) {
    restart();
    reserve(32);
    next_frame();
    const nnh::Material3D a{.base_color = {255, 0, 0, 255}, .lit = false};
    const nnh::Material3D b{.base_color = {0, 0, 255, 255}, .lit = false};
    for (int i = 0; i < 16; ++i)
        nnh::gfx3d::draw_billboard(Screen::Top, {.position = {static_cast<float>(i % 4) - 1.5f, static_cast<float>(i / 4) - 1.5f, 0},
                                                 .size = {0.4f, 0.4f},
                                                 .material = i % 2 == 0 ? &a : &b});
    next_frame();
    CHECK(nnh::gfx3d::stats().submissions == 16);
    nnh::shutdown();
}

NNH_TEST(group_or_fade_change_breaks_run) {
    restart();
    reserve(8);
    next_frame();
    nnh::gfx3d::draw_billboard(Screen::Top, {.position = {-1, 0, 0}});
    nnh::gfx3d::draw_billboard(Screen::Top, {.position = {0, 0, 0}});
    nnh::gfx3d::draw_billboard(Screen::Top, {.position = {0, 1, 0}}, {.group = nnh::DrawGroup3D::Overlay});
    nnh::gfx3d::draw_billboard(Screen::Top, {.position = {1, 0, 0}}, {.fade_start = 50, .fade_end = 60});
    nnh::gfx3d::draw_billboard(Screen::Top, {.position = {1, 1, 0}}, {.fade_start = 50, .fade_end = 60});
    next_frame();
    CHECK(nnh::gfx3d::stats().submissions == 3); // {1st, 2nd}, {4th, 5th}, {overlay}
    const nnh::platform::Draw3D* d[4];
    CHECK(last_draws(d, 4) == 3 && d[0]->index_count == 12 && d[1]->index_count == 12 && d[2]->depth == 1);
    CHECK(d[1]->fade[2] == 0 && d[1]->fade[3] == 1); // its fade can't bite: an opaque run sends none (contract)
    nnh::shutdown();
}

NNH_TEST(each_fade_value_breaks_run) { // review 2: one fade value apart is a new run (they are the run's own fades)
    restart();
    reserve(8);
    next_frame();
    const nnh::DrawOptions3D opts[4] = {{.near_fade = 0.5f, .fade_start = 50, .fade_end = 60},
                                        {.near_fade = 0.5f, .fade_start = 50, .fade_end = 70},
                                        {.near_fade = 0.5f, .fade_start = 40, .fade_end = 70},
                                        {.near_fade = 0.25f, .fade_start = 40, .fade_end = 70}};
    for (int i = 0; i < 4; ++i)
        nnh::gfx3d::draw_billboard(Screen::Top, {.position = {static_cast<float>(i) - 1.5f, 0, 0}}, opts[i]);
    next_frame();
    CHECK(nnh::gfx3d::stats().submissions == 4);
    nnh::shutdown();
}

NNH_TEST(blended_run_written_back_to_front) {
    restart();
    reserve(8);
    next_frame();
    const nnh::Material3D glow{.alpha = nnh::AlphaMode::Add, .lit = false};
    for (const float z : {2.0f, -6.0f, -1.0f}) // near, far, middle in call order
        nnh::gfx3d::draw_billboard(Screen::Top, {.position = {0, 0, z}, .material = &glow});
    next_frame();
    const nnh::platform::Draw3D* d[2];
    CHECK(last_draws(d, 2) == 1 && d[0]->material.alpha == 3 && d[0]->index_count == 18);
    const float z0 = view_vertex(*d[0], 0).z, z1 = view_vertex(*d[0], 4).z, z2 = view_vertex(*d[0], 8).z;
    std::printf("    quads at view z %.3f %.3f %.3f\n", z0, z1, z2);
    CHECK(z0 < z1 && z1 < z2 && std::fabs(z0 + 11) < 1e-3f && std::fabs(z2 + 3) < 1e-3f);
    nnh::shutdown();
}

NNH_TEST(quantised_corners_within_a_step) {
    restart();
    reserve(8);
    next_frame();
    nnh::Camera3D cam;
    cam.rotation = nnh::quat_euler(0.3f, -0.2f, 0);
    cam.position = {0, 1, 6};
    nnh::gfx3d::set_camera(Screen::Top, cam);
    const nnh::Billboard bb[2] = {{.position = {-2, 0, -1}, .size = {1.5f, 1}, .rotation = 0.4f},
                                  {.position = {3, 2, -4}, .size = {0.5f, 2}, .pivot = {0, 1}}};
    for (const nnh::Billboard& b : bb) nnh::gfx3d::draw_billboard(Screen::Top, b);
    next_frame();
    const nnh::platform::Draw3D* d[2];
    CHECK(last_draws(d, 2) == 1);
    const nnh::Mat4 view = nnh::look_at(cam.position, cam.position + nnh::rotate(cam.rotation, {0, 0, -1}),
                                        nnh::rotate(cam.rotation, {0, 1, 0}));
    float worst = 0;
    for (int i = 0; i < 2; ++i) {
        Vec3 k[4];
        nnh::detail::billboard_corners(bb[i].position, bb[i].size, bb[i].pivot,
                                       nnh::detail::billboard_basis(cam, nnh::Facing3D::Screen, {}, bb[i].rotation), k);
        for (int c = 0; c < 4; ++c) {
            const Vec3 want = nnh::transform_point(view, k[c]), got = view_vertex(*d[0], i * 4 + c);
            worst = std::fmax(worst, nnh::length(want - got));
        }
    }
    std::printf("    worst corner error %g\n", worst);
    CHECK(worst < 10.0f / 32767); // the run's extent is under 10 units: within a step
    nnh::shutdown();
}

NNH_TEST(parity_alternates_meshes) {
    restart();
    reserve(4);
    nnh::platform::MeshHandle seen[3] = {};
    for (int f = 0; f < 3; ++f) {
        next_frame();
        nnh::gfx3d::draw_billboard(Screen::Top, {});
        next_frame();
        const nnh::platform::Draw3D* d[2];
        CHECK(last_draws(d, 2) == 1 && d[0]->mesh == fake::pass3d_log().last_dynamic_mesh);
        seen[f] = d[0]->mesh;
    }
    CHECK(seen[0] != seen[1] && seen[1] != seen[2] && seen[0] != 0);
    nnh::shutdown();
}

// ---- Review edge cases (S2, S3) -----------------------------------------------------------------------------------

NNH_TEST(far_apart_billboards_split_the_run) {
    restart();
    reserve(8);
    next_frame();
    nnh::Camera3D cam;
    cam.far_plane = 5000;
    cam.position = {0, 0, 10};
    nnh::gfx3d::set_camera(Screen::Top, cam);
    const nnh::Billboard spark{.size = {0.2f, 0.2f}};
    nnh::Billboard a = spark, b = spark, c = spark;
    a.position = {0, 0, 0}, b.position = {0.5f, 0, -2000}, c.position = {1, 0, 0};
    for (const nnh::Billboard& each : {a, c, b}) nnh::gfx3d::draw_billboard(Screen::Top, each); // a, c join; b doesn't
    next_frame();
    CHECK(nnh::gfx3d::stats().submissions == 2);
    const nnh::platform::Draw3D* d[3];
    CHECK(last_draws(d, 3) == 2);
    // Each run's step stays under 1/256 of its quads: the near pair's corners within 0.2 / 256.
    const nnh::Mat4 view = nnh::look_at(cam.position, {0, 0, 0});
    Vec3 k[4];
    nnh::detail::billboard_corners(a.position, a.size, a.pivot, nnh::detail::billboard_basis(cam, nnh::Facing3D::Screen, {}, 0), k);
    float worst = 0;
    for (int i = 0; i < 4; ++i) worst = std::fmax(worst, nnh::length(nnh::transform_point(view, k[i]) - view_vertex(*d[0], i)));
    std::printf("    near run corner error %g\n", worst);
    CHECK(worst < 0.2f / 256);
    nnh::shutdown();
}

NNH_TEST(opaque_run_with_a_fade_that_cannot_bite_sends_no_fade) {
    restart();
    reserve(4);
    next_frame();
    nnh::gfx3d::draw_billboard(Screen::Top, {}, {.near_fade = 1}); // 5 units away: can't fade
    next_frame();
    const nnh::platform::Draw3D* d[2];
    CHECK(last_draws(d, 2) == 1 && d[0]->material.alpha == 1);
    CHECK(d[0]->fade[0] == 0 && d[0]->fade[1] == 1 && d[0]->fade[2] == 0 && d[0]->fade[3] == 1);
    nnh::gfx3d::draw_billboard(Screen::Top, {.position = {0, 0, 4}}, {.near_fade = 1}); // 1 unit away: fades
    next_frame();
    CHECK(last_draws(d, 2) == 1 && d[0]->material.alpha == 2 && d[0]->fade[0] != 0); // cut-out turned blended
    nnh::shutdown();
}

NNH_TEST(runs_follow_the_pass_order) {
    restart();
    reserve(8);
    g_cube = cube();
    next_frame();
    const nnh::Material3D glow{.alpha = nnh::AlphaMode::Add, .lit = false};
    nnh::gfx3d::draw_billboard(Screen::Top, {.position = {-1, 0, 0}});                    // opaque A
    nnh::gfx3d::draw_billboard(Screen::Top, {.position = {0, 0, 0}, .material = &glow}); // blended B
    nnh::gfx3d::draw_billboard(Screen::Top, {.position = {1, 0, 0}});                     // opaque C
    next_frame();
    CHECK(nnh::gfx3d::stats().submissions == 2); // {A, C} and {B}
    nnh::gfx3d::draw_billboard(Screen::Top, {.position = {-1, 0, 0}, .material = &glow});
    nnh::gfx3d::draw(Screen::Top, g_cube, at({0, 0, -0.5f}), {.material = &glow}); // a mesh between them
    nnh::gfx3d::draw_billboard(Screen::Top, {.position = {1, 0, -1}, .material = &glow});
    next_frame();
    CHECK(nnh::gfx3d::stats().submissions == 3);
    nnh::gfx3d::draw_billboard(Screen::Top, {.position = {0, 0, -1}}, {.group = nnh::DrawGroup3D::Background});
    nnh::gfx3d::draw_billboard(Screen::Top, {.position = {0.5f, 0, -1}}, {.group = nnh::DrawGroup3D::Background});
    next_frame();
    CHECK(nnh::gfx3d::stats().submissions == 2); // background billboards are always alone
    g_cube.reset();
    nnh::shutdown();
}
