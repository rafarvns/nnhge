#include "audio/wav_stream.hpp"

#include <bit>

#include "audio/ogg_pages.hpp"
#include "audio/sound_decode.hpp"

namespace nnh::detail {

Result<void> WavStream::open(const ByteSource& source) {
    source_ = source;
    position_ = length_ = 0;
    const std::size_t header = source.size < sizeof buffer_ ? static_cast<std::size_t>(source.size) : sizeof buffer_;
    if (!read_exact(source, 0, buffer_, header)) return Error::make(ErrorCode::IoError, "WAV read failed");
    auto parsed = parse_wav(buffer_, header, static_cast<std::size_t>(source.size));
    if (!parsed) return parsed.error();
    format_ = parsed.value();
    length_ = format_.frames();
    return {};
}

Result<std::uint32_t> WavStream::read(std::int16_t* out, std::uint32_t capacity) {
    // One read straight into `out` (on the 3DS each read call costs milliseconds whatever its size: plan
    // docs/reviews/2026-12-09-music-streaming-cost.md, step 3), then converted in place for 8-bit samples or on a
    // big-endian host.
    const std::size_t frame_bytes = static_cast<std::size_t>(format_.channels * format_.bits / 8);
    const std::uint64_t left = length_ - position_;
    const std::uint32_t n = capacity < left ? capacity : static_cast<std::uint32_t>(left);
    if (n == 0) return std::uint32_t{0};
    const std::size_t values = static_cast<std::size_t>(n) * static_cast<std::size_t>(format_.channels);
    const std::size_t bytes = static_cast<std::size_t>(n) * frame_bytes;
    // 8-bit samples go to the upper half and widen forwards: value i is read (byte values + i) before the write of
    // out[i] (bytes 2i, 2i + 1 <= values + i) can reach it.
    auto* raw = reinterpret_cast<std::uint8_t*>(out) + (format_.bits == 8 ? values : 0);
    const std::uint64_t offset = format_.data_offset + position_ * frame_bytes;
    if (!read_exact(source_, offset, raw, bytes)) return Error::make(ErrorCode::IoError, "WAV read failed");
    if (format_.bits == 8 || std::endian::native != std::endian::little) {
        WavFormat piece = format_; // the bytes read, as a file of their own starting at `out`
        piece.data_offset = format_.bits == 8 ? values : 0;
        piece.data_size = bytes;
        wav_to_pcm16(reinterpret_cast<const std::uint8_t*>(out), piece, out);
    }
    position_ += n;
    return n;
}

std::uint64_t WavStream::next_offset() const {
    return format_.data_offset + position_ * static_cast<std::uint64_t>(format_.channels * format_.bits / 8);
}

void WavStream::loop_bytes(std::uint64_t loop_start, std::uint64_t& end, std::uint64_t& restart) const {
    const auto frame_bytes = static_cast<std::uint64_t>(format_.channels * format_.bits / 8);
    end = format_.data_offset + length_ * frame_bytes;
    restart = format_.data_offset + loop_start * frame_bytes;
}

Result<void> WavStream::seek(std::uint64_t frame) {
    if (frame > length_) return Error::make(ErrorCode::InvalidArgument, "seek past the end of the WAV");
    position_ = frame;
    return {};
}

} // namespace nnh::detail
