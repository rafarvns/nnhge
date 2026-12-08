#pragma once
// Shared helpers for spec 040's pixel tests: an engine with 3D and pixels on the fake platform (mono or stereo),
// unlit materials, a few meshes held across a test, colour checks.

#include <cmath>
#include <cstdio>
#include <utility>

#include "gfx3d_fixture.hpp"
#include "nnh/system.hpp"

namespace presentation_test {

namespace fake = nnh::platform_fake;

inline nnh::Mesh g_a, g_b, g_c;

/// 3D and the fake's rasteriser on, clear colour black; `slider` > 0 makes the top screen stereo.
inline void restart_pixels(float slider = 0, int max_draws = 64) {
    nnh::shutdown();
    fake::reset();
    if (slider > 0) {
        fake::set_capabilities({nnh::Capability::SecondScreen, nnh::Capability::Stereo3D});
        fake::set_stereo_slider(slider);
    }
    nnh::AppConfig config;
    config.gfx.max_draws_3d = max_draws;
    CHECK(nnh::init(config));
    nnh::gfx::set_clear_color(nnh::Screen::Top, {0, 0, 0, 255});
    fake::enable_pixels_3d(true);
}

inline void release() {
    g_a.reset(), g_b.reset(), g_c.reset();
    nnh::shutdown();
}

inline nnh::Material3D unlit(nnh::Color c, nnh::AlphaMode mode = nnh::AlphaMode::Opaque) {
    return {.base_color = c, .alpha = mode, .lit = false};
}

inline nnh::Mesh sphere(float radius, bool cull_back = true) {
    auto r = nnh::make_sphere(radius, 12, 24, {.cull_back = cull_back});
    CHECK(r.ok());
    return r ? std::move(r.value()) : nnh::Mesh{};
}

inline nnh::Mesh plane(float size, int subdivisions) {
    auto r = nnh::make_plane(size, size, subdivisions);
    CHECK(r.ok());
    return r ? std::move(r.value()) : nnh::Mesh{};
}

inline bool same(nnh::Color a, nnh::Color b, int tolerance = 0) {
    return std::abs(a.r - b.r) <= tolerance && std::abs(a.g - b.g) <= tolerance && std::abs(a.b - b.b) <= tolerance;
}

/// The mean x of the pure red pixels on row `y` of an eye's last picture (−1 when none).
inline float red_centre_x(std::uint8_t eye, int y) {
    int sum = 0, n = 0;
    for (int x = 0; x < 400; ++x) {
        const nnh::Color c = fake::pixel_3d(eye, x, y);
        if (c.r == 255 && c.g == 0 && c.b == 0) sum += x, ++n;
    }
    return n > 0 ? static_cast<float>(sum) / static_cast<float>(n) + 0.5f : -1.0f;
}

} // namespace presentation_test
