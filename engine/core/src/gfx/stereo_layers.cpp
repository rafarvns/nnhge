// 2D at a stereo depth, the game's side (nnh/stereo.hpp, spec 041 FR-5, FR-6, D66): the top screen's layer table and
// the parallax scope the draw list stamps on what it records. The 3D pass reads them (gfx3d/screen_pass.cpp); a game
// that never calls these links none of it.

#include <bit>
#include <cstdint>

#include "gfx/gfx_state.hpp"
#include "gfx/stereo_shift.hpp"
#include "nnh/assert.hpp"
#include "nnh/stereo.hpp"

namespace nnh {
namespace {

bool finite(float f) { return (std::bit_cast<std::uint32_t>(f) & 0x7F800000u) != 0x7F800000u; }

/// Asserts and refuses the bottom screen and a layer outside 0..15.
bool top_layer(Screen screen, int layer, const char* what) {
    if (screen != Screen::Top || layer < 0 || layer >= detail::kLayerCount) {
        NNH_ASSERT(false, "%s(%d): the top screen's layers 0..15 only", what, layer);
        (void)what;
        return false;
    }
    return true;
}

} // namespace

void stereo::set_layer_parallax(Screen screen, int layer, float pixels) {
    if (!top_layer(screen, layer, "stereo::set_layer_parallax")) return;
    if (!finite(pixels)) {
        NNH_ASSERT(false, "stereo::set_layer_parallax(%d): not finite", layer);
        return;
    }
    if (pixels > kMaxParallax || pixels < -kMaxParallax) {
        NNH_ASSERT(false, "stereo::set_layer_parallax(%d, %g): |parallax| ≤ %g", layer, static_cast<double>(pixels),
                   static_cast<double>(kMaxParallax));
        pixels = pixels > 0.0f ? kMaxParallax : -kMaxParallax;
    }
    detail::GfxState& g = detail::gfx_state();
    g.layer_parallax[layer] = pixels;
    g.layer_depth[layer] = 0.0f; // replaces a gfx3d::set_layer_depth()
}

float stereo::layer_parallax(Screen screen, int layer) {
    if (screen != Screen::Top || layer < 0 || layer >= detail::kLayerCount) return 0.0f;
    return detail::gfx_state().layer_parallax[layer];
}

void stereo::reset_layers(Screen screen) {
    if (screen != Screen::Top) return;
    detail::GfxState& g = detail::gfx_state();
    for (int i = 0; i < detail::kLayerCount; ++i) g.layer_parallax[i] = g.layer_depth[i] = 0.0f;
}

stereo::ParallaxScope::ParallaxScope(Screen screen, float pixels)
    : previous_(detail::gfx_state().draws.scope_parallax()), top_(screen == Screen::Top) {
    NNH_ASSERT(top_, "stereo::ParallaxScope: the top screen only");
    NNH_ASSERT(finite(pixels) && pixels <= kMaxParallax && pixels >= -kMaxParallax,
               "stereo::ParallaxScope(%g): a finite parallax, |parallax| ≤ %g", static_cast<double>(pixels),
               static_cast<double>(kMaxParallax));
    if (top_) detail::gfx_state().draws.set_scope_parallax(detail::encode_parallax(pixels));
}

stereo::ParallaxScope::~ParallaxScope() {
    if (top_) detail::gfx_state().draws.set_scope_parallax(previous_);
}

bool detail::gfx_layers_have_depth() {
    const GfxState& g = gfx_state();
    for (int i = 0; i < kLayerCount; ++i)
        if (g.layer_parallax[i] != 0.0f || g.layer_depth[i] != 0.0f) return true;
    return false;
}

} // namespace nnh
