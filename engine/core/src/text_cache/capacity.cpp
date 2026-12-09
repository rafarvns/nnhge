// The capacity replay (capacity.hpp): StripPacker's placement without frees — a shelf's free columns are its right end.

#include "text_cache/capacity.hpp"

namespace nnh::detail {

bool CapacityReplay::place(Page& page, int w, int cls) const {
    for (int s = 0; s < page.count; ++s) {
        Shelf& shelf = page.shelves[s];
        if (shelf.cls != cls || shelf.x + w > side_) continue;
        shelf.x = static_cast<std::int16_t>(shelf.x + w);
        return true;
    }
    if (page.count == kShelvesPerPage || page.top + cls > side_) return false;
    page.shelves[page.count++] = Shelf{static_cast<std::int16_t>(cls), static_cast<std::int16_t>(w)};
    page.top += cls;
    return true;
}

void CapacityReplay::add(int w, int h) {
    if (more_ || w <= 0 || h <= 0) return;
    if (w > side_ || h > side_) {
        more_ = true;
        return;
    }
    const int cls = height_class(h);
    int p = 0;
    while (p < kMaxCachePages && !place(pages_[p], w, cls)) ++p;
    if (p == kMaxCachePages) {
        more_ = true;
        return;
    }
    used_ = p + 1 > used_ ? p + 1 : used_;
}

int needed_pages(const StripSize* sizes, int count, int side) {
    CapacityReplay replay(side);
    for (int i = 0; i < count; ++i) replay.add(sizes[i].w, sizes[i].h);
    return replay.pages();
}

} // namespace nnh::detail
