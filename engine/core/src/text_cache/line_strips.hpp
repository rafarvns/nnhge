#pragma once
// A text's lines as strips (spec 039 FR-2, FR-4, D68; plan "How an entry is made"): the text laid out by draw_text's own
// code (the face, the wrapper, the run walk; alignment is the draw's, so lines start at x 0), each drawn glyph a piece at
// scale 1 from its line's top-left — built-in cells, a game font's glyph and outline records, the ellipsis, the
// replacement glyph; the hollow box flagged — and each line's strips the bounding boxes of its glyph pieces and of its
// outline pieces. Inline (templates over the run walk); never allocates. Tests: tests/text_cache/test_line_strips.cpp.

#include <cstdint>

#include "text/font_atlas.hpp"
#include "text/text_draw.hpp"
#include "text/text_missing.hpp"
#include "text/text_runs.hpp"

namespace nnh::detail {

inline constexpr std::uint8_t kLayerGlyph = 0;
inline constexpr std::uint8_t kLayerOutline = 1;

/// One drawn piece of a line, at scale 1 from the line's top-left (pen 0, alignment not applied).
struct GlyphPiece {
    int x = 0, y = 0, w = 0, h = 0;
    std::uint8_t layer = kLayerGlyph;
    std::int8_t font = -1; ///< index in the face's fonts; −1: the built-in font (`sx` = glyph index)
    std::uint8_t page = 0;
    int sx = 0, sy = 0;    ///< the source texels in the font page (built-in: sx = glyph)
    bool box = false;      ///< the hollow box (draw_text draws it as rectangles)
};

/// One strip: a line's layer, at scale 1 from the line's top-left.
struct LineStrip {
    int line = 0;
    std::uint8_t layer = kLayerGlyph;
    int x = 0, y = 0, w = 0, h = 0;
    int pieces = 0;     ///< glyphs it holds (draw_text's glyph sprites for this line and layer, shadows aside)
    int line_width = 0; ///< the line's width at scale 1 (text_line_width: alignment)
};

/// What a scan found.
struct StripScan {
    int lines = 0;
    int strips = 0;
    bool box = false;    ///< a hollow box (draw_text draws it as rectangles: the entry draws with glyphs)
    bool colour = false; ///< a pre-coloured font in the face (part B)
};

/// Calls fn(const GlyphPiece&) for every drawn piece of one line of `utf8` (its glyphs, then the ellipsis).
template <typename Fn>
void for_each_line_piece(const TextFace& face, const char* utf8, const WrapLine& line, bool outline, Fn&& fn) {
    const auto item = [&](const RunItem& it, int pen) {
        GlyphPiece p;
        if (it.g.glyph < 0) { // the hollow box
            p.box = true;
            fn(static_cast<const GlyphPiece&>(p));
            return;
        }
        if (face.builtin()) {
            const Region r = glyph_region(it.g.glyph);
            p.x = pen, p.w = static_cast<int>(r.w), p.h = static_cast<int>(r.h), p.sx = it.g.glyph;
            fn(static_cast<const GlyphPiece&>(p));
            return;
        }
        const FontBlock& f = *face.fonts[it.g.font];
        const font::GlyphRecord& g = f.glyphs[it.g.glyph];
        p.font = it.g.font;
        if (outline && f.outlines != nullptr && (g.flags & font::kGlyphOutline) != 0) {
            const font::OutlineRecord& o = f.outlines[it.g.glyph];
            GlyphPiece q = p;
            q.layer = kLayerOutline;
            q.x = pen + o.ox, q.y = o.oy, q.w = o.w, q.h = o.h;
            q.page = static_cast<std::uint8_t>(o.xp >> 12), q.sx = o.xp & 0xFFF, q.sy = o.y;
            fn(static_cast<const GlyphPiece&>(q));
        }
        p.x = pen + g.ox, p.y = g.oy, p.w = g.w, p.h = g.h, p.page = g.page, p.sx = g.x, p.sy = g.y;
        fn(static_cast<const GlyphPiece&>(p));
    };
    walk_run(face, utf8 + line.start, utf8 + line.start + line.bytes, [&](const RunItem& it) {
        if (it.g.missing) text_missing(face.fonts[0]->self_slot, it.cp, face.fonts[0]->name);
        if (it.draw) item(it, it.pen);
    });
    if (!line.ellipsis) return;
    const char* dots = ellipsis_text(face);
    const char* end = dots;
    while (*end != 0) ++end;
    walk_run(face, dots, end, [&](const RunItem& it) {
        if (it.draw) item(it, line.width + it.pen);
    });
}

/// A face draws pre-coloured pages (a colour BMFont, itself or as a fallback).
inline bool face_has_colour(const TextFace& face) {
    for (int i = 0; i < face.count; ++i)
        if ((face.fonts[i]->header.flags & font::kFlagColour) != 0) return true;
    return false;
}

/// Calls on_strip(const LineStrip&) for each strip of `utf8` laid out with `shape` (wrap_width, max_lines; outlines when
/// `outline`), line by line, a line's glyph strip before its outline strip; an empty line has none.
template <typename Fn>
StripScan scan_strips(const TextFace& face, const char* utf8, const TextOptions& shape, bool outline, Fn&& on_strip) {
    StripScan scan;
    scan.colour = face_has_colour(face);
    for_each_text_line(face, utf8, shape, [&](const WrapLine& line, int index) {
        ++scan.lines;
        LineStrip strips[2];
        for (int layer = 0; layer < 2; ++layer) strips[layer].layer = static_cast<std::uint8_t>(layer);
        int x1[2] = {0, 0}, y1[2] = {0, 0};
        for_each_line_piece(face, utf8, line, outline, [&](const GlyphPiece& p) {
            if (p.box) {
                scan.box = true;
                return;
            }
            LineStrip& s = strips[p.layer];
            if (s.pieces == 0) {
                s.x = p.x, s.y = p.y, x1[p.layer] = p.x + p.w, y1[p.layer] = p.y + p.h;
            } else {
                s.x = p.x < s.x ? p.x : s.x;
                s.y = p.y < s.y ? p.y : s.y;
                x1[p.layer] = p.x + p.w > x1[p.layer] ? p.x + p.w : x1[p.layer];
                y1[p.layer] = p.y + p.h > y1[p.layer] ? p.y + p.h : y1[p.layer];
            }
            ++s.pieces;
        });
        const int width = text_line_width(face, line);
        for (int layer = 0; layer < 2; ++layer) {
            LineStrip& s = strips[layer];
            if (s.pieces == 0) continue;
            s.line = index, s.w = x1[layer] - s.x, s.h = y1[layer] - s.y, s.line_width = width;
            ++scan.strips;
            on_strip(static_cast<const LineStrip&>(s));
        }
    });
    return scan;
}

} // namespace nnh::detail
