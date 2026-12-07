// Ui::set_reveal_chars (spec 036 FR-11, D63): a reveal in the text's own unit (code points but '\r' and '\n', spaces
// dropped at a wrap counted), turned into the drawn cells set_reveal() keeps, through the label's lines as draw_label
// wraps them. In its own file: linked only by games that call it.

#include <cstring>

#include "text/text_wrap.hpp"
#include "text/utf8.hpp"
#include "ui/ui_block.hpp"
#include "ui/ui_parts.hpp"
#include "ui/ui_text_seam.hpp"

namespace nnh {
namespace {

/// Drawn cells of the first `chars` characters of label `s` in its current layout.
int cells_of_chars(detail::UiBlock& b, int s, int chars) {
    detail::layout_if_dirty(b);
    const detail::UiLabelData& l = b.cold[s].data.label;
    const char* text = detail::text_of(b, s);
    const UiTextLook& look = detail::style_of(b, s).text;
    const detail::TextFace face = detail::seam_face(b, look);
    const int w = detail::content_rect(b, s).w;
    const int cell = detail::seam_cell(look);
    // the wrap width draw_label uses: whole cells of the built-in font, else the content's pixels (at least one)
    const int wrap = (l.bits & 1) == 0 ? 0 : (face.builtin() ? (w / cell > 0 ? w / cell : 1) * cell : (w > 0 ? w : 1));
    detail::TextWrapper wrapper(face, text, static_cast<int>(std::strlen(text)), wrap, l.max_lines);
    detail::WrapLine line;
    int cells = 0, at = 0, consumed = 0;
    while (wrapper.next(line)) {
        at += detail::count_reveal_chars(text + consumed, text + line.start);
        const int left = chars - at;
        if (left <= 0) break;
        cells += left < line.chars ? left : line.chars;
        at += line.chars;
        consumed = line.start + line.bytes;
    }
    return cells;
}

} // namespace

void Ui::set_reveal_chars(UiWidget w, int chars) {
    if (block_ == nullptr) return;
    const int s = detail::slot_of(*block_, w);
    if (s < 0 || detail::kind_of(*block_, s) != UiKind::Label) {
        NNH_UI_MISUSE(*block_, "Ui::set_reveal_chars: a label");
        return;
    }
    set_reveal(w, chars <= 0 ? 0 : cells_of_chars(*block_, s, chars));
}

} // namespace nnh
