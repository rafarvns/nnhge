// Seeking in the Ogg Vorbis reader (audio/ogg_seek.cpp, audio/ogg_pages.cpp; D74): a seek_later() decoded by the reads
// that follow under their work budget, the rewind to frame 0 (in place, with stb_vorbis's start discard deferred to the
// second packet, or by a new setup when the headers don't end a page), the page search in windows of any size, and the
// file's length read from the window. Fixtures from tests/data/sounds/make_sounds.py.

#include <cstdio>
#include <cstring>

#include "audio/ogg_pages.hpp"
#include "audio/ogg_reader.hpp"
#include "test.hpp"

using nnh::detail::ByteSource;
using nnh::detail::OggDecoder;

namespace {

constexpr std::size_t kMaxFile = 64 * 1024;
constexpr std::uint64_t kMonoFrames = 16 * 22050;

alignas(16) unsigned char g_arena[OggDecoder::kDefaultArenaBytes];
alignas(16) unsigned char g_arena2[OggDecoder::kDefaultArenaBytes];

struct MemoryFile {
    unsigned char bytes[kMaxFile];
    std::size_t size = 0;
    std::size_t fail_after = static_cast<std::size_t>(-1);
    int reads = 0;
    int small_reads = 0;
    std::uint64_t lowest = ~std::uint64_t{0};
    void clear_counts() {
        reads = small_reads = 0;
        lowest = ~std::uint64_t{0};
    }
};

MemoryFile g_file;
MemoryFile g_file2;

bool load(MemoryFile& file, const char* name) {
    char path[512];
    std::snprintf(path, sizeof path, "%s/sounds/%s", NNH_TEST_DATA_DIR, name);
    std::FILE* f = std::fopen(path, "rb");
    if (f == nullptr) return false;
    file.size = std::fread(file.bytes, 1, kMaxFile, f);
    file.fail_after = static_cast<std::size_t>(-1);
    std::fclose(f);
    return file.size > 0 && file.size < kMaxFile;
}

std::size_t read_memory(void* context, std::uint64_t offset, void* out, std::size_t n) {
    auto* file = static_cast<MemoryFile*>(context);
    if (offset >= file->size || offset >= file->fail_after) return 0;
    const std::size_t available = file->size - static_cast<std::size_t>(offset);
    const std::size_t count = n < available ? n : available;
    std::memcpy(out, file->bytes + offset, count);
    ++file->reads;
    file->small_reads += n < 1024 ? 1 : 0;
    if (offset < file->lowest) file->lowest = offset;
    return count;
}

ByteSource source(MemoryFile& file) { return {&file, file.size, read_memory}; }

bool open(OggDecoder& decoder, MemoryFile& file, const char* name, unsigned char* arena) {
    return load(file, name) && decoder.open(source(file), arena, OggDecoder::kDefaultArenaBytes).ok();
}

/// Decodes up to `max` frames into `out` in reads of `step` frames, without a budget.
std::uint64_t decode(OggDecoder& decoder, std::int16_t* out, std::uint64_t max, std::uint32_t step) {
    std::uint64_t total = 0;
    while (total < max) {
        const std::uint32_t want = static_cast<std::uint32_t>(max - total < step ? max - total : step);
        auto got = decoder.read(out + total * static_cast<std::uint64_t>(decoder.channels()), want);
        if (!got.ok() || got.value() == 0) break;
        total += got.value();
    }
    return total;
}

std::int16_t g_reference[kMonoFrames];
std::int16_t g_other[kMonoFrames];

} // namespace

NNH_TEST(ogg_seek_later_decodes_under_the_work_of_the_reads) {
    OggDecoder linear;
    CHECK(open(linear, g_file, "sweep_mono_22k.ogg", g_arena));
    CHECK(decode(linear, g_reference, kMonoFrames, 4096) == kMonoFrames);
    OggDecoder decoder;
    CHECK(open(decoder, g_file2, "sweep_mono_22k.ogg", g_arena2));
    for (std::uint64_t target : {std::uint64_t{1}, std::uint64_t{777}, std::uint64_t{40000}, std::uint64_t{200001},
                                 kMonoFrames - 10}) {
        CHECK(decoder.seek_later(target).ok());
        CHECK(decoder.position() == target); // counted as reached
        const std::uint64_t want = kMonoFrames - target < 2000 ? kMonoFrames - target : 2000;
        std::uint64_t got = 0;
        std::uint64_t most = 0;
        int calls = 0;
        while (got < want && calls < 1000) {
            ++calls;
            std::uint32_t work = 500; // one "frame" of decoding
            const std::uint64_t before = decoder.frames_decoded();
            const std::uint32_t ask = static_cast<std::uint32_t>(want - got < 300 ? want - got : 300);
            auto r = decoder.read(g_other + got, ask, work);
            CHECK(r.ok());
            got += r.ok() ? r.value() : 0;
            const std::uint64_t step = decoder.frames_decoded() - before;
            most = step > most ? step : most;
        }
        CHECK(got == want);
        CHECK(most <= 500 + 1024); // the work plus one packet (this file's long blocks give 1024 frames)
        CHECK(std::memcmp(g_other, g_reference + target, static_cast<std::size_t>(want) * 2) == 0);
        if (target == 200001) CHECK(calls > static_cast<int>(want / 300) + 1); // the skip took reads of its own
    }
}

NNH_TEST(ogg_seek_later_with_no_work_returns_nothing_yet) {
    OggDecoder decoder;
    CHECK(open(decoder, g_file, "sweep_mono_22k.ogg", g_arena));
    CHECK(decoder.seek_later(100000).ok());
    std::uint32_t work = 0;
    auto r = decoder.read(g_other, 100, work);
    CHECK(r.ok() && r.value() == 0 && decoder.position() == 100000);
    std::uint32_t lots = 1u << 20;
    CHECK(decoder.read(g_other, 1, lots).ok()); // at the target now
    work = 500;
    const std::uint64_t before = decoder.frames_decoded();
    r = decoder.read(g_other, 4096, work); // a big read stops when its work is spent
    CHECK(r.ok() && r.value() > 0 && r.value() < 4096 && work == 0);
    CHECK(decoder.frames_decoded() - before <= 500 + 1024);
}

NNH_TEST(ogg_seek_back_while_a_later_seek_is_pending) {
    OggDecoder linear;
    CHECK(open(linear, g_file, "sweep_mono_22k.ogg", g_arena));
    CHECK(decode(linear, g_reference, 3000, 4096) == 3000);
    OggDecoder decoder;
    CHECK(open(decoder, g_file2, "sweep_mono_22k.ogg", g_arena2));
    CHECK(decode(decoder, g_other, 1000, 1000) == 1000);
    CHECK(decoder.seek_later(200001).ok()); // pending: the decoder's own place is still 1000
    CHECK(decoder.seek(1000).ok() && decoder.position() == 1000);
    CHECK(decode(decoder, g_other, 2000, 300) == 2000);
    CHECK(std::memcmp(g_other, g_reference + 1000, 2000 * 2) == 0);
}

NNH_TEST(ogg_seek_to_the_start_searches_no_page) {
    OggDecoder decoder;
    CHECK(open(decoder, g_file, "sweep_mono_22k.ogg", g_arena));
    CHECK(decode(decoder, g_other, 100000, 4096) == 100000);
    g_file.clear_counts();
    CHECK(decoder.seek(0).ok() && decoder.position() == 0);
    CHECK(g_file.reads == 0); // a rewind: the decoder reads from the first audio page when it decodes
}

NNH_TEST(ogg_rewind_defers_the_start_discard_like_a_fresh_open) {
    // The first block is long and the next short: stb_vorbis discards part of the second packet's samples too.
    OggDecoder decoder;
    CHECK(open(decoder, g_file, "long_then_short.ogg", g_arena));
    const std::uint64_t frames = decode(decoder, g_reference, 6000, 4096);
    CHECK(frames == 6000);
    for (int pass = 0; pass < 2; ++pass) {
        CHECK(decoder.seek(0).ok() && decoder.position() == 0);
        CHECK(decode(decoder, g_other, 6000, 333) == 6000);
        CHECK(std::memcmp(g_other, g_reference, 6000 * 2) == 0);
    }
}

NNH_TEST(ogg_rewind_sets_up_again_when_the_headers_share_a_page) {
    OggDecoder plain;
    CHECK(open(plain, g_file, "sweep_mono_22k.ogg", g_arena));
    CHECK(decode(plain, g_reference, kMonoFrames, 4096) == kMonoFrames);
    OggDecoder shared; // the same packets, the first audio one on the setup header's page
    CHECK(open(shared, g_file2, "sweep_mono_22k_shared.ogg", g_arena2));
    CHECK(shared.length() == kMonoFrames);
    CHECK(decode(shared, g_other, kMonoFrames, 4096) == kMonoFrames);
    CHECK(std::memcmp(g_other, g_reference, sizeof g_reference) == 0);
    g_file2.clear_counts();
    CHECK(shared.seek(0).ok() && shared.position() == 0);
    CHECK(decode(shared, g_other, 5000, 300) == 5000);
    CHECK(std::memcmp(g_other, g_reference, 5000 * 2) == 0);
    CHECK(g_file2.lowest == 0); // the headers were read again: a new stb_vorbis setup
    CHECK(shared.seek(40000).ok());
    CHECK(decode(shared, g_other, 2000, 300) == 2000);
    CHECK(std::memcmp(g_other, g_reference + 40000, 2000 * 2) == 0);
}

NNH_TEST(ogg_seek_to_the_start_after_a_failed_read) {
    OggDecoder linear;
    CHECK(open(linear, g_file, "sweep_mono_22k.ogg", g_arena));
    CHECK(decode(linear, g_reference, 3000, 4096) == 3000);
    OggDecoder decoder;
    CHECK(open(decoder, g_file2, "sweep_mono_22k.ogg", g_arena2));
    g_file2.fail_after = g_file2.size / 2;
    nnh::Result<std::uint32_t> r = std::uint32_t{0};
    do {
        r = decoder.read(g_other, 4096);
    } while (r.ok() && r.value() > 0);
    CHECK(!r.ok());
    g_file2.fail_after = static_cast<std::size_t>(-1); // the file can be read again
    CHECK(decoder.seek(0).ok() && decoder.position() == 0);
    CHECK(decode(decoder, g_other, 3000, 300) == 3000);
    CHECK(std::memcmp(g_other, g_reference, 3000 * 2) == 0);
}

NNH_TEST(ogg_page_search_finds_the_same_page_in_windows_of_any_size) {
    CHECK(load(g_file, "sweep_mono_22k.ogg"));
    static unsigned char window[OggDecoder::kInputBytes];
    for (std::uint64_t frame : {std::uint64_t{0}, std::uint64_t{5000}, std::uint64_t{100000}, kMonoFrames}) {
        std::uint64_t granule = 0;
        const std::uint64_t page =
            nnh::detail::find_ogg_page_before(source(g_file), 0, frame, window, sizeof window, granule);
        CHECK(granule <= frame && (frame < 5000 || page > 0));
        bool same = true;
        for (std::size_t size = 282; size < 3000; size += 37) { // page headers cut at every place by window edges
            std::uint64_t g = 0;
            same = same && nnh::detail::find_ogg_page_before(source(g_file), 0, frame, window, size, g) == page && g == granule;
        }
        CHECK(same);
    }
}

NNH_TEST(ogg_page_search_stops_at_a_header_cut_by_the_end_of_the_file) {
    CHECK(load(g_file, "sweep_mono_22k.ogg"));
    static unsigned char window[OggDecoder::kInputBytes];
    // The offsets of the first pages.
    std::uint64_t offsets[6] = {};
    std::int64_t granules[6] = {};
    std::uint64_t at = 0;
    for (int i = 0; i < 6; ++i) {
        nnh::detail::OggPage page;
        CHECK(nnh::detail::read_ogg_page(source(g_file), at, page));
        offsets[i] = at;
        granules[i] = page.granule;
        at += page.size;
    }
    int last = 4; // the last whole page with a granule
    while (granules[last] < 0) --last;
    g_file.size = static_cast<std::size_t>(offsets[5] + 20); // the sixth page's header is cut
    for (std::size_t size : {std::size_t{300}, sizeof window}) {
        std::uint64_t granule = 0;
        CHECK(nnh::detail::find_ogg_page_before(source(g_file), 0, kMonoFrames, window, size, granule) == offsets[last]);
        CHECK(granule == static_cast<std::uint64_t>(granules[last]));
    }
}

NNH_TEST(ogg_length_comes_from_the_window_without_small_reads) {
    static unsigned char scratch[OggDecoder::kInputBytes];
    CHECK(load(g_file, "sweep_stereo_32k_loop.ogg")); // smaller than the window
    g_file.clear_counts();
    CHECK(nnh::detail::ogg_last_granule(source(g_file), scratch, sizeof scratch) == 32000);
    CHECK(g_file.reads == 1 && g_file.small_reads == 0);
    CHECK(load(g_file, "sweep_mono_22k.ogg"));
    g_file.clear_counts();
    CHECK(nnh::detail::ogg_last_granule(source(g_file), scratch, sizeof scratch) == kMonoFrames);
    CHECK(g_file.reads == 1 && g_file.small_reads == 0); // the last page is in the last window
}
