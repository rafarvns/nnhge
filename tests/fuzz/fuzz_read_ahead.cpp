// Fuzz target body for the read-ahead ring (D75), see fuzz_read_ahead.hpp. The consumer acts as the platforms do: a
// Wait completes the fill in flight (the 3DS waits for its thread), a Miss reads the file and re-aims.

#include "fuzz_read_ahead.hpp"

#include <cstdlib>
#include <cstring>

#include "read_ahead_ring.hpp"

namespace nnh::fuzz {
namespace {

using platform::ReadAheadPlan;
using platform::shared::ReadAheadRing;

constexpr std::size_t kMaxFile = 4096;
constexpr std::size_t kMaxChunk = 256;

struct Bytes {
    const std::uint8_t* data;
    std::size_t size;
    std::size_t at = 0;
    bool left() const { return at < size; }
    std::uint8_t u8() { return at < size ? data[at++] : 0; }
    std::uint16_t u16() { return static_cast<std::uint16_t>(u8() | (u8() << 8)); }
};

std::uint8_t byte_at(std::uint64_t i) { return static_cast<std::uint8_t>((i * 167u) ^ (i >> 5)); }

std::size_t read_file(std::size_t file, std::uint64_t offset, std::uint8_t* out, std::size_t size) {
    if (offset >= file) return 0;
    const std::size_t n = size < file - offset ? size : static_cast<std::size_t>(file - offset);
    for (std::size_t i = 0; i < n; ++i) out[i] = byte_at(offset + i);
    return n;
}

struct Model {
    ReadAheadRing ring;
    std::size_t file = 0;
    bool in_flight = false;
    ReadAheadRing::Fill fill;

    void complete(bool ok) {
        if (!in_flight) return;
        in_flight = false;
        const std::size_t got = ok ? read_file(file, fill.offset, fill.to, fill.size) : 0;
        if (got > fill.size) std::abort();
        ring.filled(fill, got, ok);
    }
    void step(bool ok) {
        if (in_flight) return complete(ok);
        in_flight = ring.claim(fill);
        if (in_flight && (fill.size == 0 || fill.size > ring.chunk_bytes())) std::abort();
    }
    /// One read as a platform does it; `finish_in_miss`: a fill in flight ends between miss_begin() and miss_end() (the
    /// 3DS's order when the thread holds the file first). @return the bytes it read.
    std::size_t read(std::uint64_t offset, std::size_t size, bool finish_in_miss) {
        static std::uint8_t out[1024];
        static std::uint8_t want[1024];
        std::size_t got = 0;
        for (;;) {
            const ReadAheadRing::Served s = ring.serve(offset, out, size, got);
            if (s == ReadAheadRing::Served::Wait) {
                if (!in_flight || !ring.busy()) std::abort(); // nothing would ever end the wait
                complete(true);
                continue;
            }
            if (s == ReadAheadRing::Served::Miss) {
                ring.miss_begin();
                if (finish_in_miss) complete(true);
                got = read_file(file, offset, out, size);
                ring.miss_end(offset + got);
            }
            break;
        }
        const std::size_t n = read_file(file, offset, want, size);
        if (got != n || std::memcmp(out, want, n) != 0) std::abort();
        return got;
    }
};

} // namespace

int read_ahead_target(const std::uint8_t* data, std::size_t size) {
    Bytes in{data, size};
    static Model m;
    alignas(16) static std::uint8_t memory[ReadAheadRing::kMaxChunks * kMaxChunk];
    m = Model{};
    m.file = 1 + in.u16() % kMaxFile;
    const int chunks = 2 + in.u8() % (ReadAheadRing::kMaxChunks - 1);
    const std::size_t chunk = ReadAheadRing::kMinChunkBytes + in.u8() % (kMaxChunk - ReadAheadRing::kMinChunkBytes + 1);
    ReadAheadPlan loop;
    if ((in.u8() & 1) != 0) {
        loop.end = in.u16() % (m.file + 64); // sometimes past the file's end
        loop.restart = in.u16() % m.file;
    }
    loop.next = in.u16() % (m.file + 64); // where the ring starts (past the end too)
    if (!m.ring.attach(memory, chunk * static_cast<std::size_t>(chunks), chunks, loop)) std::abort();
    const bool loops = loop.end > loop.restart;
    std::uint64_t next = loop.next; // the consumer starts there too, mostly
    while (in.left()) {
        const std::uint8_t op = in.u8();
        switch (op % 7) {
        case 0:
        case 1: { // goes on where the last read ended (a track: at its loop's end, the loop point)
            std::uint64_t at = next;
            if (loops && at >= loop.end) at = loop.restart;
            if (at >= m.file) at = loops ? loop.restart : 0;
            std::size_t n = 1 + in.u8() % 300u;
            if (loops && at < loop.end && loop.end - at < n) n = static_cast<std::size_t>(loop.end - at);
            next = at + m.read(at, n, (op & 0x40) != 0);
            break;
        }
        case 2: { // a seek
            const std::uint64_t at = in.u16() % m.file;
            next = at + m.read(at, 1 + in.u8() % 700u, (op & 0x40) != 0);
            break;
        }
        case 3: m.step(true); break;
        case 4: m.step(in.u8() != 0xFF); break; // now and then a read error
        case 5: // closed and attached again (a hot-reload reopen in the same memory), aimed where the reads go on
            m.ring.stop();
            m.complete(true);
            if (m.ring.busy() || m.ring.can_claim()) std::abort();
            m.ring.detach();
            loop.next = next;
            if (!m.ring.attach(memory, chunk * static_cast<std::size_t>(chunks), chunks, loop)) std::abort();
            break;
        default:
            for (int i = 0; i < 8; ++i) m.step(true);
            break;
        }
    }
    m.ring.stop();
    m.complete(true);
    if (m.ring.busy() || m.ring.can_claim()) std::abort();
    m.ring.detach();
    return 0;
}

} // namespace nnh::fuzz
