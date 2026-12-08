#pragma once
// Free spans of a line of units (spec 039 D68; plan "Pages and packing"): a shelf's columns, or a cache's text bytes. The
// free spans are kept sorted in caller-provided storage; alloc is first fit, free merges with both neighbours. A free that
// would need one span more than the storage holds keeps the smaller gap lost (counted) until every unit is free again,
// when the whole line becomes one span. Pure; never allocates. Tests: tests/text_cache/test_span_alloc.cpp.

#include <cstdint>

namespace nnh::detail {

struct Span {
    std::int32_t offset = 0;
    std::int32_t length = 0;
};

class SpanAlloc {
public:
    /// Uses `storage` (`capacity` ≥ 1 spans) for a line of `total` free units.
    void reset(Span* storage, int capacity, int total);
    /// The offset of `size` (> 0) units, the first free span that holds them; −1 when none does.
    int alloc(int size);
    /// Gives back `size` units at `offset` (allocated earlier).
    void free(int offset, int size);

    int used() const { return used_; }
    int total() const { return total_; }
    int lost() const { return lost_; }             ///< units in gaps the spans couldn't keep
    int lost_frees() const { return lost_frees_; } ///< frees that lost a gap since the last reset
    int span_count() const { return count_; }

private:
    void insert(int at, Span span);
    void erase(int at);
    void lose(int length);

    Span* spans_ = nullptr;
    int capacity_ = 0;
    int count_ = 0;
    int total_ = 0;
    int used_ = 0;
    int lost_ = 0;
    int lost_frees_ = 0;
};

} // namespace nnh::detail
