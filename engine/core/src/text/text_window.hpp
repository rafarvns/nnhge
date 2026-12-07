#pragma once
// Text drawn in part (spec 036 FR-9, FR-10, D63): a window of wrapped lines and a character limit, both laid out as the
// whole text. The wrapper's lines are walked once; each line gets the index of its first character in the reveal unit
// (code points but '\r' and '\n': spaces dropped at a wrap count, counted in the bytes between two lines). Used by
// draw_text (text_draw.cpp), measure_lines and measure_text (text_measure.cpp). Pure; never allocates.

#include <climits>

#include "nnh/gfx.hpp"
#include "text/text_wrap.hpp"
#include "text/utf8.hpp"

namespace nnh::detail {

/// A window is set: the text is wrapped whole (max_lines ignored) and only some lines are drawn.
constexpr bool has_text_window(const TextOptions& o) { return o.first_line > 0 || o.line_count > 0; }
/// Part of the text is drawn: a window or a character limit.
constexpr bool draws_text_part(const TextOptions& o) { return has_text_window(o) || o.max_chars >= 0; }

/// Which lines and characters a walk covers.
struct TextPart {
    int first = 0;          ///< first line
    int end = INT_MAX;      ///< one past the last line
    int max_chars = -1;     ///< < 0: no limit
    int max_lines = 0;      ///< the wrapper's line limit (0 with a window)
};

/// The part `options` asks to draw.
constexpr TextPart text_part(const TextOptions& o) {
    TextPart p;
    const bool window = has_text_window(o);
    p.first = o.first_line > 0 ? o.first_line : 0;
    p.end = o.line_count > 0 && p.first <= INT_MAX - o.line_count ? p.first + o.line_count : INT_MAX;
    p.max_chars = o.max_chars;
    p.max_lines = window || o.max_lines <= 0 ? 0 : o.max_lines;
    return p;
}

/// The whole text's lines (measure_lines): every line, max_lines unless a window is set, no character limit.
constexpr TextPart text_lines_part(const TextOptions& o) {
    TextPart p;
    p.max_lines = has_text_window(o) || o.max_lines <= 0 ? 0 : o.max_lines;
    return p;
}

/// Calls fn(const WrapLine&, int row, int first_char) for each line of `part`: `row` counts from the part's first line,
/// `first_char` is the line's first character in the text. Stops after the last line or at the character limit.
template <typename Fn>
void for_each_part_line(const TextFace& face, const char* utf8, const TextOptions& options, const TextPart& part, Fn&& fn) {
    int length = 0;
    while (utf8[length] != 0) ++length;
    TextWrapper w(face, utf8, length, options.wrap_width > 0 ? options.wrap_width : 0, part.max_lines);
    WrapLine line;
    int chars = 0, consumed = 0;
    for (int index = 0; index < part.end && w.next(line); ++index) {
        chars += count_reveal_chars(utf8 + consumed, utf8 + line.start); // spaces dropped at the last wrap
        const int first_char = chars;
        chars += line.chars;
        consumed = line.start + line.bytes;
        if (part.max_chars >= 0 && first_char >= part.max_chars) return;
        if (index >= part.first) fn(static_cast<const WrapLine&>(line), index - part.first, first_char);
    }
}

} // namespace nnh::detail
