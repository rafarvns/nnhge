// The read-ahead ring (D75, engine/platforms/shared/read_ahead_ring.hpp): the 3DS's thread and the fake platform fill
// it; these tests play both sides by hand. A "file" is kFile bytes of a pattern; fill() plays the producer reading it.

#include <cstdint>
#include <cstring>

#include "read_ahead_ring.hpp"
#include "test.hpp"

namespace {

using nnh::platform::ReadAheadPlan;
using nnh::platform::shared::ReadAheadRing;
using Served = ReadAheadRing::Served;

constexpr std::size_t kFile = 1000;
constexpr std::size_t kChunk = 64;

std::uint8_t byte_at(std::uint64_t i) { return static_cast<std::uint8_t>((i * 131u + (i >> 7)) & 0xFF); }

/// What reading the file returns.
std::size_t direct(std::uint64_t offset, std::uint8_t* out, std::size_t size, std::size_t file = kFile) {
    if (offset >= file) return 0;
    const std::size_t n = size < file - offset ? size : static_cast<std::size_t>(file - offset);
    for (std::size_t i = 0; i < n; ++i) out[i] = byte_at(offset + i);
    return n;
}

struct Rig {
    alignas(16) std::uint8_t memory[ReadAheadRing::kMaxChunks * kChunk];
    ReadAheadRing ring;
    std::size_t file = kFile;

    explicit Rig(ReadAheadPlan loop = {}, int chunks = 2) { CHECK(ring.attach(memory, chunks * kChunk, chunks, loop)); }

    /// The producer: claims and completes one fill. @return its offset, or -1 when there was nothing to claim.
    long long fill_one(bool ok = true) {
        ReadAheadRing::Fill f;
        if (!ring.claim(f)) return -1;
        const std::size_t got = direct(f.offset, f.to, f.size, file);
        ring.filled(f, got, ok);
        return static_cast<long long>(f.offset);
    }
    void fill_all() {
        while (fill_one() >= 0) {}
    }
    /// The consumer, as the platforms do it: a miss reads the file and re-aims.
    Served read(std::uint64_t offset, std::size_t size, std::size_t& got) {
        std::uint8_t out[512];
        const Served s = ring.serve(offset, out, size, got);
        if (s == Served::Miss) {
            ring.miss_begin();
            got = direct(offset, out, size, file);
            ring.miss_end(offset + got);
        }
        std::uint8_t want[512];
        const std::size_t n = direct(offset, want, size, file);
        if (s != Served::Wait) {
            CHECK(got == n);
            CHECK(std::memcmp(out, want, n) == 0);
        }
        return s;
    }
};

} // namespace

NNH_TEST(read_ahead_ring_refuses_bad_memory) {
    ReadAheadRing ring;
    std::uint8_t memory[256];
    CHECK(!ring.attach(nullptr, 256, 2, {}));
    CHECK(!ring.attach(memory, 256, 1, {}));
    CHECK(!ring.attach(memory, 256, ReadAheadRing::kMaxChunks + 1, {}));
    CHECK(!ring.attach(memory, 2 * ReadAheadRing::kMinChunkBytes - 1, 2, {}));
    CHECK(!ring.attached());
    CHECK(ring.attach(memory, 256, 4, {}));
    CHECK(ring.attached() && ring.chunk_bytes() == 64);
}

NNH_TEST(read_ahead_ring_starts_at_the_plan_s_next_read) {
    Rig rig(ReadAheadPlan{.next = 200});
    CHECK(rig.ring.can_claim());
    CHECK(rig.fill_one() == 200);
    CHECK(rig.fill_one() == 264);
    std::size_t got = 0;
    CHECK(rig.read(200, 100, got) == Served::Hit);
}

NNH_TEST(read_ahead_ring_starts_a_plan_past_its_loop_at_the_loop_point) {
    Rig rig(ReadAheadPlan{.next = 100, .end = 100, .restart = 30});
    CHECK(rig.fill_one() == 30);
}

NNH_TEST(read_ahead_ring_serves_reads_that_go_on_after_a_miss) {
    Rig rig;
    std::size_t got = 0;
    CHECK(rig.read(0, 10, got) == Served::Miss);
    CHECK(rig.fill_one() == 10); // aimed after the miss's bytes
    CHECK(rig.fill_one() == 10 + 64);
    CHECK(rig.fill_one() == -1); // both chunks full
    CHECK(rig.read(10, 30, got) == Served::Hit && got == 30);
    CHECK(rig.fill_one() == -1); // the first chunk is still being read
    CHECK(rig.read(40, 50, got) == Served::Hit && got == 50); // across both chunks
    CHECK(rig.fill_one() == 10 + 128); // the first chunk was read past: free again
    CHECK(rig.read(90, 48, got) == Served::Hit && got == 48);
    CHECK(rig.fill_one() == 10 + 192);
}

NNH_TEST(read_ahead_ring_frees_a_chunk_only_when_read_to_its_end) {
    Rig rig;
    std::size_t got = 0;
    rig.read(0, 10, got);
    rig.fill_all();
    CHECK(rig.read(10, 63, got) == Served::Hit);
    CHECK(rig.fill_one() == -1); // one byte of the first chunk left
    CHECK(rig.read(73, 1, got) == Served::Hit);
    CHECK(rig.fill_one() == 138);
}

NNH_TEST(read_ahead_ring_misses_a_seek_and_aims_after_it) {
    Rig rig;
    std::size_t got = 0;
    rig.read(0, 10, got);
    rig.fill_all();
    CHECK(rig.read(500, 20, got) == Served::Miss);
    CHECK(rig.fill_one() == 520);
    CHECK(rig.read(520, 40, got) == Served::Hit);
    CHECK(rig.read(5, 5, got) == Served::Miss); // backwards: a miss too
}

NNH_TEST(read_ahead_ring_misses_a_read_longer_than_the_ring) {
    Rig rig;
    std::size_t got = 0;
    rig.read(0, 10, got);
    rig.fill_all();
    CHECK(rig.read(10, 129, got) == Served::Miss);
    CHECK(rig.fill_one() == 139);
}

NNH_TEST(read_ahead_ring_makes_a_read_wait_for_the_fill_holding_its_bytes) {
    Rig rig;
    std::size_t got = 0;
    rig.read(0, 10, got);
    ReadAheadRing::Fill f;
    CHECK(rig.ring.claim(f) && f.offset == 10);
    CHECK(rig.ring.busy());
    CHECK(!rig.ring.can_claim()); // one fill at a time
    CHECK(rig.read(20, 10, got) == Served::Wait);
    rig.ring.filled(f, direct(f.offset, f.to, f.size), true);
    CHECK(!rig.ring.busy());
    CHECK(rig.read(20, 10, got) == Served::Hit);
}

NNH_TEST(read_ahead_ring_drops_a_fill_a_miss_overtook) {
    Rig rig;
    std::size_t got = 0;
    rig.read(0, 10, got);
    ReadAheadRing::Fill f;
    CHECK(rig.ring.claim(f) && f.offset == 10);
    CHECK(rig.read(300, 10, got) == Served::Miss); // re-aimed while the fill was in flight
    rig.ring.filled(f, direct(f.offset, f.to, f.size), true);
    CHECK(rig.read(10, 10, got) == Served::Miss); // its bytes were dropped
    CHECK(rig.fill_one() == 20);
}

NNH_TEST(read_ahead_ring_waits_for_no_fill_from_before_a_miss) {
    Rig rig;
    std::size_t got = 0;
    rig.read(0, 10, got);
    ReadAheadRing::Fill f;
    CHECK(rig.ring.claim(f));
    rig.ring.miss_begin(); // a read of the same bytes on the main thread
    CHECK(rig.fill_one() == -1); // held until it is done
    rig.ring.miss_end(20);
    CHECK(rig.read(20, 5, got) == Served::Miss); // the old fill is no longer the stream's: no wait on it
    rig.ring.filled(f, direct(f.offset, f.to, f.size), true);
}

NNH_TEST(read_ahead_ring_stops_at_the_file_s_end) {
    Rig rig;
    rig.file = 150;
    std::size_t got = 0;
    rig.read(0, 10, got);
    CHECK(rig.fill_one() == 10);
    CHECK(rig.fill_one() == 74); // 64 bytes of the 76 left: full
    CHECK(rig.read(10, 64, got) == Served::Hit);
    CHECK(rig.fill_one() == 138); // 12 bytes: the file ended
    CHECK(rig.read(74, 64, got) == Served::Hit);
    CHECK(rig.fill_one() == -1);
    CHECK(rig.read(140, 100, got) == Served::Hit && got == 10); // fewer only at the end
}

NNH_TEST(read_ahead_ring_wraps_at_a_loop) {
    Rig rig(ReadAheadPlan{.end = 100, .restart = 30});
    std::size_t got = 0;
    rig.read(0, 50, got);
    CHECK(rig.fill_one() == 50); // 50 bytes up to the loop's end
    CHECK(rig.fill_one() == 30); // then the loop point
    CHECK(rig.read(50, 50, got) == Served::Hit);
    CHECK(rig.read(30, 40, got) == Served::Hit); // the loop's first read: no wait on the card
    CHECK(rig.fill_one() == 94); // the 6 bytes left before the loop's end, in the chunk read past
    CHECK(rig.read(70, 30, got) == Served::Hit);
}

NNH_TEST(read_ahead_ring_aims_a_miss_at_the_loop_s_end_at_its_restart) {
    Rig rig(ReadAheadPlan{.end = 100, .restart = 30});
    std::size_t got = 0;
    rig.read(90, 10, got);
    CHECK(rig.fill_one() == 30);
}

NNH_TEST(read_ahead_ring_wraps_when_a_loop_ends_past_the_file) {
    Rig rig(ReadAheadPlan{.end = 5000, .restart = 30});
    rig.file = 120;
    std::size_t got = 0;
    rig.read(0, 100, got);
    CHECK(rig.fill_one() == 100); // 20 bytes: the file ended before the loop's end
    CHECK(rig.fill_one() == 30);
    CHECK(rig.read(100, 50, got) == Served::Hit && got == 20);
    CHECK(rig.read(30, 50, got) == Served::Hit);
}

NNH_TEST(read_ahead_ring_stops_after_a_failed_fill_until_the_next_miss) {
    Rig rig;
    std::size_t got = 0;
    rig.read(0, 10, got);
    CHECK(rig.fill_one(false) == 10);
    CHECK(rig.fill_one() == -1);
    CHECK(rig.read(10, 10, got) == Served::Miss); // the consumer meets the error itself
    CHECK(rig.fill_one() == 20);
}

NNH_TEST(read_ahead_ring_closes_only_once_its_fill_ended) {
    Rig rig;
    std::size_t got = 0;
    rig.read(0, 10, got);
    ReadAheadRing::Fill f;
    CHECK(rig.ring.claim(f));
    rig.ring.stop();
    CHECK(rig.ring.busy()); // the platform waits here before core's memory goes
    rig.ring.filled(f, direct(f.offset, f.to, f.size), true);
    CHECK(!rig.ring.busy());
    CHECK(!rig.ring.can_claim());
    rig.ring.detach();
    CHECK(!rig.ring.attached());
    CHECK(rig.read(10, 10, got) == Served::Miss);
}

NNH_TEST(read_ahead_ring_serves_an_empty_read) {
    Rig rig;
    std::size_t got = 1;
    std::uint8_t out[1];
    CHECK(rig.ring.serve(400, out, 0, got) == Served::Hit && got == 0);
}

NNH_TEST(read_ahead_ring_claims_nothing_during_a_miss) {
    Rig r;
    r.ring.miss_begin(); // the consumer reads the file now: the producer must not read ahead of an aim not set yet
    CHECK(!r.ring.can_claim());
    CHECK(r.fill_one() == -1);
    r.ring.miss_end(300);
    CHECK(r.fill_one() == 300);
}

NNH_TEST(read_ahead_ring_frees_a_chunk_filled_before_a_re_aim) {
    Rig r; // two chunks
    ReadAheadRing::Fill f;
    CHECK(r.ring.claim(f));
    r.ring.miss_begin(); // a seek while the fill reads
    r.ring.miss_end(500);
    r.ring.filled(f, direct(f.offset, f.to, f.size), true); // stale: its chunk is free again
    CHECK(r.fill_one() == 500);
    CHECK(r.fill_one() == 500 + static_cast<long long>(kChunk)); // both chunks serve the new aim
    std::size_t got = 0;
    CHECK(r.read(500, 2 * kChunk, got) == Served::Hit);
}

NNH_TEST(read_ahead_ring_serves_a_small_looping_file_in_the_order_filled) {
    // 80 bytes that loop whole: four chunks hold [0,64) [64,80) [0,64) [64,80); reads go through them in that order.
    Rig r{ReadAheadPlan{0, 80, 0}, 4};
    r.file = 80;
    r.fill_all();
    std::size_t got = 0;
    CHECK(r.read(0, 32, got) == Served::Hit);
    CHECK(r.read(32, 32, got) == Served::Hit);
    CHECK(r.read(64, 16, got) == Served::Hit);
    CHECK(r.read(0, 64, got) == Served::Hit); // the second lap: still held
    CHECK(r.read(64, 16, got) == Served::Hit);
}

NNH_TEST(read_ahead_ring_stops_when_the_loop_point_is_where_the_file_ends) {
    Rig r{ReadAheadPlan{0, 200, 64}}; // a plan whose loop point is the file's end: nothing to read there
    r.file = 64;
    CHECK(r.fill_one() == 0);
    CHECK(r.fill_one() == 64); // reads nothing: the file ended at the loop point
    CHECK(!r.ring.can_claim()); // no endless empty reads
}

NNH_TEST(read_ahead_ring_takes_a_fill_that_ends_during_a_miss) {
    // The 3DS's usual order when a read misses while the thread reads: the miss begins, the thread's fill ends (it held
    // the file first), then the miss's own read ends and re-aims the ring.
    Rig r;
    ReadAheadRing::Fill f;
    CHECK(r.ring.claim(f)); // [0, 64) in flight
    std::uint8_t out[64];
    std::size_t got = 0;
    CHECK(r.ring.serve(400, out, 32, got) == Served::Miss);
    r.ring.miss_begin();
    r.ring.filled(f, direct(f.offset, f.to, f.size), true); // overtaken: dropped, its chunk free
    CHECK(!r.ring.busy() && !r.ring.can_claim());           // still held until the miss ends
    got = direct(400, out, 32);
    r.ring.miss_end(400 + got);
    CHECK(r.fill_one() == 432);
    CHECK(r.fill_one() == 432 + static_cast<long long>(kChunk)); // both chunks for the new aim
    CHECK(r.read(432, 100, got) == Served::Hit);
    CHECK(r.read(0, 16, got) == Served::Miss); // the dropped fill's bytes are not served
}
