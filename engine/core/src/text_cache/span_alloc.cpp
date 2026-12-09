// Free spans of a line of units (span_alloc.hpp).

#include "text_cache/span_alloc.hpp"

namespace nnh::detail {

void SpanAlloc::reset(Span* storage, int capacity, int total) {
    spans_ = storage;
    capacity_ = capacity;
    total_ = total;
    used_ = lost_ = lost_frees_ = 0;
    count_ = total > 0 && capacity > 0 ? 1 : 0;
    if (count_ == 1) spans_[0] = Span{0, total};
}

int SpanAlloc::alloc(int size) {
    if (size <= 0) return -1;
    for (int i = 0; i < count_; ++i) {
        Span& s = spans_[i];
        if (s.length < size) continue;
        const int at = s.offset;
        s.offset += size;
        s.length -= size;
        if (s.length == 0) erase(i);
        used_ += size;
        return at;
    }
    return -1;
}

void SpanAlloc::free(int offset, int size) {
    if (size <= 0) return;
    used_ -= size;
    if (used_ <= 0) { // everything free again: lost gaps come back
        reset(spans_, capacity_, total_);
        return;
    }
    int at = 0;
    while (at < count_ && spans_[at].offset < offset) ++at;
    const bool left = at > 0 && spans_[at - 1].offset + spans_[at - 1].length == offset;
    const bool right = at < count_ && offset + size == spans_[at].offset;
    if (left && right) {
        spans_[at - 1].length += size + spans_[at].length;
        erase(at);
    } else if (left) {
        spans_[at - 1].length += size;
    } else if (right) {
        spans_[at].offset = offset;
        spans_[at].length += size;
    } else if (count_ < capacity_) {
        insert(at, Span{offset, size});
    } else { // one span too many: the smaller gap is lost until everything is free
        int smallest = 0;
        for (int i = 1; i < count_; ++i)
            if (spans_[i].length < spans_[smallest].length) smallest = i;
        if (spans_[smallest].length >= size) {
            lose(size);
            return;
        }
        lose(spans_[smallest].length);
        erase(smallest);
        at = 0;
        while (at < count_ && spans_[at].offset < offset) ++at;
        insert(at, Span{offset, size});
    }
}

void SpanAlloc::insert(int at, Span span) {
    for (int i = count_; i > at; --i) spans_[i] = spans_[i - 1];
    spans_[at] = span;
    ++count_;
}

void SpanAlloc::erase(int at) {
    for (int i = at; i + 1 < count_; ++i) spans_[i] = spans_[i + 1];
    --count_;
}

void SpanAlloc::lose(int length) {
    lost_ += length;
    ++lost_frees_;
}

} // namespace nnh::detail
