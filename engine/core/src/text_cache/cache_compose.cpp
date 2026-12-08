// Composing an entry (spec 039 FR-2, FR-4, FR-6, FR-7, D68; plan "How an entry is made"): its strips scanned from the
// layout into strip records, placed on the pages (or kept in place by set()), their coverage composed in bands in the
// scratch and uploaded with platform::texture_update; anything that doesn't fit makes the entry draw with glyphs.

#include <cstring>

#include "core/engine_state.hpp"
#include "gfx/gfx_state.hpp"
#include "nnh/app.hpp"
#include "text/font_resolve.hpp"
#include "text_cache/cache_block.hpp"
#include "text_cache/compose.hpp"
#include "text_cache/line_strips.hpp"

namespace nnh::detail {
namespace {

std::int32_t take_strip(TextCacheBlock& b) {
    const std::int32_t r = b.free_strips;
    if (r == kNoStrip) return kNoStrip;
    b.free_strips = b.strips[r].next;
    b.strips[r] = StripRecord{};
    ++b.strips_used;
    return r;
}

void give_back(TextCacheBlock& b, std::int32_t chain) {
    while (chain != kNoStrip) {
        const std::int32_t next = b.strips[chain].next;
        b.strips[chain].next = b.free_strips;
        b.free_strips = chain;
        --b.strips_used;
        chain = next;
    }
}

StripPlace place_of(const StripRecord& s) { return StripPlace{s.page, s.shelf, s.x, s.y}; }

/// A strip that didn't fit, kept (the newest kFailedRing) for the FR-7 replay.
void remember_failed(TextCacheBlock& b, int w, int h) {
    b.failed[b.failed_count % kFailedRing] = StripSize{static_cast<std::uint16_t>(w), static_cast<std::uint16_t>(h)};
    ++b.failed_count;
}

/// set(): each new strip has an old one of the same line and layer it fits in (columns and shelf class).
bool fits_in_place(const TextCacheBlock& b, std::int32_t fresh, std::int32_t old) {
    for (; fresh != kNoStrip && old != kNoStrip; fresh = b.strips[fresh].next, old = b.strips[old].next) {
        const StripRecord& n = b.strips[fresh];
        const StripRecord& o = b.strips[old];
        if (n.line != o.line || n.layer != o.layer || n.w > o.span_w || n.h > o.cls) return false;
    }
    return fresh == kNoStrip && old == kNoStrip;
}

/// The face of an entry; false for a font released since (Q11).
bool entry_face(const EntryRecord& e, TextFace& face) {
    face = TextFace();
    face.scale = e.scale;
    if (e.font == 0 || g_font_resolve == nullptr) return true;
    if (g_font_resolve(e.font, face)) return true;
    face = TextFace();
    face.scale = e.scale;
    return false;
}

std::uintptr_t platform_texture(int slot, std::uint32_t generation) {
    const TextureData* t = gfx_state().textures.get(slot, generation);
    return t != nullptr ? t->platform : 0;
}

/// One piece's coverage into the band (a strip's rows), read from its font page row by row (a game font) or from the
/// built-in font's bits.
void compose_one(const ComposeBand& band, const TextFace& face, const GlyphPiece& p, int x, int y) {
    if (p.font < 0) {
        std::uint8_t cell[64];
        builtin_glyph_coverage(p.sx, cell);
        compose_piece(band, x, y, cell, 8, 8, 8);
        return;
    }
    const FontBlock& f = *face.fonts[p.font];
    const std::uintptr_t page = platform_texture(f.page_slot[p.page], f.page_generation[p.page]);
    const int r0 = y > band.y ? y : band.y;
    const int r1 = y + p.h < band.y + band.rows_count ? y + p.h : band.y + band.rows_count;
    std::uint8_t row[256];
    for (int r = r0; r < r1; ++r) {
        platform::texture_read_alpha(page, p.sx, p.sy + (r - y), p.w, 1, row, p.w);
        compose_piece(band, x, r, row, p.w, 1, p.w);
    }
}

/// Composes and uploads every strip of `chain` (line by line, in order), in bands of kScratchRows rows.
void compose_strips(TextCacheBlock& b, const EntryRecord& e, const TextFace& face, std::int32_t chain) {
    const TextOptions shape = entry_shape(e);
    std::int32_t cursor = chain;
    for_each_text_line(face, e.text, shape, [&](const WrapLine& line, int index) {
        for (; cursor != kNoStrip && b.strips[cursor].line == index; cursor = b.strips[cursor].next) {
            const StripRecord& s = b.strips[cursor];
            const std::uintptr_t page = platform_texture(b.page_slot[s.page], b.page_generation[s.page]);
            for (int band_y = 0; band_y < s.h; band_y += kScratchRows) {
                const int rows = s.h - band_y < kScratchRows ? s.h - band_y : kScratchRows;
                for (int r = 0; r < rows; ++r) std::memset(b.scratch + r * b.page_size, 0, s.w);
                const ComposeBand band{b.scratch, b.page_size, s.w, band_y, rows};
                for_each_line_piece(face, e.text, line, e.outline, [&](const GlyphPiece& p) {
                    if (p.layer == s.layer && !p.box) compose_one(band, face, p, p.x - s.ox, p.y - s.oy);
                });
                platform::texture_update(page, s.x, s.y + band_y, s.w, rows, b.scratch, b.page_size);
            }
            if (s.layer == kLayerGlyph) b.stats.composed_glyphs += s.pieces;
        }
    });
}

} // namespace

void cache_quarantine_strips(TextCacheBlock& b, EntryRecord& e) {
    const auto now = static_cast<std::uint32_t>(frame_count());
    std::int32_t r = e.first_strip;
    while (r != kNoStrip) {
        const std::int32_t next = b.strips[r].next;
        b.strips[r].released = now;
        b.strips[r].next = b.quarantine;
        b.quarantine = r;
        r = next;
    }
    e.first_strip = kNoStrip;
}

void cache_fell_back(TextCacheBlock& b, EntryRecord& e, Fallback why) {
    e.fallback = why;
    ++b.stats.fallbacks_total;
    ++b.fallbacks_pending;
    if (b.first_reason == Fallback::None) {
        b.first_reason = why;
        b.first_fallback_frame = frame_count();
    }
}

void cache_compose(TextCacheBlock& b, EntryRecord& e, bool in_place) {
    TextFace face;
    b.strips_wanted -= e.wanted;
    e.wanted = 0;
    e.fallback = Fallback::None;
    if (!entry_face(e, face)) { // Q11: a released font draws like draw_text with that ref
        cache_quarantine_strips(b, e);
        return cache_fell_back(b, e, Fallback::Font);
    }
    e.line_height = static_cast<std::int16_t>(face_line_height(face));
    std::int32_t head = kNoStrip, tail = kNoStrip;
    Fallback why = Fallback::None;
    const StripScan scan = scan_strips(face, e.text, entry_shape(e), e.outline, [&](const LineStrip& l) {
        ++e.wanted;
        if (l.w > b.page_size || l.h > b.page_size) why = Fallback::Wide;
        const std::int32_t r = why == Fallback::None || why == Fallback::Lines ? take_strip(b) : kNoStrip;
        if (r == kNoStrip) {
            if (why == Fallback::None) why = Fallback::Lines;
            if (why == Fallback::Lines) remember_failed(b, l.w, l.h); // the FR-7 replay still counts it
            return;
        }
        StripRecord& s = b.strips[r];
        s.w = static_cast<std::uint16_t>(l.w), s.h = static_cast<std::uint16_t>(l.h);
        s.ox = static_cast<std::int16_t>(l.x), s.oy = static_cast<std::int16_t>(l.y);
        s.line = static_cast<std::int16_t>(l.line), s.line_width = static_cast<std::int16_t>(l.line_width);
        s.pieces = static_cast<std::uint16_t>(l.pieces), s.layer = l.layer;
        if (tail == kNoStrip) head = r;
        else b.strips[tail].next = r;
        tail = r;
    });
    e.lines = static_cast<std::int16_t>(scan.lines);
    b.strips_wanted += e.wanted;
    b.stats.needed_lines = b.strips_wanted > b.stats.needed_lines ? b.strips_wanted : b.stats.needed_lines;
    if (scan.colour) why = Fallback::Colour;
    else if (scan.box) why = Fallback::Box;
    if (why == Fallback::None && in_place && e.first_strip != kNoStrip && fits_in_place(b, head, e.first_strip)) {
        for (std::int32_t n = head, o = e.first_strip; n != kNoStrip; n = b.strips[n].next, o = b.strips[o].next) {
            const StripRecord& old = b.strips[o];
            StripRecord& s = b.strips[n];
            s.x = old.x, s.y = old.y, s.page = old.page, s.shelf = old.shelf, s.span_w = old.span_w, s.cls = old.cls;
        }
        give_back(b, e.first_strip); // their spans now belong to the new records
    } else {
        cache_quarantine_strips(b, e);
        for (std::int32_t n = head; why == Fallback::None && n != kNoStrip; n = b.strips[n].next) {
            StripRecord& s = b.strips[n];
            StripPlace at;
            if (!b.packer.place(s.w, s.h, at)) {
                why = Fallback::Pages;
                break;
            }
            s.x = static_cast<std::uint16_t>(at.x), s.y = static_cast<std::uint16_t>(at.y);
            s.page = static_cast<std::uint8_t>(at.page), s.shelf = static_cast<std::uint8_t>(at.shelf);
            s.span_w = s.w, s.cls = static_cast<std::uint16_t>(height_class(s.h));
        }
        if (why == Fallback::Pages) { // never drawn: the placed ones are freed at once
            for (std::int32_t n = head; n != kNoStrip; n = b.strips[n].next) {
                const StripRecord& s = b.strips[n];
                if (s.span_w > 0) b.packer.free(place_of(s), s.span_w);
            }
        }
    }
    if (why == Fallback::Pages || why == Fallback::Lines) {
        for (std::int32_t n = head; n != kNoStrip; n = b.strips[n].next) remember_failed(b, b.strips[n].w, b.strips[n].h);
    }
    e.first_strip = head;
    if (why != Fallback::None) {
        give_back(b, head);
        e.first_strip = kNoStrip;
        return cache_fell_back(b, e, why);
    }
    if (gpu_wait_if_between_frames()) ++b.stats.gpu_waits;
    compose_strips(b, e, face, head);
}

} // namespace nnh::detail
