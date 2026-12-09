// Platform contract conformance for 3D (spec 026, nnh/platform/video3d.hpp): every platform with 3D starts it, copies
// a mesh and frees it, and runs an empty pass between 2D draws without failing.

#include <cstring>

#include "nnh/app.hpp"
#include "nnh/platform/app.hpp"
#include "nnh/platform/video.hpp"
#include "nnh/platform/video3d.hpp"
#include "test.hpp"

NNH_TEST(video3d_starts_copies_a_mesh_and_runs_a_pass) {
    nnh::AppConfig config;
    config.gfx.max_draws_3d = 8;
    CHECK(nnh::platform::init(config));
    CHECK(nnh::platform::video3d_init({.max_draws = 8}));
    const std::int16_t vertices[3 * 6] = {0, 0, 0, 0, 0, 127, 1000, 0, 0, 0, 0, 127, 0, 1000, 0, 0, 0, 127};
    const std::uint16_t indices[3] = {0, 1, 2};
    nnh::platform::MeshUpload up;
    up.vertices = vertices;
    up.vertex_count = 3;
    up.stride = 12;
    up.indices = indices;
    up.index_count = 3;
    nnh::platform::MeshInfo info;
    CHECK(nnh::platform::mesh_create(up, info) && info.handle != 0 && info.bytes >= 3 * 12 + 3 * 2);
    CHECK(nnh::platform::poll_events());
    nnh::platform::begin_frame({0, 0, 0, 255}, {0, 0, 0, 255});
    nnh::platform::Pass3D pass;
    for (int i = 0; i < 16; ++i) pass.projection[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    nnh::platform::begin_3d(nnh::Screen::Top, pass);
    nnh::platform::Draw3D draw;
    draw.mesh = info.handle;
    draw.index_count = 3;
    nnh::platform::draw_3d(draw);
    nnh::platform::end_3d();
    nnh::platform::end_frame();
    nnh::platform::mesh_destroy(info.handle);
    nnh::platform::video3d_shutdown();
    nnh::platform::shutdown();
}

// Spec 040 (T4.1): a dynamic mesh is written every frame and drawn like any mesh, then destroyed.
NNH_TEST(dynamic_mesh_written_vertices_drawn) {
    nnh::AppConfig config;
    config.gfx.max_draws_3d = 8;
    CHECK(nnh::platform::init(config));
    CHECK(nnh::platform::video3d_init({.max_draws = 8}));
    const std::uint16_t indices[6] = {0, 1, 2, 0, 2, 3};
    nnh::platform::MeshInfo info;
    CHECK(nnh::platform::mesh_create_dynamic(4, indices, 6, info) && info.handle != 0);
    CHECK(info.bytes >= 4 * 20 + 6 * 2);
    for (int frame = 0; frame < 2; ++frame) {
        auto* v = static_cast<std::uint8_t*>(nnh::platform::mesh_dynamic_vertices(info.handle));
        CHECK(v != nullptr);
        if (v == nullptr) break;
        const std::int16_t corners[4][2] = {{-1000, -1000}, {1000, -1000}, {1000, 1000}, {-1000, 1000}};
        for (int i = 0; i < 4; ++i) {
            const std::int16_t q[4] = {corners[i][0], corners[i][1], 0, 0};
            const std::int8_t n[4] = {0, 0, 127, 0};
            const std::int16_t uv[2] = {0, 0};
            const std::uint8_t c[4] = {255, 255, 255, 255};
            std::memcpy(v + i * 20, q, 8);
            std::memcpy(v + i * 20 + 8, n, 4);
            std::memcpy(v + i * 20 + 12, uv, 4);
            std::memcpy(v + i * 20 + 16, c, 4);
        }
        nnh::platform::mesh_dynamic_written(info.handle, 4);
        CHECK(nnh::platform::poll_events());
        nnh::platform::begin_frame({0, 0, 0, 255}, {0, 0, 0, 255});
        nnh::platform::Pass3D pass;
        for (int i = 0; i < 16; ++i) pass.projection[i] = (i % 5 == 0) ? 1.0f : 0.0f;
        nnh::platform::begin_3d(nnh::Screen::Top, pass);
        nnh::platform::Draw3D draw;
        draw.mesh = info.handle;
        draw.index_count = 6;
        draw.model_view[0] = draw.model_view[5] = draw.model_view[10] = 0.001f;
        draw.material.alpha = 3; // spec 040: additive, depth mode 1 and a fade reach every backend
        draw.depth = 1;
        draw.fade[2] = 0.5f, draw.fade[3] = 0.5f;
        nnh::platform::draw_3d(draw);
        nnh::platform::end_3d();
        nnh::platform::end_frame();
    }
    nnh::platform::mesh_destroy(info.handle);
    nnh::platform::video3d_shutdown();
    nnh::platform::shutdown();
}
