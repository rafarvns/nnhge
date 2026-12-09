// Fake platform: read-ahead of asset streams (contract nnh/platform/assets.hpp, D75) with the shared ring
// (engine/platforms/shared/read_ahead_ring.hpp) and no thread: after every asset_read_at() of a stream that reads ahead,
// the ring is filled at once, as if the 3DS's thread had had a whole frame. So core's use of the hint (memory, close
// before free, hits after a miss) runs in the unit tests; asset_read_ahead_bytes() is 0 unless a test sets it
// (set_asset_read_ahead_bytes()), so other tests read as before. The hint is accepted unless a test says otherwise
// (set_read_ahead_declines(); the platform conformance test compares its bytes with plain reads); fills can fail or keep
// a wrong byte (fail_next_read_ahead_fills(), corrupt_next_read_ahead_fills()), and the byte check compares each hit
// with the asset's bytes (asset_read_ahead_check()).

#include <cstring>

#include "fake_internal.hpp"
#include "nnh/platform/assets.hpp"
#include "read_ahead_ring.hpp"

namespace nnh::platform {
namespace {

using platform_fake::detail::FakeAsset;
using shared::ReadAheadRing;

constexpr int kAheadStreams = 8;

struct Ahead {
    const FakeAsset* asset = nullptr; ///< null: free
    ReadAheadRing ring;
    bool check = false;     ///< hinted while the byte check was on
    void* memory = nullptr; ///< core's, until asset_close()
    std::size_t bytes = 0;
};
Ahead g_ahead[kAheadStreams];
ReadAheadCounts g_counts;
bool g_check = false; // asset_read_ahead_check()

Ahead* find(const FakeAsset* asset) {
    for (Ahead& a : g_ahead) {
        if (a.asset != nullptr && a.asset == asset) return &a;
    }
    return nullptr;
}

/// The file's bytes at `offset` (what a read returns), `read` of them.
void copy(const FakeAsset& asset, std::uint64_t offset, void* out, std::size_t size, std::size_t& read) {
    read = 0;
    if (offset >= asset.size) return;
    const std::size_t left = asset.size - static_cast<std::size_t>(offset);
    read = size < left ? size : left;
    if (read > 0) std::memcpy(out, static_cast<const char*>(asset.data) + offset, read);
}

/// The "thread": fills every free chunk now.
void pump(Ahead& a) {
    ReadAheadRing::Fill fill;
    platform_fake::detail::Controls& c = platform_fake::detail::controls();
    while (a.ring.claim(fill)) {
        std::size_t got = 0;
        const bool fails = c.read_ahead_fill_fails > 0;
        if (fails) --c.read_ahead_fill_fails;
        else copy(*a.asset, fill.offset, fill.to, fill.size, got);
        if (!fails && got > 0 && c.read_ahead_fill_corrupts > 0) {
            --c.read_ahead_fill_corrupts;
            fill.to[0] = static_cast<std::uint8_t>(fill.to[0] ^ 0xFF);
        }
        a.ring.filled(fill, got, !fails);
        ++g_counts.fills;
        if (fails) return; // the ring stops until the next miss
    }
}

} // namespace

std::size_t asset_read_ahead_bytes() { return platform_fake::detail::controls().read_ahead_bytes; }

bool asset_read_ahead(AssetStream stream, void* memory, std::size_t bytes, const ReadAheadPlan& plan) {
    const auto* asset = reinterpret_cast<const FakeAsset*>(stream);
    if (platform_fake::detail::controls().read_ahead_declines) {
        platform_fake::detail::set_last_error("read-ahead declined (set_read_ahead_declines)");
        return false;
    }
    if (asset == nullptr || find(asset) != nullptr) return false;
    for (Ahead& a : g_ahead) {
        if (a.asset != nullptr) continue;
        if (!a.ring.attach(memory, bytes, 2, plan)) return false;
        a.asset = asset;
        a.check = g_check;
        a.memory = memory;
        a.bytes = bytes;
        ++platform_fake::detail::mutable_state().read_ahead_streams;
        pump(a); // the "thread" starts at the plan's next read
        return true;
    }
    return false;
}

ReadAheadCounts asset_read_ahead_counts() { return g_counts; }

void asset_read_ahead_check(bool on) { g_check = on; }

} // namespace nnh::platform

namespace nnh::platform_fake {

void set_asset_read_ahead_bytes(std::size_t bytes) { detail::controls().read_ahead_bytes = bytes; }
void set_read_ahead_declines(bool declines) { detail::controls().read_ahead_declines = declines; }
void fail_next_read_ahead_fills(int count) { detail::controls().read_ahead_fill_fails = count; }
void corrupt_next_read_ahead_fills(int count) { detail::controls().read_ahead_fill_corrupts = count; }

namespace detail {

bool read_ahead_read(const FakeAsset* asset, std::uint64_t offset, void* out, std::size_t size, std::size_t& read) {
    platform::Ahead* a = platform::find(asset);
    if (a == nullptr) return false;
    if (a->ring.serve(offset, out, size, read) == platform::ReadAheadRing::Served::Hit) {
        ++platform::g_counts.hits;
        if (a->check) { // the byte check: what the file holds there
            ++platform::g_counts.checked;
            const std::size_t n = offset < asset->size ? asset->size - static_cast<std::size_t>(offset) : 0;
            const std::size_t want = size < n ? size : n;
            if (read != want || std::memcmp(out, static_cast<const char*>(asset->data) + offset, read) != 0) {
                ++platform::g_counts.mismatches;
            }
        }
    } else { // inline fills never leave one in flight: no Wait here
        ++platform::g_counts.misses;
        a->ring.miss_begin();
        platform::copy(*asset, offset, out, size, read);
        a->ring.miss_end(offset + read);
    }
    platform::pump(*a);
    return true;
}

void read_ahead_closed(const FakeAsset* asset) {
    platform::Ahead* a = platform::find(asset);
    if (a == nullptr) return;
    a->ring.stop();
    // The platform's last touch of core's memory, as a thread's last read would be: a core that freed it before
    // asset_close() writes freed memory here (ASan on the build VM says so).
    std::memset(a->memory, 0xA5, a->bytes);
    a->ring.detach();
    *a = platform::Ahead{};
    --mutable_state().read_ahead_streams;
}

void read_ahead_asset_replaced(const FakeAsset* asset) {
    platform::Ahead* a = platform::find(asset);
    if (a != nullptr) a->ring.miss_begin(); // the next read goes to the new bytes and re-aims
}

void read_ahead_reset() {
    for (platform::Ahead& a : platform::g_ahead) a = platform::Ahead{};
    platform::g_counts = {};
    platform::g_check = false;
}

} // namespace detail
} // namespace nnh::platform_fake
