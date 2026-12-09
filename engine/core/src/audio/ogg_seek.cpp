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
    // input_ is the window (the caller resets the decoder's input).
    const std::uint64_t best = find_ogg_page_before(source_, audio_start_, frame, input_, sizeof input_, granule);
    cached_frame_ = frame;
    cached_offset_ = best;
    cached_granule_ = granule;
    has_cache_ = true;
    return best;
}

Result<bool> OggDecoder::settle(std::uint32_t& work) {
    while (resync_) {
        if (work == 0) return false;
        auto decoded = decode_packet();
        if (!decoded) return decoded.error();
        if (!decoded.value()) break; // no position before the end (unexpected page layout): from the start
        spend(work);
        const int known = stb_vorbis_get_sample_offset(vorbis_);
        if (known < 0) continue;
        // These frames end where `known` starts, at or before the page's granule <= the target: dropping them loses
        // nothing.
        pending_count_ = pending_at_ = 0;
        position_ = static_cast<std::uint64_t>(known);
        if (position_ > target_) break; // overshot (unexpected page layout): from the start
        resync_ = false;
        skip_left_ = target_ - position_;
    }
    if (resync_) {
        const std::uint64_t target = target_;
        auto restarted = rewind();
        if (!restarted) return restarted.error();
        skip_left_ = target;
    }
    while (skip_left_ > 0) {
        if (pending_at_ == pending_count_) {
            if (work == 0) return false;
            auto decoded = decode_packet();
            if (!decoded) return decoded.error();
            if (!decoded.value()) { // damaged: the data ends before the length its last page promised
                return Error::make(ErrorCode::Corrupted, "Ogg data ends at frame %llu",
                                   static_cast<unsigned long long>(position_));
            }
            spend(work);
            continue;
        }
        std::uint64_t n = static_cast<std::uint64_t>(pending_count_ - pending_at_);
        if (n > skip_left_) n = skip_left_;
        pending_at_ += static_cast<int>(n);
        position_ += n;
        skip_left_ -= n;
    }
    return true;
}

Result<void> OggDecoder::rewind() {
    if (!rewindable_) return start_decoder();
    nnh_stb_vorbis_rewind_pushdata(vorbis_);
    file_at_ = audio_start_;
    input_used_ = input_size_ = 0;
    source_done_ = false;
    pending_count_ = pending_at_ = 0;
    position_ = 0;
    resync_ = false;
    skip_left_ = 0;
    return {};
}

Result<void> OggDecoder::seek_later(std::uint64_t frame) {
    if (vorbis_ == nullptr) return Error::make(ErrorCode::InvalidArgument, "Ogg decoder not open");
    if (frame > length_) return Error::make(ErrorCode::InvalidArgument, "seek past the end of the file");
    if (!resync_ && skip_left_ == 0 && frame == position_) return {};
    if (frame == 0) return rewind();
    std::uint64_t granule = 0;
    auto page = find_page_before(frame, granule);
    if (!page) return page.error();
    if (page.value() == 0) { // the target is in the first audio page: from the start
        auto restarted = rewind();
        if (!restarted) return restarted;
        skip_left_ = frame;
        return {};
    }
    // Resume at that page; settle() decodes until stb_vorbis knows its position, then drops frames up to the target.
    stb_vorbis_flush_pushdata(vorbis_);
    file_at_ = page.value();
    input_used_ = input_size_ = 0;
    pending_count_ = pending_at_ = 0;
    resync_ = true;
    target_ = frame;
    skip_left_ = 0;
    return {};
}

Result<void> OggDecoder::seek(std::uint64_t frame) {
    auto later = seek_later(frame);
    if (!later) return later;
    std::uint32_t unlimited = ~std::uint32_t{0};
    auto settled = settle(unlimited);
    if (!settled) return settled.error();
    return {};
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

bool OggDecoder::loop_bytes(std::uint64_t frame, std::uint64_t& end, std::uint64_t& restart) const {
    if (vorbis_ == nullptr) return false;
    const std::uint64_t start = rewindable_ ? audio_start_ : 0; // rewind(): the first audio page, or the headers again
    if (frame == 0) {
        restart = start;
    } else if (has_cache_ && cached_frame_ == frame) {
        restart = cached_offset_ == 0 ? start : cached_offset_; // seek_later(): page 0 rewinds
    } else {
        return false;
    }
    end = source_.size;
    return true;
}

} // namespace nnh::detail
