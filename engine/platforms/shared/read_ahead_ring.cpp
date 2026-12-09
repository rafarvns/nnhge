#include "read_ahead_ring.hpp"

#include <cstring>

namespace nnh::platform::shared {

bool ReadAheadRing::attach(void* memory, std::size_t bytes, int chunks, const ReadAheadPlan& plan) {
    *this = ReadAheadRing{};
    if (memory == nullptr || chunks < 2 || chunks > kMaxChunks) return false;
    const std::size_t each = bytes / static_cast<std::size_t>(chunks);
    if (each < kMinChunkBytes) return false;
    memory_ = static_cast<std::uint8_t*>(memory);
    chunk_bytes_ = each;
    count_ = chunks;
    plan_ = plan;
    aim_ = wrapped(plan.next);
    return true;
}

void ReadAheadRing::detach() { *this = ReadAheadRing{}; }

int ReadAheadRing::find(std::uint64_t at) const {
    int best = -1;
    for (int c = 0; c < count_; ++c) {
        const Chunk& k = chunks_[c];
        if (k.state == State::Free || k.generation != generation_) continue;
        if (at < k.offset || at >= chunk_end(c)) continue;
        if (best < 0 || k.seq < chunks_[best].seq) best = c; // a small looping file may hold an offset twice
    }
    return best;
}

ReadAheadRing::Served ReadAheadRing::serve(std::uint64_t offset, void* out, std::size_t size, std::size_t& read) {
    read = 0;
    if (memory_ == nullptr) return Served::Miss;
    if (size == 0) return Served::Hit;
    if (size > static_cast<std::size_t>(count_) * chunk_bytes_) return Served::Miss; // longer than the ring
    // First the chunks that cover the range (none may be still filling), then the copy.
    int used[kMaxChunks];
    int count = 0;
    std::uint64_t at = offset;
    const std::uint64_t end = offset + size;
    while (at < end) {
        const int c = find(at);
        if (c < 0) return Served::Miss; // (a read past the file's end stops below, at the chunk the file ended in)
        if (chunks_[c].state == State::Filling) return Served::Wait;
        if (count == count_) return Served::Miss; // a small looping file: more pieces than chunks
        used[count++] = c;
        const std::uint64_t stop = chunk_end(c);
        at = stop < end ? stop : end;
        if (chunks_[c].at_end && at == stop) break; // the file's end
    }
    auto* to = static_cast<std::uint8_t*>(out);
    std::uint64_t from = offset;
    for (int i = 0; i < count; ++i) {
        const Chunk& k = chunks_[used[i]];
        const std::uint64_t stop = chunk_end(used[i]) < at ? chunk_end(used[i]) : at;
        const auto n = static_cast<std::size_t>(stop - from);
        std::memcpy(to, memory_ + static_cast<std::size_t>(used[i]) * chunk_bytes_ + (from - k.offset), n);
        to += n;
        from = stop;
    }
    read = static_cast<std::size_t>(at - offset);
    // The chunks the stream went past: those filled before the last one used, and that one when read to its end.
    const Chunk& last = chunks_[used[count - 1]];
    const std::uint32_t last_seq = last.seq;
    const bool last_done = at == chunk_end(used[count - 1]);
    for (int c = 0; c < count_; ++c) {
        Chunk& k = chunks_[c];
        if (k.state != State::Ready || k.generation != generation_) continue;
        if (k.seq < last_seq || (k.seq == last_seq && last_done)) k.state = State::Free;
    }
    return Served::Hit;
}

void ReadAheadRing::miss_begin() {
    ++generation_;
    for (int c = 0; c < count_; ++c) {
        if (chunks_[c].state == State::Ready) chunks_[c].state = State::Free;
    }
    held_ = true;
    ended_ = false;
}

void ReadAheadRing::miss_end(std::uint64_t next) {
    aim_ = wrapped(next);
    held_ = false;
}

bool ReadAheadRing::can_claim() const {
    if (memory_ == nullptr || held_ || ended_ || stopped_ || in_flight_) return false;
    for (int c = 0; c < count_; ++c) {
        if (chunks_[c].state == State::Free) return true;
    }
    return false;
}

bool ReadAheadRing::claim(Fill& fill) {
    if (!can_claim()) return false;
    int c = 0;
    while (chunks_[c].state != State::Free) ++c;
    std::size_t size = chunk_bytes_;
    if (loops() && aim_ < plan_.end && plan_.end - aim_ < size) size = static_cast<std::size_t>(plan_.end - aim_);
    Chunk& k = chunks_[c];
    k = Chunk{aim_, size, next_seq_++, generation_, State::Filling, false};
    fill = Fill{c, aim_, size, memory_ + static_cast<std::size_t>(c) * chunk_bytes_, generation_};
    aim_ += size;
    if (loops() && aim_ >= plan_.end && fill.offset < plan_.end) aim_ = plan_.restart;
    in_flight_ = true;
    return true;
}

void ReadAheadRing::filled(const Fill& fill, std::size_t got, bool ok) {
    if (fill.chunk < 0 || fill.chunk >= count_) return;
    in_flight_ = false;
    Chunk& k = chunks_[fill.chunk];
    if (fill.generation != generation_) { // re-aimed meanwhile: these bytes are not where the stream goes now
        k.state = State::Free;
        return;
    }
    if (!ok) { // the consumer's own read will meet the error
        k.state = State::Free;
        ended_ = true;
        return;
    }
    if (got > fill.size) got = fill.size;
    k.size = got;
    k.at_end = got < fill.size;
    k.state = got > 0 ? State::Ready : State::Free;
    if (!k.at_end) return;
    // The file ended: a looping track goes on at its loop point (unless that is where the file ended), else stop.
    if (loops() && fill.offset != plan_.restart) aim_ = plan_.restart;
    else ended_ = true;
}

} // namespace nnh::platform::shared
