#pragma once
// The queue's copied texts (spec 036 FR-1, constitution X): a FIFO byte ring over the block's text bytes. Copies are
// freed in the order they were made (a line's text, then its speaker, line after line). A copy is contiguous: one that
// would cross the end starts at the ring's start when there is room before the oldest; one that doesn't fit is refused
// and nothing changes. Pure; never allocates. Tests: tests/dialogue/test_text_ring.cpp.

namespace nnh::detail {

class TextRing {
public:
    TextRing() = default;
    TextRing(char* bytes, int capacity) : bytes_(bytes), capacity_(capacity), mark_(capacity) {}

    /// Copies `utf8` and its NUL. @return the copy, or null when it doesn't fit (nothing changes).
    const char* push(const char* utf8);
    /// Frees the oldest copy (which must be `copy`, as push() returned it).
    void pop(const char* copy);
    /// Takes back the newest copy (which must be `copy`): a line whose speaker didn't fit after its text.
    void drop_newest(const char* copy);
    void clear();
    int count() const { return count_; }
    int used() const;

private:
    char* bytes_ = nullptr;
    int capacity_ = 0;
    int head_ = 0;  ///< the oldest copy
    int tail_ = 0;  ///< where the next copy goes
    int mark_ = 0;  ///< the end of the data before the ring wrapped (capacity_ when it hasn't)
    int count_ = 0;
};

} // namespace nnh::detail
