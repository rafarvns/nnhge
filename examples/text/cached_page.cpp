// The cached page (spec 039 FR-4, AC-2, AC-9): a table of texts — the built-in font at scales 1 to 4, shadows, three
// alignments, wrapped and cut texts, a HUD line, under a camera at zoom 1; game fonts (a baked TTF, an outlined title, a
// BMFont, Japanese) — drawn by gfx::draw_text on even frames and from one TextCache on odd frames. The two pictures are
// the same (tests/cached.nnhs compares them); the self-check sum covers each entry's lines and size and the cache's numbers.

#include <utility>

#include <nnh/checksum.hpp>
#include <nnh/gfx.hpp>

#include "text_demo.hpp"

namespace {

struct Case {
    nnh::Screen screen;
    const char* text;
    nnh::TextOptions o;
    nnh::Vec2 at;
};

constexpr nnh::Color kYellow{255, 210, 80, 255};
constexpr nnh::Color kSky{160, 220, 255, 255};
constexpr nnh::Color kShade{0, 0, 0, 160};
constexpr nnh::Color kRed{220, 40, 40, 255};

/// The table; game fonts are filled in by cases_with().
Case g_cases[kCases] = {
    {nnh::Screen::Top, "Built-in, scale 1: Hello, World! 0123", {}, {8, 6}},
    {nnh::Screen::Top, "Ol\xC3\xA1! Cora\xC3\xA7\xC3\xA3o, a\xC3\xA7\xC3\xA3o, p\xC3\xA3o.", {.color = kYellow}, {8, 20}},
    {nnh::Screen::Top, "Scale 2", {.color = kSky, .scale = 2}, {8, 36}},
    {nnh::Screen::Top, "x3", {.scale = 3, .shadow = true, .shadow_color = kShade}, {300, 30}},
    {nnh::Screen::Top, "x4", {.color = kYellow, .scale = 4, .shadow = true}, {336, 60}},
    {nnh::Screen::Top, "A shadow under every letter, j/g/q;", {.shadow = true}, {8, 66}},
    {nnh::Screen::Top, "Centred on x 200", {.align = nnh::TextAlign::Center, .shadow = true}, {200, 86}},
    {nnh::Screen::Top, "Right", {.color = kSky, .scale = 2, .align = nnh::TextAlign::Right}, {392, 100}},
    {nnh::Screen::Top, "Two lines\nof text", {.align = nnh::TextAlign::Center}, {90, 124}},
    {nnh::Screen::Top, "A wrapped text that goes on and on, line after line", {.shadow = true, .wrap_width = 168}, {200, 124}},
    {nnh::Screen::Top, "A text cut after two lines, with an ellipsis at its end", {.wrap_width = 150, .max_lines = 2}, {8, 170}},
    {nnh::Screen::Top, "HUD: ignore_camera", {.color = nnh::colors::gray, .ignore_camera = true}, {4, 226}},
    {nnh::Screen::Bottom, "Game font: Ol\xC3\xA1, ma\xC3\xA7\xC3\xA3!", {}, {8, 4}},
    {nnh::Screen::Bottom, "Wrapped and centred in a game font, three lines or so of it", {.align = nnh::TextAlign::Center}, {160, 26}},
    {nnh::Screen::Bottom, "O U T L I N E", {.shadow = true}, {8, 84}}, // spaced: no two outlines overlap (FR-4)
    {nnh::Screen::Bottom, "+12,345 x3 [0:59]", {.color = kYellow, .scale = 2}, {8, 128}},
    {nnh::Screen::Bottom, "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE3\x81\xAE\xE6\x96\x87\xE5\xAD\x97\xE3\x80\x82\xE3\x81\xB2\xE3\x82\x89\xE3\x81\x8C\xE3\x81\xAA",
     {.color = kSky}, {8, 160}},
    {nnh::Screen::Bottom, "\xE3\x81\x8B\xE3\x81\xAA\xE3\x81\xA8\xE6\xBC\xA2\xE5\xAD\x97", {.scale = 2, .shadow = true}, {8, 190}},
};

nnh::Font load(const char* path) {
    auto f = nnh::load_font(path);
    if (!f) NNH_LOG_ERROR(demo, "%s", f.error().message);
    return f ? std::move(f.value()) : nnh::Font{};
}

void fill_fonts(CachedPage& p) {
    g_cases[12].o.font = p.body;
    g_cases[13].o.font = p.body, g_cases[13].o.wrap_width = 280;
    g_cases[14].o.font = p.title, g_cases[14].o.outline_color = kRed;
    g_cases[15].o.font = p.hud;
    g_cases[16].o.font = p.ja;
    g_cases[17].o.font = p.ja;
}

} // namespace

bool cached_open(CachedPage& p) {
    p.body = load("fonts/body_16");
    p.title = load("fonts/title_24");
    p.ja = load("fonts/ja_13");
    p.hud = load("fonts/hud");
    auto made = nnh::TextCache::create({.entries = kCases, .lines = 48, .text_bytes = 1024, .page_size = 512});
    if (!made || !p.body.valid() || !p.title.valid() || !p.ja.valid() || !p.hud.valid()) return false;
    p.cache = std::move(made.value());
    fill_fonts(p);
    nnh::Checksum sum;
    for (int i = 0; i < kCases; ++i) {
        p.entries[i] = p.cache.add(g_cases[i].text, g_cases[i].o);
        const nnh::Vec2 size = p.cache.size(p.entries[i]);
        sum.add(p.cache.line_count(p.entries[i])).add(size.x).add(size.y);
    }
    const nnh::TextCacheStats s = p.cache.stats();
    sum.add(s.entries).add(s.lines).add(s.composed_glyphs).add(static_cast<std::uint32_t>(s.page_area_used)).add(s.fallbacks);
    NNH_LOG_INFO(demo, "text: cached page (%d cases, %d strips, %d glyphs composed, %d fallbacks), sum %s", kCases, s.lines,
                 s.composed_glyphs, s.fallbacks, nnh::hex8(sum.value()).text);
    p.frame = 0;
    p.open = true;
    nnh::gfx::set_camera(nnh::Screen::Top, {{-3, -7}, 1}); // camera-relative cases move, the HUD line doesn't
    return true;
}

void cached_frame(CachedPage& p) {
    const bool cached = (p.frame++ & 1) != 0;
    for (int i = 0; i < kCases; ++i) {
        const Case& c = g_cases[i];
        if (cached) p.cache.draw(c.screen, p.entries[i], c.at, c.o);
        else nnh::gfx::draw_text(c.screen, c.at, c.text, c.o);
    }
}

void cached_close(CachedPage& p) {
    nnh::gfx::set_camera(nnh::Screen::Top, {});
    p.cache = nnh::TextCache{};
    p.body = nnh::Font{}, p.title = nnh::Font{}, p.ja = nnh::Font{}, p.hud = nnh::Font{};
    p.open = false;
}
