// PC platform only (spec 039 FR-14, D69): texture_update on an RGBA texture and on a coverage texture shows in the next
// draw (read back from the top screen's render target), and texture_read_alpha returns the coverage written, exactly.
// Linked into nnh_conformance_pc (headless).

#include <SDL3/SDL.h>

#include "context_pc.hpp"
#include "nnh/platform/app.hpp"
#include "nnh/platform/video.hpp"
#include "test.hpp"

namespace platform = nnh::platform;

namespace {

platform::DrawItem2D sprite_of(platform::TextureHandle texture, float x, nnh::Color tint) {
    platform::DrawItem2D item;
    item.texture = texture;
    item.region = {0, 0, 8, 8};
    item.x = x;
    item.y = 8;
    item.w = 8;
    item.h = 8;
    item.color = tint;
    return item;
}

/// The top screen's pixel (x, y) after drawing `items`.
void pixel_after(const platform::DrawItem2D* items, int count, int x, int y, Uint8 rgba[4]) {
    platform::begin_frame(nnh::colors::black, nnh::colors::black);
    platform::draw_2d(nnh::Screen::Top, items, count);
    platform::pc::draw_on(nnh::Screen::Top);
    const SDL_Rect area{0, 0, 64, 32};
    SDL_Surface* raw = SDL_RenderReadPixels(platform::pc::context().renderer, &area);
    SDL_Surface* shot = raw != nullptr ? SDL_ConvertSurface(raw, SDL_PIXELFORMAT_RGBA32) : nullptr;
    SDL_DestroySurface(raw);
    rgba[0] = rgba[1] = rgba[2] = rgba[3] = 0;
    if (shot != nullptr) SDL_ReadSurfacePixel(shot, x, y, &rgba[0], &rgba[1], &rgba[2], &rgba[3]);
    SDL_DestroySurface(shot);
    platform::end_frame();
}

} // namespace

NNH_TEST(pc_texture_update_shows_in_the_next_draw) {
    nnh::AppConfig config;
    config.title = "conformance";
    config.pc_window_scale = 1;
    CHECK(platform::init(config));
    static unsigned char red[8 * 8 * 4], coverage[8 * 8];
    for (int i = 0; i < 64; ++i) red[i * 4] = 255, red[i * 4 + 3] = 255;
    platform::TextureInfo rgba, alpha;
    CHECK(platform::texture_create_rgba(red, 8, 8, rgba));
    CHECK(platform::texture_create_alpha(coverage, 8, 8, alpha));
    CHECK(platform::poll_events());
    const platform::DrawItem2D items[2] = {sprite_of(rgba.handle, 8, nnh::colors::white),
                                           sprite_of(alpha.handle, 32, nnh::colors::yellow)};
    Uint8 p[4];
    pixel_after(items, 2, 8 + 5, 8 + 6, p);
    CHECK(p[0] == 255 && p[1] == 0 && p[2] == 0);
    pixel_after(items, 2, 32 + 5, 8 + 6, p);
    CHECK(p[0] == 0 && p[1] == 0 && p[2] == 0); // coverage 0: the clear colour
    static unsigned char green[2 * 2 * 4] = {0, 255, 0, 255, 0, 255, 0, 255, 0, 255, 0, 255, 0, 255, 0, 255};
    platform::texture_update(rgba.handle, 4, 5, 2, 2, green, 8);
    const unsigned char full[3] = {255, 255, 255};
    platform::texture_update(alpha.handle, 4, 6, 3, 1, full, 3);
    pixel_after(items, 2, 8 + 5, 8 + 6, p);
    CHECK(p[0] == 0 && p[1] == 255 && p[2] == 0);
    pixel_after(items, 2, 8 + 6, 8 + 6, p);
    CHECK(p[0] == 255 && p[1] == 0); // outside the rectangle: unchanged
    pixel_after(items, 2, 32 + 5, 8 + 6, p);
    CHECK(p[0] == 255 && p[1] == 255 && p[2] == 0); // full coverage tinted yellow
    std::uint8_t back[3 * 2] = {};
    platform::texture_read_alpha(alpha.handle, 3, 6, 3, 2, back, 3);
    CHECK(back[0] == 0 && back[1] == 255 && back[2] == 255 && back[3] == 0 && back[4] == 0);
    // review 039: a rectangle not inside the texture changes nothing (core never asks; the platform stays in bounds)
    static unsigned char blue[4 * 4 * 4];
    for (int i = 0; i < 16; ++i) blue[i * 4 + 2] = 255, blue[i * 4 + 3] = 255;
    platform::texture_update(rgba.handle, 6, 6, 4, 4, blue, 16);
    platform::texture_update(rgba.handle, -1, 6, 2, 2, blue, 16);
    pixel_after(items, 2, 8 + 6, 8 + 6, p);
    CHECK(p[0] == 255 && p[2] == 0);
    platform::texture_update(alpha.handle, 6, 6, 4, 1, full, 4);
    std::uint8_t outside[2] = {9, 9};
    platform::texture_read_alpha(alpha.handle, 7, 7, 2, 1, outside, 2);
    CHECK(outside[0] == 0 && outside[1] == 0);
    platform::texture_destroy(rgba.handle);
    platform::texture_destroy(alpha.handle);
    platform::shutdown();
}
