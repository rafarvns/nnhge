// Spec 040 part B's pages (presentation_scene.hpp): fog and grey, with their probes.
//   fog   the console spike's setup (T8.4): camera at the origin, planes 0.5..50, fog 8..40 towards (190, 200, 220),
//         the clear colour the same. The probed quads face the camera (one view depth each) in the upper half, where no
//         scenery reaches: red at 4, green at 24, blue at 46, then two pairs (white at 12 over magenta at 30, drawn first
//         and last: the depth test in the W-buffer pass). A floor and pillars recede into the fog below the horizon; a
//         yellow marker at 45 has a material with fog = false. The wants are the fog unit's model (the shared table
//         read as the 3DS stores it, the mix truncated): the simulator gives them exactly, the console came within 1
//         of them in the spike (tolerance 3).
//   grey  the world (floor) at the screen's saturation 0, the ship overriding it with 1; lit quads (blue, orange) at
//         saturation 1, 0 and 0.5. The lit colour's want is the lighting formula (±6, the console's lighting tables);
//         the others are relative: the reference saturation of what the quad at 1 read (±3; the console came within 2).

#include <nnh/transform.hpp>

#include "presentation_scene.hpp"

namespace {

using nnh::Screen;

constexpr nnh::Color kClear{20, 24, 40, 255}; // the top screen's clear colour (main.cpp)
constexpr nnh::Color kRed{230, 50, 50, 255}, kGreen{40, 200, 60, 255}, kBlue{50, 80, 230, 255};
constexpr nnh::Color kNear{235, 235, 235, 255}, kFar{220, 40, 200, 255}, kMarker{255, 220, 60, 255};

/// A fog page quad: colour, centre and half size in normalised device coordinates, view depth, fogged or not.
struct FogQuad {
    nnh::Color colour;
    float x, y, half_w, half_h, depth;
};

// Opaque draws keep call order: pair A near first, pair B far first.
constexpr FogQuad kQuads[] = {
    {kRed, -0.6f, 0.6f, 0.18f, 0.2f, 4},      {kGreen, 0, 0.6f, 0.18f, 0.2f, 24},
    {kBlue, 0.6f, 0.6f, 0.18f, 0.2f, 46},     {kNear, -0.55f, 0.22f, 0.15f, 0.14f, 12},
    {kFar, -0.35f, 0.22f, 0.15f, 0.14f, 30},  {kFar, 0.35f, 0.22f, 0.15f, 0.14f, 30},
    {kNear, 0.55f, 0.22f, 0.15f, 0.14f, 12},  {kMarker, 0, 0.02f, 0.04f, 0.04f, 45},
};
constexpr int kQuadCount = static_cast<int>(sizeof kQuads / sizeof kQuads[0]);

/// The world point at normalised device coordinates (x, y) and view depth `depth` of the fog page's camera.
nnh::Vec3 ndc_point(float x, float y, float depth) {
    const nnh::Camera3D c = PresentationPages::camera(5, 0);
    const nnh::SinCos h = nnh::sin_cos(c.fov_y * 0.5f);
    const float t = h.sin / h.cos;
    return {x * depth * t * (400.0f / 240.0f), y * depth * t, -depth};
}

nnh::Probe probe_at(int page, nnh::Vec3 world) {
    const nnh::Vec2 p = nnh::gfx3d::to_screen(PresentationPages::camera(page, 0), world).pixel;
    return {static_cast<std::int16_t>(p.x), static_cast<std::int16_t>(p.y)};
}

// The grey page's quads: blue and orange, each at saturation 1, 0 and 0.5.
const nnh::Material3D kGreyBlue{.base_color = {40, 60, 255, 255}};
const nnh::Material3D kGreyOrange{.base_color = {235, 150, 40, 255}};
constexpr float kGreyX[3] = {-1.6f, 0, 1.6f};
constexpr float kGreyS[3] = {1, 0, 0.5f};
constexpr float kGreyRow[2] = {1.4f, 0.1f};

/// A lit +z quad's colour under the default lighting seen from a camera that isn't turned: base × (ambient + N·L).
nnh::Color lit_colour(nnh::Color base) {
    const float k = 77.0f / 255.0f + 0.57735027f; // N·L with L = (−1, 1, 1)/√3
    auto ch = [k](std::uint8_t c) { return static_cast<std::uint8_t>(static_cast<float>(c) * k + 0.5f); };
    return {ch(base.r), ch(base.g), ch(base.b), 255};
}

} // namespace

void PresentationPages::fog(int t, bool fog_on, float world) const {
    nnh::gfx3d::set_camera(Screen::Top, camera(5, t));
    nnh::gfx3d::set_lighting(Screen::Top, nnh::Lighting{});
    nnh::gfx3d::set_fog(Screen::Top, {.enabled = fog_on, .color = kFogColour, .start = 8, .end = 40});
    nnh::gfx3d::set_saturation(Screen::Top, world);
    nnh::gfx::set_clear_color(Screen::Top, kFogColour); // the fog matched to the clear colour
    nnh::gfx3d::draw(Screen::Top, world_->floor, nnh::Transform3D{.position = {0, -1.5f, -25}, .scale = {2, 1, 4.5f}});
    for (int i = 0; i < 16; ++i) { // pillars every 6 units on both sides, below the horizon
        const nnh::Vec3 at{i % 2 == 0 ? -3.5f : 3.5f, -0.75f, -6.0f * static_cast<float>(i / 2 + 1)};
        nnh::gfx3d::draw(Screen::Top, world_->cube, nnh::Transform3D{.position = at, .scale = {0.6f, 1.5f, 0.6f}});
    }
    static nnh::Material3D materials[kQuadCount];
    for (int i = 0; i < kQuadCount; ++i) {
        const FogQuad& q = kQuads[i];
        materials[i] = {.base_color = q.colour, .lit = false, .fog = i != kQuadCount - 1}; // the marker opts out
        const nnh::Vec3 lo = ndc_point(q.x - q.half_w, q.y - q.half_h, q.depth);
        const nnh::Vec3 hi = ndc_point(q.x + q.half_w, q.y + q.half_h, q.depth);
        const nnh::Transform3D place{.position = ndc_point(q.x, q.y, q.depth), .scale = {hi.x - lo.x, hi.y - lo.y, 1}};
        nnh::gfx3d::draw(Screen::Top, quad_, place, {.material = &materials[i]});
    }
}

void PresentationPages::grey(int t) const {
    nnh::gfx3d::set_saturation(Screen::Top, 0); // the world grey ...
    nnh::gfx3d::draw(Screen::Top, world_->floor, nnh::Transform3D{.position = {0, -2.2f, -2}});
    const float spin = static_cast<float>(t) * 0.02f;
    nnh::gfx3d::draw(Screen::Top, world_->ship, // ... the ship in colour
                     nnh::Transform3D{.position = {0, -1.4f, 1}, .rotation = nnh::quat_axis_angle({0, 1, 0}, spin),
                                      .scale = {0.7f, 0.7f, 0.7f}},
                     {.saturation = 1});
    for (int row = 0; row < 2; ++row)
        for (int i = 0; i < 3; ++i)
            nnh::gfx3d::draw(Screen::Top, quad_,
                             nnh::Transform3D{.position = {kGreyX[i], kGreyRow[row], 0}, .scale = {1.2f, 1.1f, 1}},
                             {.material = row == 0 ? &kGreyBlue : &kGreyOrange, .saturation = kGreyS[i]});
}

int fog_probes(PresentationProbe* out) {
    // The fog unit's model for each probe's colour and depth (see the top of this file).
    const nnh::Color want[] = {{229, 50, 50, 255},   {114, 200, 139, 255}, {190, 200, 220, 255}, {229, 230, 233, 255},
                               {199, 149, 213, 255}, {229, 230, 233, 255}, kMarker};
    const nnh::Vec3 at[] = {ndc_point(-0.6f, 0.6f, 4),   ndc_point(0, 0.6f, 24),       ndc_point(0.6f, 0.6f, 46),
                            ndc_point(-0.45f, 0.22f, 12), ndc_point(-0.28f, 0.22f, 30), ndc_point(0.45f, 0.22f, 12),
                            ndc_point(0, 0.02f, 45)};
    for (int i = 0; i < 7; ++i) out[i] = {probe_at(5, at[i]), want[i], 3};
    return 7;
}

int grey_probes(PresentationProbe* out) {
    for (int row = 0; row < 2; ++row) {
        const nnh::Color lit = lit_colour(row == 0 ? kGreyBlue.base_color : kGreyOrange.base_color);
        for (int i = 0; i < 3; ++i) {
            PresentationProbe& p = out[row * 3 + i];
            p = {probe_at(6, {kGreyX[i], kGreyRow[row], 0}), lit, 6};
            if (i > 0) p.tolerance = 3, p.relative = row * 3, p.saturation = i == 1 ? 0 : 128;
        }
    }
    return 6;
}

nnh::Color reference_saturation(nnh::Color c, int s) {
    const int grey = (77 * c.r + 150 * c.g + 29 * c.b + 128) / 256;
    auto mix = [grey, s](int v) { return static_cast<std::uint8_t>((grey * (255 - s) + v * s + 127) / 255); };
    return {mix(c.r), mix(c.g), mix(c.b), c.a};
}
