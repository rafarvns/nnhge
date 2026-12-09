// The check's probe scenes (probe_scenes.hpp). Expected colours are FR-10 worked out by hand for each fixed picture.

#include "probe_scenes.hpp"

#include <cstdint>
#include <nnh/gfx.hpp>
#include <nnh/transform.hpp>
#include <utility>

namespace {

using nnh::Screen;

nnh::Transform3D upright(nnh::Vec3 at, nnh::Vec3 scale = {1, 1, 1}) { // a plane facing +y turned to face +z
    return {.position = at, .rotation = nnh::quat_axis_angle({1, 0, 0}, nnh::kQuarterTurn), .scale = scale};
}

nnh::Material3D unlit(nnh::Color c, nnh::AlphaMode alpha = nnh::AlphaMode::Opaque) {
    return {.base_color = c, .alpha = alpha, .lit = false, .cull_back = false};
}

constexpr nnh::Color kSky{0, 0, 255, 255}, kText{255, 255, 0, 255};
constexpr int kTextScale = 4;                          // 8 × 8 cells of 4 × 4 px: probes 2 px inside a column
constexpr nnh::Vec2 kTextAt[2] = {{20, 100}, {200, 150}}; // top (left of the cube), bottom (below the check's text)

// A 1 × 1 quad facing +z with one vertex colour, with or without texture coordinates (FB-053's layouts 3 and 2).
nnh::Result<nnh::Mesh> coloured_quad(nnh::Color c, bool with_uv) {
    static const nnh::Vec3 at[4] = {{-0.5f, -0.5f, 0}, {0.5f, -0.5f, 0}, {0.5f, 0.5f, 0}, {-0.5f, 0.5f, 0}};
    static const nnh::Vec2 uv[4] = {{0, 1}, {1, 1}, {1, 0}, {0, 0}};
    static const std::uint16_t index[6] = {0, 1, 2, 0, 2, 3};
    const nnh::Color colours[4] = {c, c, c, c};
    return nnh::create_mesh({.positions = at, .vertex_count = 4, .uvs = with_uv ? uv : nullptr, .colors = colours,
                             .indices = index, .index_count = 6});
}

template <typename T>
bool take(nnh::Result<T>&& r, T& out) {
    if (!r) return false;
    out = std::move(r.value());
    return true;
}

} // namespace

bool ProbeScenes::load(const World& world) {
    world_ = &world;
    const nnh::Material3D tex{.texture = nnh::texture_id(world.checker), .lit = false};
    const nnh::Material3D grey{.base_color = {200, 200, 200, 255}};
    return take(nnh::make_plane(2, 2, 1, tex), quad_tex_) && take(nnh::make_plane(1, 1, 1), quad_) &&
           take(nnh::make_sphere(1, 24, 48, grey), sphere_) && take(nnh::make_cube(2), cube_) &&
           take(coloured_quad({255, 0, 255, 255}, true), colour_uv_) &&
           take(coloured_quad({0, 255, 0, 255}, false), colour_only_);
}

const char* ProbeScenes::name(int i) {
    static const char* const names[kScenes] = {"flat", "textured", "lit", "cutout", "blend", "2d", "layouts",
                                               "2d-after-opaque", "2d-after-opaque-bottom"};
    return i >= 0 && i < kScenes ? names[i] : "?";
}

nnh::Screen ProbeScenes::screen(int i) { return i == kBottomScene ? Screen::Bottom : Screen::Top; }

// The cube is the frame's only 3D draw, so the pass ends on an opaque material; the "H"s are 2D drawn after it (the
// top's above the world layer, the bottom's after the top screen's pass).
void ProbeScenes::draw_2d_after_opaque() const {
    const nnh::Material3D red = unlit({255, 0, 0, 255});
    nnh::gfx::fill_rect(Screen::Top, {0, 0, 400, 240}, kSky, {.layer = 0, .ignore_camera = true});
    nnh::gfx3d::draw(Screen::Top, cube_, nnh::Transform3D{}, {.material = &red});
    const nnh::TextOptions text{.color = kText, .scale = kTextScale, .layer = 9, .ignore_camera = true};
    nnh::gfx::draw_text(Screen::Top, kTextAt[0], "H", text);
    nnh::gfx::fill_rect(Screen::Bottom, {0, 0, 320, 240}, kSky, {.layer = 0, .ignore_camera = true});
    nnh::gfx::draw_text(Screen::Bottom, kTextAt[1], "H", text);
}

// FB-053: the first draw fixes the colour (layout 1), the second reads it from its vertices (3), the third is layout 1
// again and must get white once more; the fourth reads colours but not uv (2); then a half-height layout-3 quad and,
// right after it, the green quad drawn with vertex_colors = false (layout 0: both values fixed) in cyan. Opaque draws
// keep their call order. Last, a strip of the uv + colour quad with vertex_colors = false (layout 1, padded). The fixed
// uv (layouts 0 and 2) has no probe of its own: those draws are untextured, so a wrong uv would not show.
void ProbeScenes::draw_layouts() const {
    const nnh::Material3D yellow = unlit({255, 255, 0, 255}), white = unlit({255, 255, 255, 255});
    nnh::Material3D cyan = unlit({0, 255, 255, 255});
    cyan.vertex_colors = false;
    const nnh::Vec3 half{1, 0.5f, 1};
    nnh::gfx3d::draw(Screen::Top, quad_, upright({-1.5f, 0.6f, 0}), {.material = &yellow});  // layout 1
    nnh::gfx3d::draw(Screen::Top, colour_uv_, {.position = {-1.5f, -0.6f, 0}}, {.material = &white}); // 3
    nnh::gfx3d::draw(Screen::Top, quad_tex_, upright({}));                                     // 1 again
    nnh::gfx3d::draw(Screen::Top, colour_only_, {.position = {1.5f, 0, 0}}, {.material = &white}); // 2
    const nnh::Transform3D top_right{.position = {1.5f, 0.9f, 0}, .scale = half};
    const nnh::Transform3D bottom_right{.position = {1.5f, -0.9f, 0}, .scale = half};
    nnh::gfx3d::draw(Screen::Top, colour_uv_, top_right, {.material = &white});   // 3 again
    nnh::gfx3d::draw(Screen::Top, colour_only_, bottom_right, {.material = &cyan}); // 0
    // Layout 1 again, from the mesh with colours: 20-byte vertices read as 16 (vertex_buffer_layout()'s padding).
    nnh::Material3D yellow_fixed = yellow;
    yellow_fixed.vertex_colors = false;
    const nnh::Transform3D strip{.position = {0, -1.1f, 0}, .scale = {1.6f, 0.15f, 1}};
    nnh::gfx3d::draw(Screen::Top, colour_uv_, strip, {.material = &yellow_fixed}); // 1 (padded)
}

void ProbeScenes::draw(int i) const {
    nnh::Camera3D cam;
    cam.projection = nnh::Projection::Orthographic;
    cam.ortho_height = 2.4f; // 100 px per world unit
    cam.far_plane = 20;
    nnh::gfx3d::set_camera(Screen::Top, cam);
    nnh::Lighting l;
    l.ambient = {0, 0, 0, 255};
    l.lights[0] = {.kind = nnh::LightKind::Directional, .vector = {1, 0, 0}};
    nnh::gfx3d::set_lighting(Screen::Top, l);
    nnh::gfx3d::set_world_layer(Screen::Top, 8);
    const nnh::Material3D red = unlit({255, 0, 0, 255}), green = unlit({0, 255, 0, 255});
    switch (i) {
    case 0: {
        const nnh::Material3D m = unlit({200, 100, 50, 255});
        nnh::gfx3d::draw(Screen::Top, cube_, nnh::Transform3D{}, {.material = &m});
        break;
    }
    case 1: nnh::gfx3d::draw(Screen::Top, quad_tex_, upright({})); break;
    case 2: nnh::gfx3d::draw(Screen::Top, sphere_, nnh::Transform3D{}); break;
    case 3: {
        const nnh::Material3D fence{.texture = nnh::texture_id(world_->fence_art), .alpha = nnh::AlphaMode::Cutout,
                                    .lit = false, .cull_back = false};
        nnh::gfx3d::draw(Screen::Top, quad_, upright({0, 0, -0.5f}, {4, 1, 2.4f}), {.material = &red});
        nnh::gfx3d::draw(Screen::Top, world_->fence, upright({}), {.material = &fence});
        break;
    }
    case 4: {
        const nnh::Material3D glass = unlit({255, 255, 255, 128}, nnh::AlphaMode::Blend);
        const nnh::Material3D behind = unlit({255, 0, 0, 128}, nnh::AlphaMode::Blend);
        nnh::gfx3d::draw(Screen::Top, quad_, upright({0, 0, 0}, {4, 1, 2.4f}), {.material = &green});
        nnh::gfx3d::draw(Screen::Top, quad_, upright({-1, 0, 0.5f}, {2, 1, 2.4f}), {.material = &glass});
        nnh::gfx3d::draw(Screen::Top, quad_, upright({1, 0, -0.5f}, {2, 1, 2.4f}), {.material = &behind});
        break;
    }
    case 5:
        nnh::gfx::fill_rect(Screen::Top, {0, 0, 400, 240}, kSky, {.layer = 0, .ignore_camera = true});
        nnh::gfx3d::draw(Screen::Top, cube_, nnh::Transform3D{}, {.material = &red});
        nnh::gfx::fill_rect(Screen::Top, {190, 110, 20, 20}, {255, 255, 255, 255}, {.layer = 9, .ignore_camera = true});
        break;
    case kLayoutsScene: draw_layouts(); break;
    default: draw_2d_after_opaque(); break;
    }
}

int ProbeScenes::expect(int i, ProbeExpect* out) const {
    switch (i) {
    case 0:
        out[0] = {{200, 120}, {200, 100, 50, 255}};
        out[1] = {{50, 120}, {20, 24, 40, 255}}; // the clear colour
        return 2;
    case 1: // u = (x − 100)/200, v = (y − 20)/200; 8 checker squares across
        out[0] = {{130, 50}, {230, 230, 230, 255}};
        out[1] = {{155, 50}, {70, 90, 70, 255}};
        return 2;
    case 2: // N·L = x on the unit sphere (light from +x, no ambient): 200 × x
        out[0] = {{250, 120}, {101, 101, 101, 255}, 10};
        out[1] = {{290, 120}, {181, 181, 181, 255}, 10};
        out[2] = {{150, 120}, {0, 0, 0, 255}, 10};
        return 3;
    case 3: // the fence: 64 × 32 texels over 400 × 100 px, posts at x % 16 < 3, rails at y % 16 in 4..6
        out[0] = {{50, 101}, {255, 0, 0, 255}};   // a hole: the red quad behind
        out[1] = {{7, 101}, {150, 100, 50, 255}}; // a post
        return 2;
    case 4: // white at 128 over green: (255·128 + c·127 + 127) / 255
        out[0] = {{100, 120}, {128, 255, 128, 255}, 3};
        out[1] = {{300, 120}, {0, 255, 0, 255}, 3}; // the red pane behind the green fails the depth test
        return 2;
    case 5:
        out[0] = {{200, 120}, {255, 255, 255, 255}}; // HUD (layer 9) over the world
        out[1] = {{50, 120}, kSky};                  // sky (layer 0) behind it
        out[2] = {{150, 120}, {255, 0, 0, 255}};     // the cube
        return 3;
    case kLayoutsScene:
        out[0] = {{50, 60}, {255, 255, 0, 255}};    // layout 1: the fixed white × yellow
        out[1] = {{50, 180}, {255, 0, 255, 255}};   // layout 3: its magenta vertices
        out[2] = {{130, 50}, {230, 230, 230, 255}}; // layout 1 after 3: "textured"'s checker
        out[3] = {{155, 50}, {70, 90, 70, 255}};
        out[4] = {{350, 120}, {0, 255, 0, 255}};    // layout 2: its green vertices
        out[5] = {{350, 210}, {0, 255, 255, 255}};  // layout 0 after 3: the fixed white × cyan
        out[6] = {{200, 230}, {255, 255, 0, 255}};  // layout 1 of the uv + colour mesh: yellow, not its magenta
        return 7;
    default: { // "H": columns 1 and 5 lit in rows 1..6; column 0 empty in every row
        const nnh::Vec2 at = kTextAt[i == kBottomScene ? 1 : 0];
        const auto px = [&](int column, int row) {
            return nnh::Probe{static_cast<std::int16_t>(at.x + column * kTextScale + 2),
                              static_cast<std::int16_t>(at.y + row * kTextScale + 2)};
        };
        out[0] = {px(0, 2), kSky};  // the empty column: blended away (a solid cell in the text colour if not)
        out[1] = {px(1, 2), kText}; // the stroke beside it: the text is drawn
        out[2] = {i == kBottomScene ? nnh::Probe{300, 200} : nnh::Probe{60, 60}, kSky};
        return 3;
    }
    }
}
