#pragma once
// The read-ahead ring of a streamed asset (D75, contract nnh/platform/assets.hpp asset_read_ahead()): a few chunks of
// core-given memory that one producer fills with consecutive pieces of the file, ahead of the reads one consumer makes.
// A read the chunks hold is copied from them (Hit); one whose bytes a fill is reading now waits for it (Wait); any other
// read (a seek elsewhere, the ring not filled yet, a read longer than what the ring holds) is a Miss: the consumer reads
// the file itself and re-aims the ring after what it read. The ring starts at the plan's `next`; a looping track's reads
// wrap: past `plan.end` the fills go on at `plan.restart`.
//
// Pure logic, no threads and no system calls: the caller serialises every call (the 3DS holds one lock around them and
// reads the file outside it, between claim() and filled()). Bytes are only ever copied from a chunk filled at the same
// offset after the last re-aim, so a Hit returns exactly what a read of the file returns (a file that doesn't change
// while it is open). Used by the 3DS platform (read_ahead_3ds.cpp, a thread) and the fake platform (inline fills).
// Unit tested in tests/platform_shared/test_read_ahead_ring.cpp.

#include <cstddef>
#include <cstdint>

#include "nnh/platform/assets.hpp"

namespace nnh::platform::shared {

class ReadAheadRing {
public:
    static constexpr int kMaxChunks = 4;
    static constexpr std::size_t kMinChunkBytes = 16; ///< smaller chunks refuse attach() (tests use 16-64 bytes)

    enum class Served : std::uint8_t {
        Hit,  ///< copied from the ring
        Wait, ///< a fill in flight holds (part of) the bytes: wait for filled(), then serve again
        Miss, ///< not here: miss_begin(), read the file, miss_end()
    };

    /// A piece of the file the producer reads into a chunk.
    struct Fill {
        int chunk = -1;
        std::uint64_t offset = 0;
        std::size_t size = 0;
        std::uint8_t* to = nullptr;
        std::uint32_t generation = 0;
    };

    /// Splits `memory` (`bytes`) into `chunks` (2..kMaxChunks) equal chunks, aimed at `plan.next` (the plan as
    /// asset_read_ahead()'s). @return false (nothing kept) for bad arguments.
    bool attach(void* memory, std::size_t bytes, int chunks, const ReadAheadPlan& plan);
    /// Forgets the memory (call only when !busy(): a fill writes into it).
    void detach();
    bool attached() const { return memory_ != nullptr; }
    std::size_t chunk_bytes() const { return chunk_bytes_; }

    // ---- The consumer ------------------------------------------------------------------------------------------
    /// Serves [offset, offset + size). Hit: `read` = bytes copied (fewer only at the file's end); the chunks the read
    /// went past are freed for the producer. Wait and Miss copy nothing.
    Served serve(std::uint64_t offset, void* out, std::size_t size, std::size_t& read);
    /// Before a Miss's own read: drops every chunk (a fill in flight is dropped when it ends) and holds the producer.
    void miss_begin();
    /// After it: aims the ring at `next` (the offset after what was read) and lets the producer go on.
    void miss_end(std::uint64_t next);

    // ---- The producer ------------------------------------------------------------------------------------------
    /// The next piece to read, if a chunk is free and the ring is not held, not stopped and not at the end; one fill at
    /// a time. @return false: nothing to do.
    bool claim(Fill& fill);
    /// The fill's outcome: `got` bytes read (fewer than asked = the file ended there), `ok` false on a read error (the
    /// ring stops until the next miss: the consumer's own read meets the error).
    void filled(const Fill& fill, std::size_t got, bool ok);
    /// True while claim() would give a fill (the consumer wakes the producer then).
    bool can_claim() const;
    /// No more claims (closing); a fill in flight still ends with filled().
    void stop() { stopped_ = true; }
    /// A fill is in flight (its memory must stay).
    bool busy() const { return in_flight_; }

private:
    enum class State : std::uint8_t { Free, Filling, Ready };
    struct Chunk {
        std::uint64_t offset = 0;
        std::size_t size = 0;     ///< asked while Filling, read once Ready
        std::uint32_t seq = 0;    ///< claim order: the stream's order
        std::uint32_t generation = 0;
        State state = State::Free;
        bool at_end = false;      ///< the file ended at offset + size
    };

    bool loops() const { return plan_.end > plan_.restart; }
    /// `at`, or the loop point once a looping track's reads reach the loop's end.
    std::uint64_t wrapped(std::uint64_t at) const { return loops() && at >= plan_.end ? plan_.restart : at; }
    /// The current chunk (Ready or Filling) whose bytes hold `at`, the oldest first; -1 if none.
    int find(std::uint64_t at) const;
    std::uint64_t chunk_end(int c) const { return chunks_[c].offset + chunks_[c].size; }

    std::uint8_t* memory_ = nullptr;
    std::size_t chunk_bytes_ = 0;
    int count_ = 0;
    Chunk chunks_[kMaxChunks];
    ReadAheadPlan plan_{};
    std::uint64_t aim_ = 0;       ///< the offset the next fill reads
    std::uint32_t generation_ = 0;
    std::uint32_t next_seq_ = 0;
    bool held_ = false;
    bool ended_ = false;
    bool stopped_ = false;
    bool in_flight_ = false;
};

} // namespace nnh::platform::shared
