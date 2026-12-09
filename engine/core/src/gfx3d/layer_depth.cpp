// 2D at a stereo depth in a frame with 3D (spec 041 FR-5 – FR-9, D66, D67): gfx3d::set_layer_depth (the depth form of a
// layer's parallax, resolved each frame with the top camera) and the frame's 2D shifts: each item and tile or particle
// batch of the built top pass gets its parallax (its own or its layer's) × the slider, clamped by the camera's comfort
// limits and split into whole pixels per eye. -ffp-contract=off.

#include <bit>
#include <cstdint>

#include "gfx/gfx_state.hpp"
#include "gfx/stereo_shift.hpp"
#include "gfx3d/comfort.hpp"
#include "gfx3d/stereo_2d.hpp"
#include "nnh/assert.hpp"
#include "nnh/stereo.hpp"

namespace nnh {

void gfx3d::set_layer_depth(Screen screen, int layer, float depth) {
    const bool finite = (std::bit_cast<std::uint32_t>(depth) & 0x7F800000u) != 0x7F800000u;
    if (screen != Screen::Top || layer < 0 || layer >= detail::kLayerCount || !finite || depth < 0.0f) {
        NNH_ASSERT(false, "gfx3d::set_layer_depth(%d, %g): a top-screen layer 0..15 and a depth ≥ 0", layer,
                   static_cast<double>(depth));
        return;
    }
    detail::GfxState& g = detail::gfx_state();
    g.layer_depth[layer] = depth;
    g.layer_parallax[layer] = 0.0f; // replaces a stereo::set_layer_parallax()
}

namespace detail {

bool stereo_2d_left(const Camera3D& camera, float slider, const Pass2D& pass, std::int16_t* split_dx_left,
                    std::int16_t* split_dx_right) {
    GfxState& g = gfx_state();
    if (g.item_parallax == nullptr || (!g.draws.any_own_parallax() && !gfx_layers_have_depth())) return false;
    Shift2D f;
    const float s = slider > 1.0f ? 1.0f : slider;
    // FR-7: a parallax in pixels at slider 1 scales like the 3D picture, by the frame's separation over slider 1's (the
    // slider itself unless max_behind caps the separation), so parallax(camera, depth, 1) lands at that depth.
    const float full = stereo_separation(camera, 1.0f);
    f.scale = full > 0.0f ? stereo_separation(camera, s) / full : 0.0f;
    f.front = camera.stereo.max_pop_out;
    f.back = camera.stereo.max_behind;
    for (int i = 0; i < kLayerCount; ++i)
        f.layers[i] = g.layer_depth[i] > 0.0f ? gfx3d::parallax(camera, g.layer_depth[i], s)
                                              : g.layer_parallax[i] * f.scale;
    bool moved = shift_items_left(f, g.pass, g.item_parallax, pass.items);
    for (int k = 0; k < pass.splits; ++k) {
        const stereo::EyeShift s = stereo::eye_shift(item_parallax(f, g.splits[k].parallax, g.splits[k].layer));
        split_dx_left[k] = static_cast<std::int16_t>(s.left);
        split_dx_right[k] = static_cast<std::int16_t>(s.right);
        moved = moved || s.left != 0 || s.right != 0;
    }
    return moved;
}

void stereo_2d_right(const Pass2D& pass) {
    GfxState& g = gfx_state();
    shift_items_right(g.pass, g.item_parallax, pass.items);
}

} // namespace detail
} // namespace nnh
