// The queue's copied texts (text_ring.hpp).

#include "dialogue/text_ring.hpp"

#include <cstring>

namespace nnh::detail {

const char* TextRing::push(const char* utf8) {
    const int n = static_cast<int>(std::strlen(utf8)) + 1;
    int at = -1;
    if (count_ == 0) {
        head_ = tail_ = 0;
        mark_ = capacity_;
    }
    const bool wrapped = mark_ != capacity_;
    if (!wrapped) {
        if (tail_ + n <= capacity_) {
            at = tail_;
        } else if (n <= head_) { // the rest of the ring is too short: start again at its start
            mark_ = tail_;
            at = 0;
        }
    } else if (tail_ + n <= head_) {
        at = tail_;
    }
    if (at < 0) return nullptr;
    std::memmove(bytes_ + at, utf8, static_cast<std::size_t>(n)); // memmove: the text may be a copy being dropped
    tail_ = at + n;
    ++count_;
    return bytes_ + at;
}

void TextRing::pop(const char* copy) {
    if (count_ == 0 || copy != bytes_ + head_) return;
    head_ += static_cast<int>(std::strlen(copy)) + 1;
    if (--count_ == 0) {
        clear();
        return;
    }
    if (head_ >= mark_) { // the copies before the wrap are gone
        head_ = 0;
        mark_ = capacity_;
    }
}

void TextRing::drop_newest(const char* copy) {
    if (count_ == 0 || copy == nullptr) return;
    const int at = static_cast<int>(copy - bytes_);
    if (--count_ == 0) {
        clear();
        return;
    }
    if (at == 0 && mark_ != capacity_) { // the copy had wrapped to the start: the ring is as before it
        tail_ = mark_;
        mark_ = capacity_;
    } else {
        tail_ = at;
    }
}

void TextRing::clear() {
    head_ = tail_ = count_ = 0;
    mark_ = capacity_;
}

int TextRing::used() const {
    if (count_ == 0) return 0;
    return mark_ != capacity_ ? (mark_ - head_) + tail_ : tail_ - head_;
}

} // namespace nnh::detail
