// The presentation pages' probes (spec 040 AC-8, FR-13): pixels of each page's probe pose (t = 0) and the colours the
// formulas give — unlit colours as they are; additive = what is behind + colour × alpha (±3); blended = the 8-bit mix
// (±3); a faded floor pixel = the clear colour mixed towards white by (depth − near) / near_fade at that pixel's depth
// (±6, the console's 24-bit vertex floats); the rest ±2 (spec 026's flat tolerance). Positions come from to_screen.
// Part B's fog and grey probes are in presentation_fog_grey.cpp.

#include <cmath>

#include "presentation_scene.hpp"

namespace {

constexpr nnh::Color kClear{20, 24, 40, 255}; // the top screen's clear colour (main.cpp)

nnh::Probe at(nnh::Vec2 p) { return {static_cast<std::int16_t>(p.x), static_cast<std::int16_t>(p.y)}; }

nnh::Probe at(int page, nnh::Vec3 world) { return at(nnh::gfx3d::to_screen(PresentationPages::camera(page, 0), world).pixel); }

/// The near-faded floor seen from the nearfade page's camera at pixel row `y` (the centre column).
nnh::Color faded_floor(int y) {
    const nnh::Camera3D c = PresentationPages::camera(3, 0);
    const nnh::SinCos h = nnh::sin_cos(c.fov_y * 0.5f);
    const float slope = ((static_cast<float>(y) + 0.5f) - 120.0f) / 120.0f * (h.sin / h.cos);
    const float depth = c.position.y / slope, f = (depth - c.near_plane) / 3.0f;
    const float k = f < 0 ? 0 : (f > 1 ? 1 : f);
    auto mix = [k](std::uint8_t from) { return static_cast<std::uint8_t>(from + (255 - from) * k + 0.5f); };
    return {mix(kClear.r), mix(kClear.g), mix(kClear.b), 255};
}

} // namespace

int presentation_probes(int page, PresentationProbe* out) {
    switch (page) {
    case 0: // billboards: screen-facing red, axis-facing green, a 16-pixel blue marker 10 units back
        out[0] = {at(0, {-2, 0, 0}), {255, 0, 0, 255}};
        out[1] = {at(0, {0, 0.4f, 0}), {0, 255, 0, 255}};
        out[2] = {at(0, {2, 0.5f, -10}), {0, 0, 255, 255}};
        return 3;
    case 1: // additive red over the wall, the blended square, the additive sphere
        out[0] = {at(1, {0, 0, 0}), {240, 40, 170, 255}, 3};
        out[1] = {at(1, {2, 0, 0}), {120, 20, 85, 255}, 3};
        out[2] = {at(1, {-2, 0, 0.55f}), {40, 160, 255, 255}, 3};
        out[3] = {at(1, {0, -2, -1}), {40, 40, 170, 255}};
        return 4;
    case 2: // the reticle and the marker over the sphere, the sphere around them
        out[0] = {at(2, {0, 0, 0}), {255, 0, 0, 255}};
        out[1] = {at(2, {1, 0.9f, 0.15f}), {255, 255, 0, 255}};
        out[2] = {at(2, {0, -1.0f, 1.0f}), {230, 230, 230, 255}};
        return 3;
    case 3: // the floor faded near the camera and solid farther; a streak before its fade, one past its end
        out[0] = {{200, 182}, faded_floor(182), 6};
        out[1] = {{200, 130}, {255, 255, 255, 255}};
        out[2] = {at(3, {-1, 1.5f, -4}), {255, 255, 255, 255}};
        out[3] = {at(3, {1.5f, 1.5f, -20}), kClear};
        return 4;
    case 5: return fog_probes(out);
    case 6: return grey_probes(out);
    default: { // sky: the cube 35 units ahead (far plane 40) over the sky; the sky in a corner; the sun
        const nnh::Camera3D c = PresentationPages::camera(4, 0);
        out[0] = {at(4, {5, 2, -5}), {255, 0, 0, 255}};
        out[1] = {{10, 10}, {30, 60, 170, 255}};
        out[2] = {at(nnh::gfx3d::to_screen(c, c.position + nnh::Vec3{0.35f, 0.25f, -1} * 1000.0f).pixel),
                  {255, 220, 80, 255}};
        return 3;
    }
    }
}

int presentation_stereo_probes(int eye, float slider, PresentationProbe* out) {
    const nnh::Camera3D c = PresentationPages::camera(2, 0);
    const nnh::Eye e = eye == 0 ? nnh::Eye::Left : nnh::Eye::Right;
    out[0] = {at(nnh::gfx3d::to_screen(c, {0, 0, 0}, e, slider).pixel), {255, 0, 0, 255}};
    out[1] = {at(nnh::gfx3d::to_screen(c, {1, 0.9f, 0.15f}, e, slider).pixel), {255, 255, 0, 255}};
    return 2;
}
