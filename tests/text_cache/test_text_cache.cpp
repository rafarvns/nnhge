// The text cache (spec 039 FR-1, FR-2, FR-6 – FR-8, FR-10, FR-11; AC-4, AC-6, AC-12): create and its block and pages,
// adding copies, borrows and keys, composing once, fallbacks and their log, set/refresh/release/clear and the quarantine,
// the scene binding, two caches, and no allocation over 600 frames.

#include <cstring>
#include <string>

#include "alloc_counter.hpp"
#include "cache_fixture.hpp"
#include "nnh/memory.hpp"
#include "nnh/scene.hpp"

namespace nnh {
NNH_MEM_TAG_EXTERN(text_cache);
}

using namespace cache_test;
using nnh::CachedText;
using nnh::CacheText;
using nnh::TextCache;
using nnh::TextCacheDesc;

namespace {

TextCache g_cache;
CachedText g_entry;

int sprites(const std::vector<Item>& items) {
    int n = 0;
    for (const Item& it : items) n += it.kind == Item::Kind::Sprite ? 1 : 0;
    return n;
}

} // namespace

NNH_TEST(bad_desc_invalid_argument) {
    start_engine();
    const TextCacheDesc bad[] = {{.entries = 0}, {.entries = 4097}, {.lines = 0}, {.text_bytes = -1}, {.pages = 0},
                                 {.pages = 17}, {.page_size = 32}, {.page_size = 100}, {.page_size = 2048}};
    for (const TextCacheDesc& d : bad) {
        auto c = TextCache::create(d);
        CHECK(!c.ok() && c.error().code == nnh::ErrorCode::InvalidArgument);
    }
    nnh::shutdown();
    auto early = TextCache::create();
    CHECK(!early.ok() && early.error().code == nnh::ErrorCode::Unsupported);
}

NNH_TEST(one_block_and_pages) {
    start_engine();
    const int allocations = nnh::mem::live_allocations();
    const int pages = fake::state().alpha_textures_created;
    TextCache c = make({.pages = 3, .page_size = 128});
    CHECK(nnh::mem::live_allocations() == allocations + 1 + 3); // the block and three pages (their GPU memory)
    CHECK(fake::state().alpha_textures_created == pages + 3);
    CHECK(c.stats().page_area == 3u * 128u * 128u);
}

NNH_TEST(pages_are_alpha_textures) {
    start_engine();
    TextCache c = make({.page_size = 64});
    int w = 0, h = 0;
    const std::uint8_t* page = fake::alpha_texture_coverage(last_alpha_handle(), w, h);
    CHECK(page != nullptr && w == 64 && h == 64);
    bool zero = page != nullptr;
    for (int i = 0; zero && i < 64 * 64; ++i) zero = page[i] == 0;
    CHECK(zero);
}

NNH_TEST(memory_tag_text_cache) {
    start_engine();
    const std::size_t before = nnh::mem::tag_stats(nnh::NNH_MEM_TAG_REF(text_cache)).bytes;
    {
        TextCache c = make({.pages = 2, .page_size = 256});
        const nnh::TextCacheStats s = c.stats();
        CHECK(nnh::mem::tag_stats(nnh::NNH_MEM_TAG_REF(text_cache)).bytes == before + s.bytes);
        CHECK(s.bytes > 2u * 256u * 256u && s.bytes < 2u * 256u * 256u + 64u * 1024u);
    }
    CHECK(nnh::mem::tag_stats(nnh::NNH_MEM_TAG_REF(text_cache)).bytes == before);
}

NNH_TEST(destroy_releases_pages) {
    start_engine();
    const int live = fake::state().live_textures;
    {
        TextCache c = make({.pages = 2});
        CHECK(fake::state().live_textures == live + 2);
        CHECK(nnh::frame());
        CHECK(nnh::frame());
    } // destroyed while the GPU may draw the last frame: the pages wait for it
    CHECK(nnh::frame());
    CHECK(fake::state().live_textures == live);
    CHECK(fake::state().destroyed_while_gpu_busy == 0);
}

NNH_TEST(add_copy_composes_once) {
    start_engine();
    TextCache c = make();
    char text[] = "HELLO";
    const int updates = fake::state().texture_updates;
    const CachedText e = c.add(text);
    text[0] = 'J'; // a copy: the entry doesn't see it
    CHECK(std::strcmp(c.text(e), "HELLO") == 0);
    CHECK(c.stats().composed_glyphs == 5);
    CHECK(fake::state().texture_updates == updates + 1); // one strip, one upload
    for (int f = 0; f < 3; ++f) frame_items([&] { c.draw(nnh::Screen::Top, e, {10, 10}); });
    CHECK(c.stats().composed_glyphs == 5);
    CHECK(fake::state().texture_updates == updates + 1);
    CHECK(c.stats().text_bytes == 6);
}

NNH_TEST(add_borrow_keeps_pointer) {
    start_engine();
    TextCache c = make();
    static char text[] = "ABC";
    const CachedText e = c.add(CacheText::borrow(text));
    CHECK(c.text(e) == text);
    CHECK(c.stats().text_bytes == 0);
}

NNH_TEST(add_key_resolves) {
    start_engine();
    TextCache c = make({.resolver = [](std::uint32_t key) -> const char* { return key == 7 ? "Hi" : nullptr; }});
    const CachedText e = c.add(CacheText::key(7));
    const CachedText none = c.add(CacheText::key(8));
    CHECK(std::strcmp(c.text(e), "Hi") == 0);
    CHECK(std::strcmp(c.text(none), "") == 0);
    CHECK(c.line_count(e) == 1 && c.line_count(none) == 0);
}

NNH_TEST(records_full_asserts) {
    start_engine();
    g_cache = make({.entries = 2});
    CHECK(!g_cache.add("a").empty() && !g_cache.add("b").empty());
    CHECK(crashes([] { g_entry = g_cache.add("c"); }) == nnh::build::kAssertsEnabled);
    if constexpr (!nnh::build::kAssertsEnabled) CHECK(g_entry.empty());
    g_cache = TextCache{};
}

NNH_TEST(text_bytes_full_asserts) {
    start_engine();
    g_cache = make({.text_bytes = 4});
    CHECK(!g_cache.add("abc").empty());
    CHECK(crashes([] { g_entry = g_cache.add("hello"); }) == nnh::build::kAssertsEnabled);
    if constexpr (!nnh::build::kAssertsEnabled) CHECK(g_entry.empty());
    CHECK(!g_cache.add(CacheText::borrow("borrowed needs no bytes")).empty());
    g_cache = TextCache{};
}

namespace {
TextCache* g_scene_cache = nullptr;
struct Adder : nnh::Scene {
    void on_enter() override { g_entry = g_scene_cache->add("LATE"); }
};
} // namespace

NNH_TEST(add_between_frames_waits) {
    start_engine();
    TextCache c = make();
    g_scene_cache = &c;
    CHECK(nnh::frame());
    CHECK(nnh::frame());
    static Adder adder;
    nnh::scenes::push(adder); // on_enter() runs in the next frame(), after the frame is submitted
    const int waits = fake::state().finish_frames_calls;
    CHECK(nnh::frame());
    CHECK(c.valid(g_entry));
    CHECK(fake::state().finish_frames_calls == waits + 1);
    CHECK(c.stats().gpu_waits == 1);
    CHECK(fake::state().texture_updates_while_gpu_busy == 0);
    nnh::scenes::pop();
    CHECK(nnh::frame());
    g_scene_cache = nullptr;
}

// ---- FR-7: full means slower, never missing ----------------------------------------------------------------------

NNH_TEST(too_small_every_text_drawn) {
    start_engine();
    TextCache c = make({.page_size = 64}); // 8 shelves of 8 rows: eight 56-pixel labels
    CachedText e[20];
    char text[20][8];
    for (int i = 0; i < 20; ++i) {
        std::snprintf(text[i], sizeof text[i], "LABEL%02d", i);
        e[i] = c.add(text[i]);
        CHECK(c.valid(e[i]));
    }
    const auto items = frame_items([&] {
        for (int i = 0; i < 20; ++i) c.draw(nnh::Screen::Top, e[i], {0, static_cast<float>(i * 10)});
    });
    CHECK(sprites(items) == 8 * 1 + 12 * 7); // cached: one quad; the others: their 7 glyphs
}

NNH_TEST(fallback_count_matches) {
    start_engine();
    TextCache c = make({.page_size = 64});
    for (int i = 0; i < 20; ++i) c.add("LABEL01");
    CHECK(c.stats().fallbacks == 12);
    CHECK(c.stats().fallbacks_total == 12);
    CHECK(c.stats().entries == 20);
}

NNH_TEST(one_log_line_next_frame) {
    start_engine();
    LogLines warnings(nnh::LogLevel::Warn);
    TextCache c = make({.page_size = 64});
    CHECK(nnh::frame());
    for (int i = 0; i < 20; ++i) c.add("LABEL01");
    CHECK(warnings.count("texts drew with glyphs") == 0); // not in the frame that asked
    CHECK(nnh::frame());
    c.add("X");
    c.add("Y");
    CHECK(nnh::frame());
    c.add("Z");
    if constexpr (nnh::build::kDevToolsEnabled) {
        CHECK(warnings.count("texts drew with glyphs") == 1);
        CHECK(warnings.contains("12 texts drew with glyphs (pages full); enough: pages = 3 (page_size 64), lines = 20"));
    } else {
        CHECK(warnings.count("texts drew with glyphs") == 0);
    }
    CHECK(c.stats().needed_pages == 3);
}

NNH_TEST(logged_capacities_leave_no_fallback) {
    start_engine();
    int pages = 0, lines = 0;
    {
        TextCache c = make({.lines = 10, .page_size = 64});
        for (int i = 0; i < 20; ++i) c.add("LABEL01");
        pages = c.stats().needed_pages;
        lines = c.stats().needed_lines;
        CHECK(pages == 3 && lines == 20);
    }
    TextCache again = make({.lines = lines, .pages = pages, .page_size = 64});
    for (int i = 0; i < 20; ++i) again.add("LABEL01");
    CHECK(again.stats().fallbacks_total == 0);
}

NNH_TEST(colour_font_falls_back) {
    start_engine();
    add_font("fonts/col", colour());
    nnh::Font col = load("fonts/col");
    TextCache c = make();
    const CachedText e = c.add("Ab", {.font = col});
    CHECK(c.stats().fallbacks == 1);
    const auto cached = frame_items([&] { c.draw(nnh::Screen::Top, e, {4, 4}, {.font = col}); });
    const auto glyphs = frame_items([&] { nnh::gfx::draw_text(nnh::Screen::Top, {4, 4}, "Ab", {.font = col}); });
    CHECK(cached.size() == glyphs.size() && cached.size() == 2);
}

NNH_TEST(box_at_scale_2_falls_back) {
    start_engine();
    FontBuilder b = outlined();
    b.no_replacement = true;
    add_font("fonts/n", b);
    nnh::Font n = load("fonts/n");
    TextCache c = make();
    c.add("A\xE2\x82\xAC", {.scale = 2, .font = n});
    c.add("A\xE2\x82\xAC", {.font = n});
    CHECK(c.stats().fallbacks == 2);
}

// ---- FR-6, FR-8: set, refresh, release, clear ----------------------------------------------------------------------

NNH_TEST(set_in_place_when_fits) {
    start_engine();
    TextCache c = make();
    const CachedText e = c.add("HELLO");
    const int x = fake::state().last_update_x, y = fake::state().last_update_y;
    c.add("OTHER");
    c.set(e, "WORLD");
    CHECK(fake::state().last_update_x == x && fake::state().last_update_y == y);
    CHECK(std::strcmp(c.text(e), "WORLD") == 0);
    c.set(e, "HI"); // narrower: still in place
    CHECK(fake::state().last_update_x == x && fake::state().last_update_w == 16);
    CHECK(c.stats().lines == 2);
}

NNH_TEST(set_moves_when_not) {
    start_engine();
    TextCache c = make();
    const CachedText e = c.add("HELLO");
    const int x = fake::state().last_update_x;
    c.set(e, "HELLO WORLD"); // wider: elsewhere
    CHECK(fake::state().last_update_x != x);
    CHECK(fake::state().last_update_w == 11 * 8);
    CHECK(c.valid(e));
}

NNH_TEST(refresh_borrowed_only_when_told) {
    start_engine();
    TextCache c = make();
    static char text[] = "AAA";
    const CachedText e = c.add(CacheText::borrow(text));
    const int composed = c.stats().composed_glyphs;
    text[0] = 'B';
    frame_items([&] { c.draw(nnh::Screen::Top, e, {0, 0}); });
    CHECK(c.stats().composed_glyphs == composed);
    c.refresh(e);
    CHECK(c.stats().composed_glyphs == composed + 3);
}

NNH_TEST(release_reuses_next_frame) {
    start_engine();
    TextCache c = make();
    CHECK(nnh::frame());
    const CachedText a = c.add("ABCD");
    const int ax = fake::state().last_update_x, ay = fake::state().last_update_y;
    c.release(a);
    CHECK(!c.valid(a));
    c.add("EFGH"); // the same frame: not a's place (a draw recorded earlier may still show it)
    CHECK(fake::state().last_update_x != ax || fake::state().last_update_y != ay);
    CHECK(nnh::frame());
    c.add("IJKL"); // a later frame: a's place again
    CHECK(fake::state().last_update_x == ax && fake::state().last_update_y == ay);
}

NNH_TEST(release_not_reused_same_frame) {
    start_engine();
    TextCache c = make({.page_size = 64});
    CHECK(nnh::frame());
    CachedText e[8];
    for (CachedText& each : e) each = c.add("LABEL01"); // the page is full
    c.release(e[0]);
    const CachedText late = c.add("LABEL02");
    CHECK(c.stats().fallbacks == 1); // nothing free yet in this frame
    c.release(late);
    CHECK(nnh::frame());
    c.add("LABEL03");
    CHECK(c.stats().fallbacks == 0);
}

NNH_TEST(clear_stales_handles) {
    start_engine();
    TextCache c = make();
    const CachedText a = c.add("ONE"), b = c.add("TWO");
    c.clear();
    CHECK(!c.valid(a) && !c.valid(b));
    CHECK(c.stats().entries == 0);
    const CachedText again = c.add("ONE");
    CHECK(again.bits != a.bits); // a new generation
}

// ---- FR-1, AC-12: scenes, two caches, no allocation --------------------------------------------------------------

namespace {
struct Level : nnh::Scene {};
} // namespace

NNH_TEST(bound_cache_empty_after_on_exit) {
    start_engine();
    TextCache bound = make();
    TextCache other = make();
    static Level level;
    nnh::scenes::push(level);
    CHECK(nnh::frame());
    bound.bind(level);
    const CachedText a = bound.add("LEVEL"), b = other.add("GLOBAL");
    nnh::scenes::pop();
    CHECK(nnh::frame());
    CHECK(!bound.valid(a) && bound.stats().entries == 0);
    CHECK(other.valid(b) && other.stats().entries == 1);
}

NNH_TEST(two_caches_two_entries) {
    start_engine();
    TextCache one = make(), two = make();
    const int updates = fake::state().texture_updates;
    const CachedText a = one.add("SHIELD"), b = two.add("SHIELD");
    CHECK(one.valid(a) && two.valid(b));
    CHECK(fake::state().texture_updates == updates + 2);
    CHECK(one.stats().entries == 1 && two.stats().entries == 1);
}

NNH_TEST(no_allocation_600_frames) {
    start_engine();
    TextCache c = make({.entries = 16, .lines = 32});
    static char score[16] = "0";
    const CachedText label = c.add("SCORE", {.shadow = true});
    const CachedText value = c.add(CacheText::borrow(score));
    CHECK(nnh::frame());
    const std::uint64_t news = alloc_counter::news();
    const int live = nnh::mem::live_allocations();
    for (int f = 0; f < 600; ++f) {
        if (f % 7 == 0) {
            std::snprintf(score, sizeof score, "%d", f * 13);
            c.refresh(value);
        }
        if (f % 50 == 0) {
            const CachedText t = c.add("TEMP");
            c.release(t);
        }
        if (f % 90 == 0) c.set(label, f % 180 == 0 ? "SCORE" : "POINTS");
        c.draw(nnh::Screen::Top, label, {8, 8}, {.shadow = true});
        c.draw(nnh::Screen::Top, value, {64, 8});
        CHECK(nnh::frame());
    }
    CHECK(alloc_counter::news() == news);
    CHECK(nnh::mem::live_allocations() == live);
}
