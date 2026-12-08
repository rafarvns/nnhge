// Strips on a text cache's pages (strip_packer.hpp).

#include "text_cache/strip_packer.hpp"

namespace nnh::detail {

void StripPacker::reset(Shelf* shelves, Span* spans, int pages, int side) {
    shelves_ = shelves;
    spans_ = spans;
    pages_ = pages > 16 ? 16 : pages;
    side_ = side;
    for (int p = 0; p < 16; ++p) shelf_used_[p] = top_[p] = 0;
    for (int i = 0; i < shelf_count(pages_); ++i) shelves_[i] = Shelf{};
}

bool StripPacker::place(int w, int h, StripPlace& out) {
    if (w <= 0 || h <= 0 || w > side_ || h > side_) return false;
    const int cls = height_class(h);
    for (int p = 0; p < pages_; ++p) {
        Shelf* page = shelves_ + p * kShelvesPerPage;
        for (int s = 0; s < shelf_used_[p]; ++s) { // a shelf of its class, or an empty one tall enough
            Shelf& shelf = page[s];
            const bool fits = shelf.cls == cls || (shelf.strips == 0 && cls <= shelf.height);
            if (!fits) continue;
            const int x = shelf.columns.alloc(w);
            if (x < 0) continue;
            shelf.cls = static_cast<std::int16_t>(cls);
            ++shelf.strips;
            out = StripPlace{p, s, x, shelf.y};
            return true;
        }
        if (shelf_used_[p] < kShelvesPerPage && top_[p] + cls <= side_) { // a new shelf
            const int s = shelf_used_[p]++;
            Shelf& shelf = page[s];
            shelf.columns.reset(spans_ + (p * kShelvesPerPage + s) * kSpansPerShelf, kSpansPerShelf, side_);
            shelf.y = top_[p];
            shelf.height = shelf.cls = static_cast<std::int16_t>(cls);
            top_[p] = static_cast<std::int16_t>(top_[p] + cls);
            shelf.strips = 1;
            out = StripPlace{p, s, shelf.columns.alloc(w), shelf.y};
            return true;
        }
    }
    return false;
}

void StripPacker::free(const StripPlace& at, int w) {
    if (at.page < 0 || at.page >= pages_ || at.shelf < 0 || at.shelf >= shelf_used_[at.page]) return;
    Shelf& shelf = shelves_[at.page * kShelvesPerPage + at.shelf];
    shelf.columns.free(at.x, w);
    if (shelf.strips > 0) --shelf.strips;
}

std::int64_t StripPacker::area_used() const {
    std::int64_t area = 0;
    for (int p = 0; p < pages_; ++p)
        for (int s = 0; s < shelf_used_[p]; ++s) {
            const Shelf& shelf = shelves_[p * kShelvesPerPage + s];
            area += static_cast<std::int64_t>(shelf.columns.used()) * shelf.cls;
        }
    return area;
}

} // namespace nnh::detail
