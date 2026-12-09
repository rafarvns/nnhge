// Billboards recorded (spec 040 FR-2, FR-15, T4.2, AC-1, AC-12): the reservation, misuse, the recorded quad's values,
// culling, the draw and reservation limits, and freeing.

#include <cmath>
#include <utility>

#include "gfx3d/gfx3d_state.hpp"
#include "gfx3d_fixture.hpp"
#include "nnh/memory.hpp"
#include "nnh/texture.hpp"

namespace nnh {
NNH_MEM_TAG_EXTERN(gfx3d);
}

using namespace gfx3d_test;
using nnh::Billboard;
using nnh::Screen;

namespace {

void reserve(int n) { CHECK(nnh::gfx3d::reserve_billboards(n).ok()); }

void spark(nnh::Vec3 at) { nnh::gfx3d::draw_billboard(Screen::Top, {.position = at, .size = {0.5f, 0.5f}}); }

} // namespace

NNH_TEST(without_reservation_asserts) {
    restart();
    next_frame();
    CHECK(asserts_or_is_ignored([] { spark({}); }));
    next_frame();
    CHECK(nnh::gfx3d::stats().draws == 0 && nnh::gfx3d::stats().max_billboards == 0);
    nnh::shutdown();
}

NNH_TEST(reserve_with_3d_off_unsupported) {
    restart(0);
    const auto r = nnh::gfx3d::reserve_billboards(16);
    CHECK(!r.ok() && r.error().code == nnh::ErrorCode::Unsupported);
    nnh::shutdown();
    restart();
    CHECK(nnh::gfx3d::reserve_billboards(-1).error().code == nnh::ErrorCode::InvalidArgument);
    CHECK(nnh::gfx3d::reserve_billboards(4097).error().code == nnh::ErrorCode::InvalidArgument);
    nnh::shutdown();
}

NNH_TEST(record_carries_region_tint_rotation_pivot) {
    restart();
    reserve(8);
    auto t = nnh::load_texture("hero"); // 64 × 32
    CHECK(t.ok());
    next_frame();
    nnh::gfx3d::draw_billboard(Screen::Top, {.position = {1, 2, -3},
                                             .size = {2, 1},
                                             .texture = nnh::texture_id(t.value()),
                                             .region = {16, 8, 32, 16},
                                             .tint = {10, 20, 30, 40},
                                             .rotation = 0.5f,
                                             .pivot = {0.25f, 1}});
    const nnh::detail::State3D& g = nnh::detail::state3d();
    CHECK(g.count == 1 && g.billboard_count == 1);
    const nnh::detail::DrawRecord& r = g.records[0];
    const nnh::detail::BillboardRecord& b = g.billboards[r.reserved];
    CHECK((r.flags & nnh::detail::kRecordBillboard) != 0 && r.mesh_slot == -1);
    CHECK(r.tint.r == 10 && r.tint.g == 20 && r.tint.b == 30 && r.tint.a == 40);
    CHECK(b.uv[0] == 0.25f && b.uv[1] == 0.25f && b.uv[2] == 0.75f && b.uv[3] == 0.75f);
    CHECK(b.rotation == 0.5f && b.pivot == (nnh::Vec2{0.25f, 1}) && b.size == (nnh::Vec2{2, 1}));
    CHECK(b.position == (nnh::Vec3{1, 2, -3}));
    // Without a material: unlit, cut-out at 128, both faces, vertex colours (the tint rides on them).
    CHECK(!r.material.lit && r.material.alpha == nnh::AlphaMode::Cutout && r.material.alpha_cutoff == 128);
    CHECK(!r.material.cull_back && r.material.vertex_colors && r.material.texture == nnh::texture_id(t.value()));
    next_frame();
    CHECK(nnh::gfx3d::stats().draws == 1 && nnh::gfx3d::stats().max_billboards == 8);
    nnh::shutdown();
}

NNH_TEST(outside_view_counted_culled) {
    restart();
    reserve(8);
    next_frame();
    spark({0, 0, 20}); // behind the camera at z = 5
    spark({0, 0, 0});
    next_frame();
    CHECK(nnh::gfx3d::stats().culled == 1 && nnh::gfx3d::stats().submissions == 1);
    nnh::shutdown();
}

NNH_TEST(past_max_draws_dropped) {
    restart(2);
    reserve(8);
    next_frame();
    spark({});
    spark({});
    CHECK(asserts_or_is_ignored([] { spark({}); }));
    next_frame();
    CHECK(nnh::gfx3d::stats().draws == 2 && nnh::gfx3d::stats().dropped_total == 1);
    nnh::shutdown();
}

NNH_TEST(past_reservation_dropped) {
    restart();
    reserve(2);
    next_frame();
    spark({});
    spark({});
    CHECK(asserts_or_is_ignored([] { spark({}); }));
    next_frame();
    CHECK(nnh::gfx3d::stats().draws == 2 && nnh::gfx3d::stats().dropped_total == 1);
    nnh::shutdown();
}

NNH_TEST(negative_size_asserts) {
    restart();
    reserve(4);
    next_frame();
    CHECK(asserts_or_is_ignored([] { nnh::gfx3d::draw_billboard(Screen::Top, {.size = {-1, 1}}); }));
    CHECK(asserts_or_is_ignored([] { nnh::gfx3d::draw_billboard(Screen::Top, {.size = {1, NAN}}); }));
    CHECK(asserts_or_is_ignored([] { nnh::gfx3d::draw_billboard(Screen::Top, {}, {.fade_start = 4, .fade_end = 2}); }));
    next_frame();
    CHECK(nnh::gfx3d::stats().draws == 0);
    nnh::shutdown();
}

NNH_TEST(zero_axis_asserts) {
    restart();
    reserve(4);
    next_frame();
    CHECK(asserts_or_is_ignored([] {
        nnh::gfx3d::draw_billboard(Screen::Top, {.facing = nnh::Facing3D::Axis, .axis = {0, 0, 0}});
    }));
    next_frame();
    CHECK(nnh::gfx3d::stats().draws == 0);
    nnh::shutdown();
}

NNH_TEST(reserve_0_frees) {
    restart();
    const int meshes = fake::pass3d_log().live_meshes;
    const std::size_t heap = nnh::mem::tag_stats(nnh::nnh_mem_tag_gfx3d).bytes;
    reserve(16);
    CHECK(fake::pass3d_log().live_meshes == meshes + 2 && nnh::gfx3d::stats().max_billboards == 16);
    CHECK(nnh::mem::tag_stats(nnh::nnh_mem_tag_gfx3d).bytes > heap);
    std::printf("    16 billboards: %zu heap bytes, %zu mesh bytes\n",
                nnh::mem::tag_stats(nnh::nnh_mem_tag_gfx3d).bytes - heap, nnh::gfx3d::stats().mesh_bytes);
    reserve(32); // a new reservation replaces the old one
    CHECK(fake::pass3d_log().live_meshes == meshes + 2 && nnh::gfx3d::stats().max_billboards == 32);
    reserve(0);
    next_frame();
    next_frame();
    CHECK(fake::pass3d_log().live_meshes == meshes && nnh::gfx3d::stats().max_billboards == 0);
    CHECK(nnh::mem::tag_stats(nnh::nnh_mem_tag_gfx3d).bytes == heap);
    reserve(4); // freed again at shutdown
    nnh::shutdown();
    CHECK(fake::pass3d_log().live_meshes == 0);
}

// Review S1 (D47): replaced dynamic meshes wait for the GPU; a failed reservation frees only what it made.
NNH_TEST(reserve_inside_a_frame_retires_the_old_meshes) {
    restart();
    const int meshes = fake::pass3d_log().live_meshes;
    reserve(16);
    next_frame();
    spark({});
    next_frame(); // the GPU may draw that frame's quads now
    reserve(32);  // inside the next frame: the old pair waits
    CHECK(fake::pass3d_log().live_meshes == meshes + 4);
    next_frame();
    next_frame();
    CHECK(fake::pass3d_log().live_meshes == meshes + 2);
    CHECK(fake::state().destroyed_while_gpu_busy == 0);
    nnh::shutdown();
}

NNH_TEST(reserve_failing_keeps_the_retired_meshes_and_the_accounting) {
    restart();
    const int meshes = fake::pass3d_log().live_meshes;
    const std::size_t linear = nnh::mem::region_stats(nnh::MemRegion::Linear).bytes;
    reserve(16);
    next_frame();
    spark({});
    next_frame();
    fake::set_mesh_create_fails(true);
    const auto r = nnh::gfx3d::reserve_billboards(64);
    fake::set_mesh_create_fails(false);
    CHECK(!r.ok() && r.error().code == nnh::ErrorCode::OutOfMemory);
    CHECK(nnh::gfx3d::stats().max_billboards == 0);
    CHECK(fake::pass3d_log().live_meshes == meshes + 2); // the old pair is still retired, not destroyed
    next_frame();
    next_frame();
    CHECK(fake::pass3d_log().live_meshes == meshes && fake::state().destroyed_while_gpu_busy == 0);
    CHECK(nnh::mem::region_stats(nnh::MemRegion::Linear).bytes == linear);
    CHECK(asserts_or_is_ignored([] { spark({}); })); // no reservation now
    nnh::shutdown();
}
