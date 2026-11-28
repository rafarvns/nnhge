// Frozen 1.x compatibility check (spec 034 FR-12; README.md): 2D drawing, textures, text and game fonts
// (specs 004, 005, 029), written against docs/api/gfx.md, texture.md, text.md and fonts.md. Compiled, never
// run.

#include <nnh/font.hpp>
#include <nnh/gfx.hpp>
#include <nnh/texture.hpp>

namespace compat_v1 {

void draw_2d() {
    nnh::gfx::set_clear_color(nnh::Screen::Top, nnh::rgb(32, 48, 96));
    nnh::gfx::set_camera(nnh::Screen::Top, nnh::Camera2D{.position = {16, 0}, .zoom = 2});
    nnh::Result<nnh::Texture> hero = nnh::load_texture("art/hero");
    if (hero.ok()) {
        const nnh::Texture& t = hero.value();
        nnh::gfx::draw(nnh::Screen::Top, t, {100, 80},
                       {.region = {0, 0, 16, 16}, .rotation = 0.5f, .flip_x = true, .layer = 3});
        (void)(t.width() + t.height());
    }
    nnh::gfx::fill_rect(nnh::Screen::Bottom, {0, 0, 32, 16}, nnh::colors::black, {.layer = 1});
    nnh::gfx::draw_rect(nnh::Screen::Bottom, {0, 0, 32, 16}, nnh::rgba(255, 0, 0, 128));
    nnh::gfx::draw_line(nnh::Screen::Bottom, {0, 0}, {32, 16}, nnh::colors::white);
    nnh::gfx::draw_text(nnh::Screen::Top, {8, 8}, "Score",
                        {.color = nnh::colors::yellow, .scale = 2, .shadow = true});
    const nnh::Vec2 size = nnh::gfx::measure_text("Game Over", 2);
    (void)size;
    (void)nnh::screen_width(nnh::Screen::Top);
    (void)nnh::gfx::stats();
}

void draw_fonts() {
    nnh::Result<nnh::Font> body = nnh::load_font("fonts/body_16");
    if (!body.ok()) return;
    const nnh::Font& font = body.value();
    const nnh::TextOptions options{.font = font, .wrap_width = 200, .max_lines = 3};
    nnh::gfx::draw_text(nnh::Screen::Bottom, {4, 4}, "Olá, mundo", options);
    (void)nnh::gfx::measure_text("Olá", options);
    (void)nnh::gfx::font_metrics(font);
}

} // namespace compat_v1
