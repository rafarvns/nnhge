#include "audio/music_track.hpp"

#include <cstring>

#include "nnh/profile.hpp"

namespace nnh::detail {

Result<void> MusicTrack::check_loop(std::uint64_t loop_start) {
    if (loop_start >= length()) {
        close();
        return Error::make(ErrorCode::InvalidArgument, "loop point %llu is past the end",
                           static_cast<unsigned long long>(loop_start));
    }
    loop_start_ = loop_start;
    return {};
}

Result<void> MusicTrack::open(const ByteSource& source, bool ogg, void* arena, std::size_t arena_size,
                              std::uint64_t loop_start, bool loop) {
    close();
    source_ = ogg ? Source::Ogg : Source::Wav;
    loop_ = loop;
    auto opened = ogg ? ogg_reader_.open(source, arena, arena_size) : wav_reader_.open(source);
    if (!opened) return opened;
    if (loop_start == 0 && ogg && ogg_reader_.has_loop_start()) loop_start = ogg_reader_.loop_start();
    auto checked = check_loop(loop_start);
    if (!checked || !ogg || !loop || loop_start == 0) return checked; // a loop to 0 rewinds without a search
    auto prepared = ogg_reader_.prepare_seek(loop_start); // load time: the loop seeks read no page headers
    if (!prepared) close();
    return prepared;
}

Result<void> MusicTrack::open_memory(const std::int16_t* pcm, std::uint32_t frames, int channels, std::uint32_t rate,
                                     std::uint64_t loop_start, std::uint64_t tag_loop_start, bool loop) {
    close();
    source_ = Source::Memory;
    loop_ = loop;
    memory_ = Memory{pcm, frames, channels, rate, 0};
    return check_loop(loop_start == 0 ? tag_loop_start : loop_start);
}

void MusicTrack::close() {
    ogg_reader_.close();
    wav_reader_ = WavStream{};
    memory_ = Memory{};
    loop_start_ = 0;
}

int MusicTrack::channels() const {
    switch (source_) {
    case Source::Ogg: return ogg_reader_.channels();
    case Source::Memory: return memory_.channels;
    default: return wav_reader_.channels();
    }
}

std::uint32_t MusicTrack::rate() const {
    switch (source_) {
    case Source::Ogg: return ogg_reader_.rate();
    case Source::Memory: return memory_.rate;
    default: return wav_reader_.rate();
    }
}

std::uint64_t MusicTrack::length() const {
    switch (source_) {
    case Source::Ogg: return ogg_reader_.length();
    case Source::Memory: return memory_.frames;
    default: return wav_reader_.length();
    }
}

std::uint32_t MusicTrack::read_memory(std::int16_t* out, std::uint32_t capacity) {
    const std::uint32_t left = memory_.frames - memory_.cursor;
    const std::uint32_t n = capacity < left ? capacity : left;
    const std::size_t values = static_cast<std::size_t>(n) * static_cast<std::size_t>(memory_.channels);
    if (memory_.pcm != nullptr) {
        std::memcpy(out, memory_.pcm + static_cast<std::size_t>(memory_.cursor) * static_cast<std::size_t>(memory_.channels),
                    values * sizeof(std::int16_t));
    } else {
        std::memset(out, 0, values * sizeof(std::int16_t));
    }
    memory_.cursor += n;
    return n;
}

Result<std::uint32_t> MusicTrack::read_source(std::int16_t* out, std::uint32_t capacity, std::uint32_t& work) {
    switch (source_) {
    case Source::Ogg: return ogg_reader_.read(out, capacity, work);
    case Source::Memory: return read_memory(out, capacity);
    default: return wav_reader_.read(out, capacity);
    }
}

Result<void> MusicTrack::seek_source(std::uint64_t frame) {
    switch (source_) {
    case Source::Ogg: return ogg_reader_.seek(frame);
    case Source::Memory:
        if (frame > memory_.frames) return Error::make(ErrorCode::InvalidArgument, "seek past the end");
        memory_.cursor = static_cast<std::uint32_t>(frame);
        return {};
    default: return wav_reader_.seek(frame);
    }
}

Result<std::uint32_t> MusicTrack::read(std::int16_t* out, std::uint32_t capacity) {
    std::uint32_t unlimited = ~std::uint32_t{0};
    return read(out, capacity, unlimited);
}

Result<std::uint32_t> MusicTrack::read(std::int16_t* out, std::uint32_t capacity, std::uint32_t& work) {
    const auto ch = static_cast<std::size_t>(channels());
    std::uint32_t total = 0;
    bool just_looped = false;
    while (total < capacity) {
        auto got = read_source(out + total * ch, capacity - total, work);
        if (!got) return got.error();
        total += got.value();
        if (got.value() > 0) {
            just_looped = false;
            continue;
        }
        if (work == 0) break; // the budget is spent, not the track
        if (!loop_ || just_looped) break; // the end (or a loop that yields nothing: give up)
        auto sought = [&] {
            NNH_PROFILE_SCOPE("audio seek"); // the loop's seek (the audio bench reports its worst frame); an Ogg
                                             // track's decoding to the loop point is left to the reads (D74)
            return source_ == Source::Ogg ? ogg_reader_.seek_later(loop_start_) : seek_source(loop_start_);
        }();
        if (!sought) return sought.error();
        just_looped = true;
    }
    return total;
}

platform::ReadAheadPlan MusicTrack::read_ahead_plan() const {
    platform::ReadAheadPlan plan;
    switch (source_) {
    case Source::Ogg:
        plan.next = ogg_reader_.next_offset();
        if (loop_) (void)ogg_reader_.loop_bytes(loop_start_, plan.end, plan.restart); // unknown: no wrap
        break;
    case Source::Wav:
        plan.next = wav_reader_.next_offset();
        if (loop_) wav_reader_.loop_bytes(loop_start_, plan.end, plan.restart);
        break;
    default: break;
    }
    return plan;
}

std::uint64_t MusicTrack::position_at(std::uint64_t played) const {
    const std::uint64_t len = length();
    if (played < len) return played;
    if (!loop_) return len;
    return loop_start_ + (played - len) % (len - loop_start_);
}

} // namespace nnh::detail
