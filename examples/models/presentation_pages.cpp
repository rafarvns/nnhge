// The presentation pages (presentation_scene.hpp, spec 040 part A; part B's fog and grey pages are in
// presentation_fog_grey.cpp). Every probed surface is unlit with a plain colour, so its pixel follows from the formulas
// (presentation_probes.cpp); textured and animated pieces sit beside them.

#include <cstring>
#include <nnh/transform.hpp>
#include <utility>

#include "presentation_scene.hpp"

namespace {

using nnh::Screen;

constexpr const char* kNames[PresentationPages::kPages] = {"billboards", "additive", "overlay", "nearfade",
                                                           "sky",        "fog",      "grey"};
constexpr nnh::Color kClear{20, 24, 40, 255}; // the top screen's clear colour (main.cpp)

nnh::Material3D unlit(nnh::Color c, nnh::AlphaMode mode = nnh::AlphaMode::Opaque) {
    return {.base_color = c, .alpha = mode, .lit = false};
}

float frames(int t, float rate) { return static_cast<float>(t) * rate; }

} // namespace

const char* PresentationPages::name(int page) { return page >= 0 && page < kPages ? kNames[page] : "?"; }

int PresentationPages::find(const char* name) {
    for (int i = 0; name != nullptr && i < kPages; ++i)
        if (std::strcmp(name, kNames[i]) == 0) return i;
    return -1;
}

bool PresentationPages::load(const World& world) {
    world_ = &world;
    auto floor = nnh::make_plane(40, 40, 32);
    auto wall = nnh::make_quad({.size = {8, 5}});
    auto sky = nnh::make_sphere(1, 12, 24, {.cull_back = false});
    auto ball = nnh::make_sphere(1.5f, 16, 32);
    auto quad = nnh::make_quad({.size = {1, 1}});
    if (!floor || !wall || !sky || !ball || !quad || !nnh::gfx3d::reserve_billboards(128)) return false;
    floor_ = std::move(floor.value()), wall_ = std::move(wall.value());
    sky_ = std::move(sky.value()), ball_ = std::move(ball.value()), quad_ = std::move(quad.value());
    return true;
}

void PresentationPages::release() {
    floor_.reset(), wall_.reset(), sky_.reset(), ball_.reset(), quad_.reset();
    static_cast<void>(nnh::gfx3d::reserve_billboards(0));
}

nnh::Camera3D PresentationPages::camera(int page, int t) {
    nnh::Camera3D c;
    switch (page) {
    case 0: { // orbiting the billboards
        const nnh::SinCos a = nnh::sin_cos(frames(t, 0.01f));
        c.position = {a.sin * 7, 2, a.cos * 7};
        nnh::gfx3d::point_at(c, {0, 0, 0});
        break;
    }
    case 1:
    case 2: c.position = {nnh::sin_cos(frames(t, 0.02f)).sin * 0.5f, 0, 6}; break;
    case 3: c.position = {0, 0.3f, -static_cast<float>(t % 25) * 0.05f}; break; // the floor repeats every 1.25
    case 5: // fog: the console spike's planes (spec 040 T8.4)
        c.position = {0, 0, 0};
        c.near_plane = 0.5f;
        c.far_plane = 50;
        break;
    case 6: break; // grey: the default camera
    default:
        c.position = {5, 2, 30};
        c.far_plane = 40;
        c.rotation = nnh::quat_axis_angle({0, 1, 0}, nnh::sin_cos(frames(t, 0.01f)).sin * 0.3f);
        break;
    }
    return c;
}

void PresentationPages::draw(int page, int t) const {
    if (page == 5) return fog(t);
    nnh::gfx3d::set_camera(Screen::Top, camera(page, t));
    nnh::gfx3d::set_lighting(Screen::Top, nnh::Lighting{});
    nnh::gfx3d::set_fog(Screen::Top, {}); // part B's pages set their own; the others have none
    nnh::gfx3d::set_saturation(Screen::Top, 1);
    nnh::gfx::set_clear_color(Screen::Top, kClear);
    switch (page) {
    case 0: return billboards(t);
    case 1: return additive(t);
    case 2: return overlay(t);
    case 3: return nearfade(t);
    case 6: return grey(t);
    default: return sky(t);
    }
}

void PresentationPages::billboards(int t) const {
    nnh::gfx3d::draw(Screen::Top, world_->floor, nnh::Transform3D{.position = {0, -1, 0}});
    const nnh::TextureId checker = nnh::texture_id(world_->checker), fence = nnh::texture_id(world_->fence_art);
    for (int i = 0; i < 8; ++i) // one texture: one submission
        nnh::gfx3d::draw_billboard(Screen::Top, {.position = {static_cast<float>(i) - 3.5f, 1.8f, -2},
                                                 .size = {0.7f, 0.7f}, .texture = checker,
                                                 .rotation = frames(t, 0.03f) + static_cast<float>(i)});
    for (int i = 0; i < 5; ++i) // trees: turn about +y only
        nnh::gfx3d::draw_billboard(Screen::Top, {.position = {static_cast<float>(i) * 1.6f - 3.2f, -1, -4},
                                                 .size = {1.2f, 2}, .texture = fence, .pivot = {0.5f, 1},
                                                 .facing = nnh::Facing3D::Axis});
    static const nnh::Material3D red = unlit({255, 0, 0, 255}), green = unlit({0, 255, 0, 255}),
                                 blue = unlit({0, 0, 255, 255});
    nnh::gfx3d::draw_billboard(Screen::Top, {.position = {-2, 0, 0}, .material = &red});
    nnh::gfx3d::draw_billboard(Screen::Top, {.position = {0, 0, 0}, .size = {0.8f, 1.6f}, .material = &green,
                                             .facing = nnh::Facing3D::Axis});
    for (int i = 0; i < 4; ++i) // markers: 16 pixels at any distance
        nnh::gfx3d::draw_billboard(Screen::Top, {.position = {2, 0.5f * static_cast<float>(i), -10.0f * static_cast<float>(i)},
                                                 .size = {16, 16}, .size_in_pixels = true, .material = &blue});
}

void PresentationPages::additive(int t) const {
    static const nnh::Material3D wall = unlit({40, 40, 170, 255});
    static const nnh::Material3D red = unlit({200, 0, 0, 255}, nnh::AlphaMode::Add);
    static const nnh::Material3D half = unlit({200, 0, 0, 128}, nnh::AlphaMode::Blend);
    static const nnh::Material3D cyan = unlit({0, 120, 120, 255}, nnh::AlphaMode::Add);
    static const nnh::Material3D glow = unlit({255, 140, 30, 160}, nnh::AlphaMode::Add);
    nnh::gfx3d::draw(Screen::Top, wall_, nnh::Transform3D{.position = {0, 0, -1}}, {.material = &wall});
    nnh::gfx3d::draw(Screen::Top, world_->sphere, nnh::Transform3D{.position = {-2, 0, 0}}, {.material = &cyan});
    nnh::gfx3d::draw_billboard(Screen::Top, {.position = {0, 0, 0}, .size = {1.2f, 1.2f}, .material = &red});
    nnh::gfx3d::draw_billboard(Screen::Top, {.position = {2, 0, 0}, .size = {1.2f, 1.2f}, .material = &half});
    for (int i = 0; i < 12; ++i) { // a ring of glows above them
        const nnh::SinCos a = nnh::sin_cos(frames(t, 0.02f) + static_cast<float>(i) * (nnh::kFullTurn / 12));
        nnh::gfx3d::draw_billboard(Screen::Top, {.position = {a.cos * 1.6f, 1.7f + a.sin * 0.3f, 0.2f},
                                                 .size = {0.5f, 0.5f}, .material = &glow});
    }
}

void PresentationPages::overlay(int t) const {
    static const nnh::Material3D white = unlit({230, 230, 230, 255}), green = unlit({0, 255, 0, 255});
    static const nnh::Material3D red = unlit({255, 0, 0, 255}), yellow = unlit({255, 255, 0, 255});
    nnh::gfx3d::draw(Screen::Top, ball_, nnh::Transform3D{}, {.material = &white});
    nnh::gfx3d::draw(Screen::Top, world_->cube, nnh::Transform3D{.scale = {0.3f, 0.3f, 0.3f}}, {.material = &green});
    const float spin = frames(t, 0.02f);
    nnh::gfx3d::draw(Screen::Top, world_->cube,
                     nnh::Transform3D{.position = {1, 0.9f, 0}, .rotation = nnh::quat_axis_angle({0, 1, 0}, spin),
                                      .scale = {0.3f, 0.3f, 0.3f}},
                     {.material = &yellow, .group = nnh::DrawGroup3D::Overlay});
    nnh::gfx3d::draw_billboard(Screen::Top, {.position = {0, 0, 0}, .size = {12, 12}, .size_in_pixels = true,
                                             .material = &red, .rotation = spin},
                               {.group = nnh::DrawGroup3D::Overlay});
}

void PresentationPages::nearfade(int) const {
    static const nnh::Material3D white = unlit({255, 255, 255, 255});
    nnh::gfx3d::draw(Screen::Top, floor_, nnh::Transform3D{.position = {0, 0, -20}}, {.material = &white, .near_fade = 3});
    for (int i = 0; i < 12; ++i) { // streaks fading out between 6 and 12 units
        const float z = -4.0f - 4.0f * static_cast<float>(i / 2), x = i % 2 == 0 ? -1.0f : 1.5f;
        nnh::gfx3d::draw(Screen::Top, world_->cube,
                         nnh::Transform3D{.position = {x, 1.5f, z}, .scale = {0.15f, 0.15f, 1.2f}},
                         {.material = &white, .fade_start = 6, .fade_end = 12});
    }
}

void PresentationPages::sky(int) const {
    static nnh::Material3D sky = unlit({30, 60, 170, 255});
    sky.cull_back = false;
    static const nnh::Material3D red = unlit({255, 0, 0, 255}), sun = unlit({255, 220, 80, 255});
    nnh::gfx3d::draw(Screen::Top, sky_, nnh::Transform3D{}, {.material = &sky, .group = nnh::DrawGroup3D::Background});
    nnh::gfx3d::draw_billboard(Screen::Top, {.position = {0.35f, 0.25f, -1}, .size = {0.12f, 0.12f}, .material = &sun},
                               {.group = nnh::DrawGroup3D::Background});
    nnh::gfx3d::draw(Screen::Top, world_->cube, nnh::Transform3D{.position = {5, 2, -5}, .scale = {4, 4, 4}},
                     {.material = &red});
    nnh::gfx3d::draw(Screen::Top, world_->cube, nnh::Transform3D{.position = {12, 1, -2}, .scale = {3, 3, 3}},
                     {.material = &red});
}
