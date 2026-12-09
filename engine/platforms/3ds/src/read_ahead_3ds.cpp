// Nintendo 3DS: read-ahead of asset streams (D75; contract nnh/platform/assets.hpp). On an Old 3DS a read call costs
// 6-10 ms whatever its size (the console run of 2026-12-09, docs/reviews/2026-12-09-music-streaming-cost.md), so a
// streamed track that reads in a frame loses that frame. Here one thread reads each hinted stream ahead into the
// two-chunk ring core gave it (engine/platforms/shared/read_ahead_ring.hpp); the main thread's read that goes on where
// the last one ended is a copy. A miss (a seek elsewhere, the ring not filled yet) reads on the main thread as before
// and re-aims the ring.
//
// The thread: libctru threadCreate on core 0 (the application core), priority one above the main thread's (asked with
// svcGetThreadPriority; 0x2F for the usual 0x30), 16 KB stack, created at the first hint (load time) and joined by
// read_ahead_shutdown(). It runs for microseconds per read: it claims a piece, starts the FS read and sleeps in the IPC
// while the FS module (on the system core) works, then publishes it. Being above the main thread it starts each read at
// once instead of waiting for the main thread's vsync wait, and it can't starve the main thread because it never
// spins: it sleeps on a condition variable when every chunk is full. ndsp's thread (0x18) stays above both.
//
// Locks: g_lock (a LightLock) guards every ring and the table; the file is read outside it, under the stream's own
// file lock, so the main thread's miss and a thread read of the same FILE never overlap. The thread touches a stream
// only inside a claimed fill: read_ahead_close() stops the ring and waits until no fill is in flight, so when it
// returns the memory is core's again. HOME Menu and sleep: aptMainLoop() blocks the main thread while it holds none
// of these locks; the thread finishes its read (or the FS module resumes it after sleep), fills the ring and sleeps.

#include "read_ahead_3ds.hpp"

#include <3ds.h>

#include "context_3ds.hpp"
#include "nnh/platform/assets.hpp"
#include "read_ahead_ring.hpp"

namespace nnh::platform {
namespace {

using shared::ReadAheadRing;

constexpr int kAheadStreams = 4;           // music uses two (a crossfade); a hot-reload check opens without the hint
constexpr std::size_t kChunkBytes = 32 * 1024;
constexpr int kChunks = 2;
constexpr std::size_t kStackBytes = 16 * 1024; // fseek + fread through newlib and libctru's romfs device
constexpr std::uint64_t kUnknownPosition = ~std::uint64_t{0};

struct Stream {
    std::FILE* file = nullptr; ///< null: a free entry
    ReadAheadRing ring;
    LightLock file_lock;       ///< the FILE: one thread at a time
    std::uint64_t file_pos = kUnknownPosition; ///< where the FILE is (an fseek only when a read starts elsewhere)
};

Stream g_streams[kAheadStreams];
LightLock g_lock;   // the rings, the table, the counts
CondVar g_work;     // the thread sleeps here when it has nothing to read
CondVar g_done;     // a fill ended (a read waiting for it, a close)
Thread g_thread = nullptr;
bool g_ready = false; // the locks are initialised (main thread only)
bool g_quit = false;
int g_next = 0;       // round robin between streams
ReadAheadCounts g_counts;

void init_once() {
    if (g_ready) return;
    LightLock_Init(&g_lock);
    CondVar_Init(&g_work);
    CondVar_Init(&g_done);
    for (Stream& s : g_streams) LightLock_Init(&s.file_lock);
    g_ready = true;
}

Stream* find(std::FILE* file) {
    for (Stream& s : g_streams) {
        if (s.file == file) return &s;
    }
    return nullptr;
}

/// Reads [offset, offset + size) of the stream's file (either thread). @return asset_read_at()'s result.
bool read_file(Stream& s, std::uint64_t offset, void* out, std::size_t size, std::size_t& read) {
    read = 0;
    LightLock_Lock(&s.file_lock);
    bool ok = s.file_pos == offset || std::fseek(s.file, static_cast<long>(offset), SEEK_SET) == 0;
    if (ok) {
        read = size > 0 ? std::fread(out, 1, size, s.file) : 0;
        ok = read == size || std::feof(s.file) != 0;
    }
    s.file_pos = ok ? offset + read : kUnknownPosition;
    if (!ok) std::clearerr(s.file);
    LightLock_Unlock(&s.file_lock);
    return ok;
}

/// A piece some stream wants read (round robin). Called with g_lock held.
bool claim_any(int& index, ReadAheadRing::Fill& fill) {
    for (int k = 0; k < kAheadStreams; ++k) {
        const int i = (g_next + k) % kAheadStreams;
        if (g_streams[i].file != nullptr && g_streams[i].ring.claim(fill)) {
            index = i;
            g_next = (i + 1) % kAheadStreams;
            return true;
        }
    }
    return false;
}

void thread_main(void*) {
    LightLock_Lock(&g_lock);
    while (!g_quit) {
        int i = 0;
        ReadAheadRing::Fill fill;
        if (!claim_any(i, fill)) {
            CondVar_Wait(&g_work, &g_lock);
            continue;
        }
        Stream& s = g_streams[i];
        LightLock_Unlock(&g_lock);
        std::size_t got = 0;
        const bool ok = read_file(s, fill.offset, fill.to, fill.size, got);
        LightLock_Lock(&g_lock);
        s.ring.filled(fill, got, ok);
        ++g_counts.fills;
        CondVar_Broadcast(&g_done);
    }
    LightLock_Unlock(&g_lock);
}

bool start_thread() {
    if (g_thread != nullptr) return true;
    s32 main_priority = 0x30;
    svcGetThreadPriority(&main_priority, CUR_THREAD_HANDLE);
    const int priority = main_priority > 0x18 ? main_priority - 1 : 0x18; // applications: 0x18..0x3F
    g_quit = false;
    g_thread = threadCreate(thread_main, nullptr, kStackBytes, priority, 0, false);
    if (g_thread == nullptr) ctr::set_error("read-ahead: threadCreate failed");
    return g_thread != nullptr;
}

} // namespace

std::size_t asset_read_ahead_bytes() { return kChunkBytes * kChunks; }

bool asset_read_ahead(AssetStream stream, void* memory, std::size_t bytes, const ReadAheadPlan& plan) {
    auto* file = reinterpret_cast<std::FILE*>(stream);
    if (file == nullptr || memory == nullptr || bytes < kChunkBytes * kChunks) return false;
    init_once();
    if (!start_thread()) return false;
    LightLock_Lock(&g_lock);
    Stream* s = find(file) == nullptr ? find(nullptr) : nullptr;
    const bool ok = s != nullptr && s->ring.attach(memory, kChunkBytes * kChunks, kChunks, plan);
    if (ok) {
        s->file = file;
        s->file_pos = kUnknownPosition;
        CondVar_Signal(&g_work); // it starts at the plan's next read, during load time
    }
    LightLock_Unlock(&g_lock);
    if (!ok) ctr::set_error("read-ahead: no free stream");
    return ok;
}

ReadAheadCounts asset_read_ahead_counts() {
    if (!g_ready) return {};
    LightLock_Lock(&g_lock);
    const ReadAheadCounts counts = g_counts;
    LightLock_Unlock(&g_lock);
    return counts;
}

bool ctr::read_ahead_read(std::FILE* file, std::uint64_t offset, void* out, std::size_t size, std::size_t& read,
                          bool& handled) {
    read = 0;
    handled = false;
    if (!g_ready || file == nullptr) return false;
    LightLock_Lock(&g_lock);
    Stream* s = find(file);
    if (s == nullptr) {
        LightLock_Unlock(&g_lock);
        return false;
    }
    handled = true;
    bool waited = false;
    ReadAheadRing::Served served;
    while ((served = s->ring.serve(offset, out, size, read)) == ReadAheadRing::Served::Wait) {
        waited = true;
        CondVar_Wait(&g_done, &g_lock); // the fill in flight holds these bytes: shorter than reading them again
    }
    if (served == ReadAheadRing::Served::Hit) {
        ++g_counts.hits;
        if (waited) ++g_counts.waits;
        if (s->ring.can_claim()) CondVar_Signal(&g_work); // the read freed a chunk
        LightLock_Unlock(&g_lock);
        return true;
    }
    ++g_counts.misses;
    s->ring.miss_begin(); // the thread reads nothing new until this read is done
    LightLock_Unlock(&g_lock);
    const bool ok = read_file(*s, offset, out, size, read);
    LightLock_Lock(&g_lock);
    s->ring.miss_end(offset + read);
    CondVar_Signal(&g_work);
    LightLock_Unlock(&g_lock);
    return ok;
}

void ctr::read_ahead_close(std::FILE* file) {
    if (!g_ready || file == nullptr) return;
    LightLock_Lock(&g_lock);
    Stream* s = find(file);
    if (s != nullptr) {
        s->ring.stop();
        while (s->ring.busy()) CondVar_Wait(&g_done, &g_lock); // the thread is reading into core's memory
        s->ring.detach();
        s->file = nullptr;
    }
    LightLock_Unlock(&g_lock);
}

void ctr::read_ahead_shutdown() {
    if (!g_ready || g_thread == nullptr) return;
    LightLock_Lock(&g_lock);
    g_quit = true;
    CondVar_Broadcast(&g_work);
    LightLock_Unlock(&g_lock);
    threadJoin(g_thread, U64_MAX); // a read in flight ends first (one read: ~10 ms)
    threadFree(g_thread);
    g_thread = nullptr;
    g_quit = false;
    for (Stream& s : g_streams) { // streams core left open: the files are closed by asset_close() as usual
        s.ring.detach();
        s.file = nullptr;
    }
    g_counts = {};
}

} // namespace nnh::platform
