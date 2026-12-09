#pragma once
// Strips on a text cache's pages (spec 039 D68; plan "Pages and packing"): a page holds up to kShelvesPerPage shelves
// stacked from its top; a shelf has one height class (a strip's height rounded up to kHeightClass) and its free columns in
// a SpanAlloc of kSpansPerShelf spans. A strip goes to the first shelf of its class with a free span wide enough, else to
// a new shelf where the page has room left (or an empty shelf tall enough, which takes the class), else to the next page;
// else it fails (the entry then draws with glyphs, FR-7). Pure; never allocates. Tests:
// tests/text_cache/test_strip_packer.cpp.

#include <cstdint>

#include "text_cache/span_alloc.hpp"

namespace nnh::detail {

inline constexpr int kShelvesPerPage = 32;
inline constexpr int kSpansPerShelf = 16;
inline constexpr int kHeightClass = 4;

/// A strip's height class.
constexpr int height_class(int h) { return (h + kHeightClass - 1) / kHeightClass * kHeightClass; }

struct Shelf {
    SpanAlloc columns;
    std::int16_t y = 0;
    std::int16_t height = 0; ///< rows it takes on its page
    std::int16_t cls = 0;    ///< the class of its strips (≤ height)
    std::int16_t strips = 0; ///< live strips on it
};

/// Where a strip went.
struct StripPlace {
    int page = -1;
    int shelf = -1; ///< index in its page
    int x = 0;
    int y = 0;
};

class StripPacker {
public:
    static constexpr int shelf_count(int pages) { return pages * kShelvesPerPage; }
    static constexpr int span_count(int pages) { return pages * kShelvesPerPage * kSpansPerShelf; }

    /// Uses `shelves` (shelf_count) and `spans` (span_count) for `pages` empty pages of `side` × `side`.
    void reset(Shelf* shelves, Span* spans, int pages, int side);
    /// Places a w × h strip. @return false when no page holds it.
    bool place(int w, int h, StripPlace& out);
    /// Gives a placed strip's `w` columns back (the shelf keeps its place on the page).
    void free(const StripPlace& at, int w);

    int pages() const { return pages_; }
    int side() const { return side_; }
    /// Texels on shelves in use (FR-11: page area used).
    std::int64_t area_used() const;

private:
    Shelf* shelves_ = nullptr;
    Span* spans_ = nullptr;
    int pages_ = 0;
    int side_ = 0;
    std::int16_t shelf_used_[16] = {}; ///< shelves opened per page
    std::int16_t top_[16] = {};        ///< first free row per page
};

} // namespace nnh::detail
