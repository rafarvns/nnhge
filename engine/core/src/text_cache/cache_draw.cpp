// Drawing a cached text (spec 039 FR-3 – FR-5, FR-9, FR-11; plan "How an entry is drawn"): per line of the window, its
// shadow (the glyph strip one scaled pixel down-right), its outline strip and its glyph strip as sprite commands at the
// positions draw_text's glyphs take (the game's float position plus integer pens × scale); an entry that can't be drawn
// from its strips draws with draw_text.

#include "gfx/gfx_state.hpp"
#include "nnh/assert.hpp"
#include "text/font_resolve.hpp"
#include "text/layout.hpp"
#include "text/text_runs.hpp"
#include "text/text_window.hpp"
#include "text_cache/cache_block.hpp"
#include "text_cache/line_strips.hpp"

namespace nnh {
namespace detail {
namespace {

bool same_shape(const EntryRecord& e, const TextOptions& o) {
    return o.font.id == e.font && clamp_text_scale(o.scale) == e.scale && (o.wrap_width > 0 ? o.wrap_width : 0) == e.wrap_width &&
           (o.max_lines > 0 ? o.max_lines : 0) == e.max_lines && o.shadow == e.shadow && (o.outline_color.a > 0) == e.outline;
}

/// A game font released since the entry was made (Q11).
bool font_gone(const EntryRecord& e) {
    if (e.font == 0 || g_font_resolve == nullptr) return false;
    TextFace face;
    return !g_font_resolve(e.font, face);
}

struct LineDraw {
    DrawCommand c;
    Vec2 origin;
    float s = 1;
    const TextCacheBlock* b = nullptr;

    void strip(const StripRecord& r, int row, int line_height, TextAlign align, Vec2 shift, Color color) {
        const int px = align_offset(align, r.line_width) + r.ox;
        const int py = row * line_height + r.oy;
        c.texture_slot = b->page_slot[r.page];
        c.texture_generation = b->page_generation[r.page];
        c.region = Region{r.x, r.y, r.w, r.h};
        c.position = {origin.x + static_cast<float>(px) * s + shift.x, origin.y + static_cast<float>(py) * s + shift.y};
        c.color = color;
        gfx_record(c);
    }
};

} // namespace
} // namespace detail

void TextCache::draw(Screen screen, CachedText entry, Vec2 position, const TextOptions& o) {
    using namespace detail;
    if (block_ == nullptr) return text_cache_misuse("TextCache::draw on an empty cache");
    TextCacheBlock& b = *block_;
    cache_follow(b);
    EntryRecord* e = cache_entry(b, entry);
    if (e == nullptr) return text_cache_misuse("TextCache::draw of a released or stale entry");
    if (!gfx_drawing()) return;
    NNH_ASSERT(same_shape(*e, o), "TextCache::draw: font, scale, wrap_width, max_lines, shadow or outline differ from add()");
    if (e->fallback == Fallback::None && font_gone(*e)) {
        cache_quarantine_strips(b, *e);
        cache_fell_back(b, *e, Fallback::Font);
    }
    const bool window = has_text_window(o);
    if (o.max_chars >= 0 || (window && e->max_lines > 0) || e->fallback != Fallback::None) {
        gfx::draw_text(screen, position, e->text, o); // a line coming in, a window over a cut text, or a fallback
        return;
    }
    const TextPart part = text_part(o);
    LineDraw d;
    d.c.kind = platform::DrawItem2D::Kind::Sprite;
    d.c.screen = screen;
    d.c.layer = gfx_clamp_layer(o.layer);
    d.c.ignore_camera = o.ignore_camera;
    d.s = static_cast<float>(e->scale);
    d.c.scale = {d.s, d.s};
    d.origin = position;
    d.b = &b;
    const bool outline = e->outline && o.outline_color.a > 0;
    for (std::int32_t r = e->first_strip; r != kNoStrip;) {
        const StripRecord& g = b.strips[r];
        std::int32_t next = g.next;
        const StripRecord* out = nullptr; // a line's outline strip follows its glyph strip
        if (next != kNoStrip && b.strips[next].line == g.line && b.strips[next].layer == kLayerOutline) {
            out = &b.strips[next];
            next = out->next;
        }
        r = next;
        if (g.line < part.first || g.line >= part.end) continue;
        const int row = g.line - part.first;
        if (e->shadow) d.strip(g, row, e->line_height, o.align, {d.s, d.s}, o.shadow_color);
        if (out != nullptr && outline) d.strip(*out, row, e->line_height, o.align, {}, o.outline_color);
        d.strip(g, row, e->line_height, o.align, {}, o.color);
        b.quads_frame += (e->shadow ? 2 : 1) + (out != nullptr && outline ? 1 : 0);
        b.glyphs_frame += g.pieces * (e->shadow ? 2 : 1) + (out != nullptr && outline ? out->pieces : 0);
    }
}

} // namespace nnh
