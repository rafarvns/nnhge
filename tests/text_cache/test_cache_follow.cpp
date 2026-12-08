// Following languages and fonts (spec 039 FR-6, Q11; AC-3): a keyed entry shows the new language from the frame the
// switch takes effect in; a string reload and a font reload (the core text counters) compose the entries they touch
// again; a borrowed text changes only on refresh(); an entry whose font was released draws as draw_text does with it.

#include <cstring>

#include "../loc/loc_fixture.hpp"
#include "cache_fixture.hpp"
#include "nnh/localization.hpp"
#include "text/text_epoch.hpp"

using namespace cache_test;
using nnh::CachedText;
using nnh::CacheText;
using nnh::TextCache;

namespace {

const char* tr(std::uint32_t key) { return nnh::loc::tr(nnh::loc::Key(key)); }

const char* g_word = "one";
const char* word(std::uint32_t) { return g_word; }

TextCache g_cache;
CachedText g_entry;
nnh::Font g_font;
std::uint32_t g_font_id = 0;

} // namespace

NNH_TEST(language_switch_redraws_keyed_next_frame) {
    loc_test::fresh_engine();
    loc_test::four_languages().install();
    fake::set_system_language("en");
    CHECK(nnh::loc::start({.language = "en"}).ok());
    CHECK(nnh::frame());
    TextCache c = make({.resolver = &tr});
    const CachedText e = c.add(CacheText::name("menu.new_game"));
    const CachedText fixed = c.add("FIXED");
    CHECK(std::strcmp(c.text(e), "New game") == 0);
    const int composed = c.stats().composed_glyphs;
    CHECK(nnh::loc::set_language("pt-BR").ok());
    CHECK(std::strcmp(c.text(e), "New game") == 0); // until the switch takes effect
    CHECK(nnh::frame());                            // it does, at this frame's start
    c.draw(nnh::Screen::Top, e, {0, 0});            // the cache's first call of the frame follows it
    CHECK(std::strcmp(c.text(e), "Novo jogo") == 0);
    CHECK(c.stats().composed_glyphs == composed + 8); // "Novo jogo": only the keyed entry again
    CHECK(c.valid(fixed));
    nnh::loc::stop();
}

NNH_TEST(queries_follow_a_switch_before_any_draw) {
    // review 039: the switch overwrites the string block, so a keyed entry's old pointer must not be read; the queries
    // are a call of the frame too and follow first
    loc_test::fresh_engine();
    loc_test::four_languages().install();
    fake::set_system_language("en");
    CHECK(nnh::loc::start({.language = "en"}).ok());
    CHECK(nnh::frame());
    TextCache c = make({.resolver = &tr});
    const CachedText e = c.add(CacheText::name("menu.new_game"));
    const nnh::Vec2 before = c.size(e);
    CHECK(nnh::loc::set_language("pt-BR").ok());
    CHECK(nnh::frame());
    CHECK(std::strcmp(c.text(e), "Novo jogo") == 0);
    CHECK(c.size(e).x > before.x); // "Novo jogo" is a character longer than "New game"
    CHECK(c.line_count(e) == 1);
    nnh::loc::stop();
}

NNH_TEST(string_reload_redraws_keyed) {
    start_engine();
    g_word = "one";
    TextCache c = make({.resolver = &word});
    const CachedText e = c.add(CacheText::key(1));
    CHECK(nnh::frame());
    g_word = "three";
    ++nnh::detail::g_text_epoch.strings; // what loc does when a string table reload is applied
    c.draw(nnh::Screen::Top, e, {0, 0});
    CHECK(std::strcmp(c.text(e), "three") == 0);
    CHECK(c.line_count(e) == 1);
}

NNH_TEST(font_reload_redraws_font_entries) {
    start_engine();
    add_font("fonts/o", outlined());
    nnh::Font o = load("fonts/o");
    TextCache c = make();
    c.add("AVA", {.font = o});
    c.add("BUILTIN");
    CHECK(nnh::frame());
    const int composed = c.stats().composed_glyphs;
    ++nnh::detail::g_text_epoch.fonts; // what the font module does when a reloaded font is committed
    CHECK(nnh::frame());
    c.stats();
    c.clear(); // any call follows; clear() itself composes nothing
    CHECK(c.stats().composed_glyphs == composed + 3);
}

NNH_TEST(borrowed_unchanged_until_refresh) {
    start_engine();
    TextCache c = make({.resolver = &word});
    static char text[] = "BORROWED";
    const CachedText e = c.add(CacheText::borrow(text));
    const int composed = c.stats().composed_glyphs;
    ++nnh::detail::g_text_epoch.strings;
    ++nnh::detail::g_text_epoch.fonts;
    CHECK(nnh::frame());
    c.draw(nnh::Screen::Top, e, {0, 0});
    CHECK(c.stats().composed_glyphs == composed);
    c.refresh(e);
    CHECK(c.stats().composed_glyphs == composed + 8);
}

NNH_TEST(released_font_draws_like_draw_text) {
    start_engine();
    add_font("fonts/o", outlined());
    g_font = load("fonts/o");
    g_cache = make();
    g_entry = g_cache.add("AVA", {.font = g_font});
    const std::uint32_t id = nnh::FontRef(g_font).id;
    g_font_id = id;
    g_font = nnh::Font{}; // released: its FontRef is stale
    CHECK(nnh::frame());
    // draw_text with a stale FontRef asserts in Debug/Development and draws the built-in font in Release (Q11)
    CHECK(crashes([] {
              nnh::TextOptions o;
              o.font.id = g_font_id;
              g_cache.draw(nnh::Screen::Top, g_entry, {0, 0}, o);
          }) == nnh::build::kAssertsEnabled);
    (void)id;
    if constexpr (!nnh::build::kAssertsEnabled) {
        nnh::TextOptions o;
        o.font.id = id;
        const auto cached = frame_items([&] { g_cache.draw(nnh::Screen::Top, g_entry, {0, 0}, o); });
        const auto glyphs = frame_items([&] { nnh::gfx::draw_text(nnh::Screen::Top, {0, 0}, "AVA", o); });
        CHECK(cached.size() == glyphs.size() && cached.size() == 3);
        CHECK(g_cache.stats().fallbacks == 1);
    }
    g_cache = TextCache{};
}
