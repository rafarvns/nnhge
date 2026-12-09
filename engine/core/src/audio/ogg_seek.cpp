// OggDecoder::seek (spec 008 FR-3, loop points): restart decoding at the last page that ends before the
// target, let stb_vorbis find its position, then drop frames up to the target — sample-exact, without
// decoding the file from the start. The page search reads the file in input-sized windows (on the 3DS a read call costs
// milliseconds whatever its size) and its result is cached: a loop point is sought on every loop, and prepare_seek()
// finds it at load time. A seek to the start rewinds stb_vorbis without parsing the headers again.

#include "audio/ogg_pages.hpp"
#include "audio/ogg_reader.hpp"
#include "audio/stb_vorbis_api.hpp"

namespace nnh::detail {

Result<std::uint64_t> OggDecoder::find_page_before(std::uint64_t frame, std::uint64_t& granule) {
    if (has_cache_ && cached_frame_ == frame) {
        granule = cached_granule_;
        return cached_offset_;
    }
    // input_ is the window: it holds the file's bytes [window, window + held). The caller resets the decoder's input.
    std::uint64_t best = 0; // 0 = none: the target is in the first audio page
    granule = 0;
    std::uint64_t window = 0;
    std::size_t held = 0;
    for (std::uint64_t at = audio_start_; at < source_.size;) {
        OggPage page;
        PageParse parsed = at >= window && at < window + held
                               ? parse_ogg_page(input_ + (at - window), held - static_cast<std::size_t>(at - window), at,
                                                source_.size, page)
                               : PageParse::NeedMore;
        if (parsed == PageParse::NeedMore && window != at) { // the header isn't all in the window: a window from it
            const std::uint64_t left = source_.size - at;
            held = left < sizeof input_ ? static_cast<std::size_t>(left) : sizeof input_;
            window = at;
            if (!read_exact(source_, at, input_, held)) break;
            parsed = parse_ogg_page(input_, held, at, source_.size, page);
        }
        if (parsed != PageParse::Ok) break;
        if (page.granule >= 0) {
            if (static_cast<std::uint64_t>(page.granule) > frame) break;
            best = at;
            granule = static_cast<std::uint64_t>(page.granule);
        }
        at += page.size;
    }
    cached_frame_ = frame;
    cached_offset_ = best;
    cached_granule_ = granule;
    has_cache_ = true;
    return best;
}

Result<void> OggDecoder::skip_frames(std::uint64_t count) {
    while (count > 0) {
        if (pending_at_ == pending_count_) {
            auto decoded = decode_packet();
            if (!decoded) return decoded.error();
            if (!decoded.value()) { // damaged: the data ends before the length its last page promised
                return Error::make(ErrorCode::Corrupted, "Ogg data ends at frame %llu",
                                   static_cast<unsigned long long>(position_));
            }
            continue;
        }
        std::uint64_t n = static_cast<std::uint64_t>(pending_count_ - pending_at_);
        if (n > count) n = count;
        pending_at_ += static_cast<int>(n);
        position_ += n;
        count -= n;
    }
    return {};
}

Result<void> OggDecoder::rewind() {
    if (!rewindable_) return start_decoder();
    nnh_stb_vorbis_rewind_pushdata(vorbis_);
    file_at_ = audio_start_;
    input_used_ = input_size_ = 0;
    source_done_ = false;
    pending_count_ = pending_at_ = 0;
    position_ = 0;
    return {};
}

Result<void> OggDecoder::seek(std::uint64_t frame) {
    if (vorbis_ == nullptr) return Error::make(ErrorCode::InvalidArgument, "Ogg decoder not open");
    if (frame > length_) return Error::make(ErrorCode::InvalidArgument, "seek past the end of the file");
    if (frame == position_) return {};
    std::uint64_t granule = 0;
    auto page = find_page_before(frame, granule);
    if (!page) return page.error();
    if (page.value() != 0) {
        // Resume at that page; frames decoded before stb_vorbis knows its position end at or before
        // `granule` <= frame, so dropping them loses nothing.
        stb_vorbis_flush_pushdata(vorbis_);
        file_at_ = page.value();
        input_used_ = input_size_ = 0;
        pending_count_ = pending_at_ = 0;
        for (;;) {
            auto decoded = decode_packet();
            if (!decoded) return decoded.error();
            if (!decoded.value()) break;
            const int known = stb_vorbis_get_sample_offset(vorbis_);
            if (known < 0) continue;
            pending_count_ = pending_at_ = 0; // these frames end where `known` starts
            position_ = static_cast<std::uint64_t>(known);
            if (position_ <= frame) return skip_frames(frame - position_);
            break; // overshot (unexpected page layout): fall back to decoding from the start
        }
    }
    auto restarted = rewind();
    if (!restarted) return restarted;
    return skip_frames(frame);
}

Result<void> OggDecoder::prepare_seek(std::uint64_t frame) {
    if (vorbis_ == nullptr) return Error::make(ErrorCode::InvalidArgument, "Ogg decoder not open");
    if (frame > length_) return Error::make(ErrorCode::InvalidArgument, "seek past the end of the file");
    // The search uses input_ as its window: read the unconsumed input back afterwards (stb_vorbis keeps no pointer
    // into it between calls).
    const std::size_t unconsumed = input_size_ - input_used_;
    const std::uint64_t from = file_at_ - unconsumed;
    std::uint64_t granule = 0;
    auto page = find_page_before(frame, granule);
    if (!page) return page.error();
    input_used_ = 0;
    input_size_ = unconsumed;
    if (unconsumed > 0 && !read_exact(source_, from, input_, unconsumed)) {
        return Error::make(ErrorCode::IoError, "Ogg read failed");
    }
    return {};
}

} // namespace nnh::detail
