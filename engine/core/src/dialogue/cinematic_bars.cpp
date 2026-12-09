// The cinematic mode's bars (spec 036 FR-13, Q6): two opaque rectangles from a screen's top and bottom edges, their
// height the eased progress × bar_height rounded to whole pixels; drawn with gfx::fill_rect on the mode's layer (13 by
// default: under a UI on 14 and a transition on 15), in screen pixels.

#include "nnh/dialogue.hpp"

namespace nnh {

cinematic::Bars cinematic::bar_rects(Screen screen, float progress, int height) {
    const float p = progress > 0.0f ? (progress < 1.0f ? progress : 1.0f) : 0.0f; // also NaN → 0
    const int h = height > 0 ? height : 0;
    int px = static_cast<int>(p * static_cast<float>(h) + 0.5f);
    px = px > h ? h : px;
    const auto w = static_cast<float>(screen_width(screen));
    const auto bottom = static_cast<float>(screen_height(screen) - px);
    return {{0.0f, 0.0f, w, static_cast<float>(px)}, {0.0f, bottom, w, static_cast<float>(px)}};
}

void Cinematic::draw() const {
    const float p = progress();
    if (p <= 0.0f || options_.bar_height <= 0) return;
    const ShapeOptions shape{.layer = options_.layer, .ignore_camera = true};
    for (Screen screen : {Screen::Top, Screen::Bottom}) {
        if (screen == Screen::Bottom && !options_.bottom) break;
        const cinematic::Bars bars = cinematic::bar_rects(screen, p, options_.bar_height);
        if (bars.top.h <= 0.0f) return;
        gfx::fill_rect(screen, bars.top, options_.color, shape);
        gfx::fill_rect(screen, bars.bottom, options_.color, shape);
    }
}

} // namespace nnh
