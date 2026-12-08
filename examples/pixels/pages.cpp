// The pixels example's pages (pixels.hpp): the showcase (a twinkle changed every frame, a minimap on a timer), the check
// (an update made after the frame's draws shows in that frame, in 2D and on a 3D material; a self-check sum) and the bench
// (the cost of an 8 × 8 update every frame and of a 64 × 64 one).

#include <nnh/app.hpp>
#include <nnh/build.hpp>
#include <nnh/checksum.hpp>
#include <nnh/gfx.hpp>
#include <nnh/gfx3d.hpp>
#include <nnh/math3d.hpp>
#include <nnh/texture_pixels.hpp>
#include <nnh/time.hpp>

#include "pixels.hpp"

namespace {

constexpr int kCheckFrames = 120; // 60 with the late update, 60 with the textures made at load
constexpr int kBenchFrames = 600;
constexpr nnh::Rect kAll{0, 0, 8, 8};

nnh::Texture made(int w, int h, const void* px) {
    auto t = nnh::create_texture(w, h, px);
    if (!t) NNH_LOG_ERROR(demo, "create_texture: %s", t.error().message);
    return t ? static_cast<nnh::Texture&&>(t.value()) : nnh::Texture{};
}

nnh::Mesh cube_of(const nnh::Texture& t) {
    auto m = nnh::make_cube(1.6f, {.texture = nnh::texture_id(t), .lit = false});
    if (!m) NNH_LOG_ERROR(demo, "make_cube: %s", m.error().message);
    return m ? static_cast<nnh::Mesh&&>(m.value()) : nnh::Mesh{};
}

void draw_cube(const nnh::Mesh& cube) {
    const nnh::Quat turn = nnh::quat_axis_angle({0.6f, 0.8f, 0}, 0.7f);
    nnh::gfx3d::draw(nnh::Screen::Top, cube, nnh::Transform3D{.position = {1.6f, 0, 0}, .rotation = turn});
}

double since_ms(nnh::Duration start) { return static_cast<double>((nnh::time::now() - start).ns) / 1e6; }

} // namespace

bool pixels_load(Pixels& p) {
    twinkle_pixels(0, p.twinkle_px);
    minimap_pixels(0, p.map_px);
    check_pattern(0, p.pattern[0]);
    check_pattern(1, p.pattern[1]);
    p.twinkle = made(8, 8, p.twinkle_px);
    p.minimap = made(kMap, kMap, p.map_px);
    p.late = made(8, 8, nullptr);
    for (int i = 0; i < 2; ++i) p.reference[i] = made(8, 8, p.pattern[i]);
    p.late_cube = cube_of(p.late);
    for (int i = 0; i < 2; ++i) p.reference_cube[i] = cube_of(p.reference[i]);
    std::uint32_t patch[kPatch * kPatch];
    patch_base(patch);
    p.patch = made(kPatch, kPatch, patch);
    patch_after(patch);
    p.patch_reference = made(kPatch, kPatch, patch);
    patch_rect(p.patch_rows);
    return p.twinkle.valid() && p.minimap.valid() && p.late.valid() && p.reference[1].valid() && p.late_cube.valid() &&
           p.patch_reference.valid();
}

void showcase_frame(Pixels& p) {
    const auto frame = static_cast<std::uint32_t>(nnh::frame_count());
    twinkle_pixels(frame, p.twinkle_px);
    nnh::update_texture(p.twinkle, kAll, p.twinkle_px); // every frame: 64 pixels
    if (frame % 15 == 0) { // on a timer: 4 096 pixels
        minimap_pixels(frame, p.map_px);
        nnh::update_texture(p.minimap, {0, 0, kMap, kMap}, p.map_px);
    }
    for (int i = 0; i < 64; ++i) { // each star its own texel of the twinkle
        const float x = static_cast<float>(12 + (i * 97 + 13) % 376), y = static_cast<float>(8 + (i * 61 + 7) % 132);
        nnh::gfx::draw(nnh::Screen::Top, p.twinkle, {x, y},
                       {.region = {i % 8, i / 8, 1, 1}, .scale = {3, 3}});
    }
    nnh::gfx::draw(nnh::Screen::Top, p.twinkle, {168, 150}, {.scale = {8, 8}});
    nnh::gfx::draw_text(nnh::Screen::Top, {200, 228}, "8 x 8 texture, changed every frame", {.align = nnh::TextAlign::Center});
    nnh::gfx::draw(nnh::Screen::Bottom, p.minimap, {96, 40}, {.scale = {2, 2}});
    nnh::gfx::draw_text(nnh::Screen::Bottom, {160, 178}, "64 x 64 minimap, every 15 frames", {.align = nnh::TextAlign::Center});
    nnh::gfx::draw_text(nnh::Screen::Bottom, {160, 214}, "Y check  X bench  START exit",
                        {.color = nnh::colors::gray, .align = nnh::TextAlign::Center});
}

bool check_frame(Pixels& p) {
    const int k = p.page_frame++;
    const int parity = static_cast<int>(nnh::frame_count() & 1u);
    if (k == 0) NNH_LOG_INFO(demo, "pixels: check started");
    nnh::gfx::draw_text(nnh::Screen::Bottom, {160, 100}, "check: an update after the draws", {.align = nnh::TextAlign::Center});
    if (k < kCheckFrames / 2) { // recorded first, changed after: the frame must show this frame's pattern
        nnh::gfx::draw(nnh::Screen::Top, p.late, {60, 80}, {.scale = {10, 10}});
        draw_cube(p.late_cube);
        nnh::update_texture(p.late, kAll, p.pattern[parity]);
        // a rectangle off the tiles, rows of a wider buffer (pitch), over three rows of tiles
        nnh::gfx::draw(nnh::Screen::Bottom, p.patch, {200, 130}, {.scale = {3, 3}});
        nnh::update_texture(p.patch, {kPatchX, kPatchY, kPatchW, kPatchH}, p.patch_rows, kPatchPitch * 4);
    } else { // the same picture from textures that never change
        nnh::gfx::draw(nnh::Screen::Top, p.reference[parity], {60, 80}, {.scale = {10, 10}});
        draw_cube(p.reference_cube[parity]);
        nnh::gfx::draw(nnh::Screen::Bottom, p.patch_reference, {200, 130}, {.scale = {3, 3}});
    }
    if (k + 1 < kCheckFrames) return true;
    nnh::Checksum sum; // the computed pictures (the same on every system); the pixels shown are judged by the script
    for (int i = 0; i < 64; ++i) sum.add(p.pattern[0][i]).add(p.pattern[1][i]);
    for (std::uint32_t f = 0; f < 60; ++f) {
        std::uint32_t t[64];
        twinkle_pixels(f, t);
        for (const std::uint32_t v : t) sum.add(v);
    }
    std::uint32_t map[kMap * kMap];
    for (std::uint32_t f = 0; f < 90; f += 15) {
        minimap_pixels(f, map);
        for (const std::uint32_t v : map) sum.add(v);
    }
    const nnh::TexturePixelStats s = nnh::texture_pixel_stats();
    NNH_LOG_INFO(demo, "pixels: PASS %s (%u updates, %llu pixels, %u GPU waits so far)", nnh::hex8(sum.value()).text,
                 s.updates, static_cast<unsigned long long>(s.pixels), s.gpu_waits);
    return false;
}

bool bench_frame(Pixels& p) {
    const int k = p.page_frame++;
    if (k == 0) {
        p.sum_small = p.sum_map = p.worst_small = p.worst_map = 0;
        p.late_frames = 0;
        NNH_LOG_INFO(demo, "pixels bench: start (%d frames: an 8 x 8 update and a 64 x 64 one each frame)", kBenchFrames);
    }
    if (k > 0 && nnh::time::delta().ns > 17'500'000) ++p.late_frames;
    twinkle_pixels(static_cast<std::uint32_t>(k), p.twinkle_px);
    minimap_pixels(static_cast<std::uint32_t>(k), p.map_px);
    nnh::Duration start = nnh::time::now();
    nnh::update_texture(p.twinkle, kAll, p.twinkle_px);
    const double small = since_ms(start);
    start = nnh::time::now();
    nnh::update_texture(p.minimap, {0, 0, kMap, kMap}, p.map_px);
    const double map = since_ms(start);
    p.sum_small += small, p.sum_map += map;
    p.worst_small = small > p.worst_small ? small : p.worst_small;
    p.worst_map = map > p.worst_map ? map : p.worst_map;
    nnh::gfx::draw(nnh::Screen::Top, p.twinkle, {136, 56}, {.scale = {16, 16}});
    nnh::gfx::draw(nnh::Screen::Bottom, p.minimap, {96, 56}, {.scale = {2, 2}});
    if (k + 1 < kBenchFrames) return true;
    const double n = kBenchFrames;
    NNH_LOG_INFO(demo, "pixels bench: 8x8 %.4f ms (worst %.4f), 64x64 %.4f ms (worst %.4f), %.1f ns a pixel",
                 p.sum_small / n, p.worst_small, p.sum_map / n, p.worst_map, p.sum_map / n * 1e6 / (kMap * kMap));
    if (nnh::build::flavor() != nnh::build::Flavor::Development) {
        NNH_LOG_INFO(demo, "pixels bench: not judged (%s build; %d late frames)", nnh::build::flavor_name(), p.late_frames);
    } else if (p.late_frames == 0) {
        NNH_LOG_INFO(demo, "pixels bench: 60 Hz");
    } else {
        NNH_LOG_ERROR(demo, "pixels bench: FAIL (%d late frames)", p.late_frames);
    }
    return false;
}
