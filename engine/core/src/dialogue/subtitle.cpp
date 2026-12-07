// The ready subtitle (spec 036 FR-12, Q5): a queue's shown line as pages in a box, through the public gfx calls only. The
// speaker takes the box's first line; the text's lines are cut into pages of the rows left; the page shown is the one
// that holds the last visible character (so it turns by itself as the text comes in, as the first game's box did); a
// "more" mark when that page shows whole and more pages follow. Stateless; a stack array of lines, no allocation.

#include "nnh/assert.hpp"
#include "nnh/dialogue.hpp"

namespace nnh {
namespace {

constexpr int kMaxSubtitleLines = 32;

float aligned_x(const Rect& box, TextAlign align) {
    if (align == TextAlign::Center) return box.x + static_cast<float>(static_cast<int>(box.w) / 2);
    return align == TextAlign::Right ? box.x + box.w : box.x;
}

} // namespace

void dialogue::draw_subtitle(Screen screen, Rect box, const DialogueQueue& queue, const SubtitleStyle& style) {
    if (!queue.showing()) return;
    TextOptions o = style.text;
    if (o.wrap_width <= 0) o.wrap_width = static_cast<int>(box.w);
    o.first_line = o.line_count = 0;
    o.max_chars = -1;
    const int scale = o.scale < 1 ? 1 : (o.scale > 8 ? 8 : o.scale);
    const int line_height = gfx::font_metrics(o.font).line_height * scale;
    float y = box.y;
    const char* speaker = queue.speaker();
    if (style.show_speaker && speaker[0] != 0) {
        TextOptions s = o;
        s.color = style.speaker_color;
        s.max_lines = 1;
        gfx::draw_text(screen, {aligned_x(box, o.align), y}, speaker, s);
        y += static_cast<float>(line_height);
    }
    const int room = static_cast<int>(box.y + box.h - y) / (line_height > 0 ? line_height : 1);
    const int rows = room > 0 ? room : 1;
    TextLine lines[kMaxSubtitleLines];
    const char* text = queue.text();
    const int count = gfx::measure_lines(text, o, lines, kMaxSubtitleLines);
    NNH_ASSERT(count <= kMaxSubtitleLines, "draw_subtitle: a line of %d wrapped lines (at most %d)", count,
               kMaxSubtitleLines);
    const int n = count < kMaxSubtitleLines ? count : kMaxSubtitleLines;
    if (n == 0) return;
    const int visible = queue.visible_chars();
    int holder = 0; // the line of the last visible character
    while (holder + 1 < n && lines[holder + 1].first_char <= visible - 1) ++holder;
    const int first = holder / rows * rows;
    o.first_line = first;
    o.line_count = rows;
    o.max_lines = 0;
    o.max_chars = visible;
    gfx::draw_text(screen, {aligned_x(box, o.align), y}, text, o);
    const int last = first + rows - 1 < n - 1 ? first + rows - 1 : n - 1;
    const bool page_whole = visible >= lines[last].first_char + lines[last].chars;
    if (style.more_mark && page_whole && first + rows < n) {
        const float m = static_cast<float>(scale * 4);
        gfx::fill_rect(screen, {box.x + box.w - m, box.y + box.h - m, m, m}, style.more_color,
                       {.layer = o.layer, .ignore_camera = o.ignore_camera});
    }
}

} // namespace nnh
