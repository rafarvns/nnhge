#include "audio/sound_facts.hpp"

#include <cstring>

#include "audio/ogg_pages.hpp"
#include "audio/wav_reader.hpp"

namespace nnh::detail {

namespace {

constexpr std::size_t kScratchBytes = 4096;
unsigned char g_scratch[kScratchBytes]; // static: not on the (small 3DS) stack; linked only with sound_info()

std::uint32_t le16(const unsigned char* p) { return std::uint32_t(p[0]) | std::uint32_t(p[1]) << 8; }
std::uint32_t le32(const unsigned char* p) { return le16(p) | le16(p + 2) << 16; }

Error corrupted(const char* what) { return Error::make(ErrorCode::Corrupted, "%s", what); }

Result<SoundInfo> make_info(std::uint64_t frames, std::uint32_t rate, int channels) {
    if (frames == 0) return corrupted("no samples");
    if (frames > 0xFFFFFFFFu) return corrupted("longer than 2^32 frames");
    SoundInfo info;
    info.frames = static_cast<std::uint32_t>(frames);
    info.rate = rate;
    info.channels = channels;
    const std::uint64_t bytes = frames * static_cast<std::uint64_t>(channels) * 2;
    info.bytes = bytes > static_cast<std::uint64_t>(static_cast<std::size_t>(-1)) ? static_cast<std::size_t>(-1)
                                                                                    : static_cast<std::size_t>(bytes);
    info.seconds = static_cast<float>(static_cast<double>(frames) / static_cast<double>(rate));
    return info;
}

Result<SoundInfo> wav_facts(const ByteSource& source) {
    unsigned char header[12];
    if (!read_exact(source, 0, header, sizeof header) || std::memcmp(header + 8, "WAVE", 4) != 0) {
        return corrupted("not a WAV file");
    }
    WavFormat format;
    bool have_fmt = false;
    std::uint64_t at = 12;
    for (int chunk = 0; chunk < kMaxWavChunks && source.size - at >= 8; ++chunk) {
        unsigned char head[8];
        if (!read_exact(source, at, head, sizeof head)) return Error::make(ErrorCode::IoError, "read failed");
        const std::uint64_t payload = le32(head + 4);
        const std::uint64_t start = at + 8;
        if (std::memcmp(head, "data", 4) == 0) {
            if (!have_fmt) return corrupted("WAV data before fmt");
            if (payload > source.size - start) return corrupted("WAV data past the end");
            const auto frame = static_cast<std::uint64_t>(format.channels * format.bits / 8);
            return make_info((payload - payload % frame) / frame, format.rate, format.channels);
        }
        if (payload > source.size - start) return corrupted("WAV chunk past the end");
        if (std::memcmp(head, "fmt ", 4) == 0) {
            const std::size_t n = payload < 64 ? static_cast<std::size_t>(payload) : 64;
            if (!read_exact(source, start, g_scratch, n)) return Error::make(ErrorCode::IoError, "read failed");
            auto fmt = read_wav_fmt(g_scratch, static_cast<std::size_t>(payload < 64 ? payload : 64), format);
            if (!fmt) return fmt.error();
            have_fmt = true;
        }
        const std::uint64_t padded = payload + (payload & 1);
        if (padded > source.size - start) break; // pad byte missing: nothing can follow
        at = start + padded;
    }
    return corrupted("WAV without a data chunk (within 64 chunks)");
}

/// The first page: checksum, beginning of stream, the Vorbis identification header. Fills channels, rate, serial.
Result<void> ogg_first_page(const ByteSource& source, int& channels, std::uint32_t& rate, std::uint32_t& serial) {
    OggPage page;
    if (!read_ogg_page(source, 0, page) || !ogg_page_crc_ok(source, page, g_scratch, kScratchBytes)) {
        return corrupted("Ogg first page damaged");
    }
    unsigned char head[27 + 255];
    if (!read_exact(source, 0, head, 27)) return corrupted("Ogg first page damaged");
    const std::size_t lacing = head[26];
    if ((head[5] & 0x02) == 0 || lacing == 0 || !read_exact(source, 27, head + 27, lacing)) {
        return corrupted("Ogg stream without its first page");
    }
    serial = le32(head + 14);
    std::size_t packet = 0;
    for (std::size_t i = 0; i < lacing; ++i) {
        packet += head[27 + i];
        if (head[27 + i] < 255) break;
    }
    unsigned char id[30];
    if (packet < sizeof id || !read_exact(source, 27 + lacing, id, sizeof id)) return corrupted("Ogg without a Vorbis header");
    if (id[0] != 1 || std::memcmp(id + 1, "vorbis", 6) != 0) {
        return Error::make(ErrorCode::Unsupported, "an Ogg stream that is not Vorbis");
    }
    if (le32(id + 7) != 0 || id[11] == 0 || le32(id + 12) == 0) return corrupted("Vorbis header damaged");
    channels = id[11];
    rate = le32(id + 12);
    if (channels > 2) return Error::make(ErrorCode::Unsupported, "Ogg Vorbis with %d channels (1 or 2)", channels);
    if (rate < 8000 || rate > 48000) return Error::make(ErrorCode::Unsupported, "Ogg Vorbis at %u Hz (8000-48000)", unsigned(rate));
    return {};
}

/// The last page (searched backwards within kMaxOggPageBytes of the end): a valid one of the same stream, flagged as
/// its end. @return its granule (the length in frames).
Result<std::uint64_t> ogg_last_page(const ByteSource& source, std::uint32_t serial) {
    const std::uint64_t floor = source.size > kMaxOggPageBytes ? source.size - kMaxOggPageBytes : 0;
    std::uint64_t end = source.size;
    while (end >= floor + 4 && end >= 4) {
        const std::uint64_t start = end - floor > kScratchBytes ? end - kScratchBytes : floor;
        const auto n = static_cast<std::size_t>(end - start);
        if (!read_exact(source, start, g_scratch, n)) return Error::make(ErrorCode::IoError, "read failed");
        for (std::size_t i = n - 3; i-- > 0;) {
            if (std::memcmp(g_scratch + i, "OggS", 4) != 0) continue;
            const std::uint64_t at = start + i;
            OggPage page;
            unsigned char head[27];
            if (read_ogg_page(source, at, page) && page.granule >= 0 && read_exact(source, at, head, sizeof head) &&
                ogg_page_crc_ok(source, page, g_scratch, kScratchBytes)) {
                if (le32(head + 14) != serial || (head[5] & 0x04) == 0) return corrupted("Ogg stream cut off");
                return static_cast<std::uint64_t>(page.granule);
            }
            if (!read_exact(source, start, g_scratch, n)) return Error::make(ErrorCode::IoError, "read failed");
        }
        if (start == floor) break;
        end = start + 3; // overlap so a capture pattern across windows is still found
    }
    return corrupted("Ogg stream cut off (no last page)");
}

Result<SoundInfo> ogg_facts(const ByteSource& source) {
    int channels = 0;
    std::uint32_t rate = 0;
    std::uint32_t serial = 0;
    auto first = ogg_first_page(source, channels, rate, serial);
    if (!first) return first.error();
    auto length = ogg_last_page(source, serial);
    if (!length) return length.error();
    return make_info(length.value(), rate, channels);
}

} // namespace

Result<SoundInfo> read_sound_facts(const ByteSource& source) {
    unsigned char magic[4];
    if (source.size < 4 || !read_exact(source, 0, magic, sizeof magic)) {
        return Error::make(ErrorCode::Unsupported, "too short to be a sound file");
    }
    if (std::memcmp(magic, "RIFF", 4) == 0) return wav_facts(source);
    if (std::memcmp(magic, "OggS", 4) == 0) return ogg_facts(source);
    return Error::make(ErrorCode::Unsupported, "neither WAV nor Ogg Vorbis");
}

} // namespace nnh::detail
