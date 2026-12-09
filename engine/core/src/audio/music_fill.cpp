// Filling a music slot's platform stream (spec 008 FR-3; decode budget D74, plan
// docs/reviews/2026-12-09-music-streaming-cost.md step 4). The slot keeps at most one platform buffer in progress
// (handed out by stream_buffer(), not submitted): the frame loop decodes a compressed track into it a little at a time,
// so an Old 3DS doesn't decode a whole 128 ms buffer (~13 ms) in one frame. play() queues all buffers but one (Fill::Start),
// a reopened track fills whole.

#include "audio/audio_internal.hpp"
#include "audio/music_slots.hpp"
#include "audio/stream_budget.hpp"
#include "log/engine_channels.hpp"
#include "nnh/build.hpp"
#include "nnh/log.hpp"
#include "nnh/profile.hpp"

namespace nnh::detail::tracks {

namespace {

constexpr std::uint32_t kNoBudget = ~std::uint32_t{0};

music::StreamStats g_stats; // music::stream_stats(): the frame loop's fills of compressed tracks

/// Queues the buffer in progress with the frames decoded into it (none: it's just given back).
void submit(int i, Slot& s) {
    if (s.filled > 0) {
        platform::stream_submit(i, s.filled);
        s.submitted += s.filled;
    }
    drop_buffer(s);
}

} // namespace

void drop_buffer(Slot& s) {
    s.buffer = nullptr;
    s.capacity = 0;
    s.filled = 0;
}

void fill(int i, Fill how) {
    Slot& s = g_slots[i];
    std::uint32_t budget = how == Fill::Budget && s.track.compressed() ? stream_frame_budget(s.track.rate()) : kNoBudget;
    const bool start = how == Fill::Start && s.track.compressed();
    const bool counted = how == Fill::Budget && s.track.compressed() && output() && !s.finishing; // stream_stats()
    std::uint32_t decoded = 0; // this frame's, for StreamStats::most_in_a_frame
    if (counted) {
        const std::uint32_t queued = platform::stream_queued(i);
        if (queued < g_stats.least_queued) g_stats.least_queued = queued;
    }
    while (output() && !s.finishing) {
        const bool low = stream_low(platform::stream_queued(i), platform::kStreamBufferFrames);
        if (budget == 0 && !low) break;
        // play(): all buffers but one, so the frames' budget finishes the last before the queue gets low; with two, the
        // first refill would always find it low and decode a whole buffer in one frame.
        if (start && platform::stream_queued(i) >= (platform::kStreamBuffers - 1) * platform::kStreamBufferFrames) return;
        if (s.buffer == nullptr) {
            s.buffer = platform::stream_buffer(i, s.capacity);
            if (s.buffer == nullptr) { // every buffer is queued
                drop_buffer(s);
                break;
            }
        }
        std::uint32_t want = s.capacity - s.filled;
        if (!low && want > budget) want = budget;
        const auto channels = static_cast<std::size_t>(s.track.channels());
        if (counted && low) ++g_stats.whole_fills;
        std::uint32_t work = low ? kNoBudget : budget; // frames it may decode, a loop seek's dropped ones included
        auto got = [&] {
            NNH_PROFILE_SCOPE("audio decode"); // decoding or converting, its reads and loop seeks
            return s.track.read(s.buffer + static_cast<std::size_t>(s.filled) * channels, want, work);
        }();
        if (!got) {
            NNH_LOG_WARN(audio, "music stopped early: %s", got.error().message);
            s.finishing = true;
            return submit(i, s); // what was decoded before still plays
        }
        s.filled += got.value();
        decoded += got.value();
        if (budget != kNoBudget) { // both the frames given and those decoded count
            budget -= got.value() < budget ? got.value() : budget;
            if (!low && work < budget) budget = work;
        }
        if (got.value() < want && work > 0) s.finishing = true; // the end of a track that doesn't loop (else: budget)
        if (s.filled < s.capacity && !s.finishing) break; // the budget is spent: the buffer goes on next frame
        submit(i, s);
    }
    if (counted && decoded > g_stats.most_in_a_frame) g_stats.most_in_a_frame = decoded;
}

void reset_stream_stats() { g_stats = {}; }

void count_read_ahead(const platform::ReadAheadCounts& before, const platform::ReadAheadCounts& after, std::int64_t ns) {
    g_stats.ahead_hits += after.hits - before.hits;
    g_stats.ahead_waits += after.waits - before.waits;
    g_stats.ahead_checked += after.checked - before.checked;
    g_stats.ahead_mismatches += after.mismatches - before.mismatches;
    if (after.misses == before.misses) return;
    g_stats.ahead_misses += after.misses - before.misses;
    if (ns > g_stats.slowest_miss_ns) g_stats.slowest_miss_ns = ns;
}

} // namespace nnh::detail::tracks

namespace nnh::music {

StreamStats stream_stats() { return detail::tracks::g_stats; }
void reset_stream_stats() { detail::tracks::reset_stream_stats(); }

void set_read_ahead_check(bool on) {
    if constexpr (build::kDevToolsEnabled) platform::asset_read_ahead_check(on); // Release: no second reads
    else (void)on;
}

} // namespace nnh::music
