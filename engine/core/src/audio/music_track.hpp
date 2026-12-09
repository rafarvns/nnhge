#pragma once
// One music track (spec 008 FR-3, spec 035 FR-8): a WAV or Ogg Vorbis source read in pieces, or a Sound's 16-bit samples
// in memory, looping back to its loop point inside a read, and the map from "frames played since it started" to its
// position. Unit tested in tests/audio/test_music_track.cpp and test_music_memory.cpp.

#include <cstdint>

#include "audio/ogg_reader.hpp"
#include "audio/wav_stream.hpp"
#include "nnh/platform/assets.hpp"
#include "nnh/result.hpp"

namespace nnh::detail {

class MusicTrack {
public:
    /// Opens `source` (Ogg needs `arena`). `loop_start` 0 = the Ogg LOOPSTART tag if any, else the start.
    /// Errors: those of the readers; InvalidArgument if the loop point isn't inside the track.
    Result<void> open(const ByteSource& source, bool ogg, void* arena, std::size_t arena_size, std::uint64_t loop_start,
                      bool loop);
    /// Opens `frames` frames of 16-bit samples in memory (`pcm` may be null without audio output: it reads silence).
    /// `loop_start` 0 = `tag_loop_start` (the LOOPSTART the Sound's file had). Errors: InvalidArgument (loop point).
    Result<void> open_memory(const std::int16_t* pcm, std::uint32_t frames, int channels, std::uint32_t rate,
                             std::uint64_t loop_start, std::uint64_t tag_loop_start, bool loop);
    void close();

    int channels() const;
    std::uint32_t rate() const;
    std::uint64_t length() const;
    std::uint64_t loop_start() const { return loop_start_; }
    bool loops() const { return loop_; }
    bool from_memory() const { return source_ == Source::Memory; }
    /// True for an Ogg track: reading decodes, so streaming spreads it over frames (D74). WAV and memory read whole.
    bool compressed() const { return source_ == Source::Ogg; }
    /// Frames the Ogg decoder decoded so far, those a loop seek dropped included (0 for WAV and memory; tests).
    std::uint64_t frames_decoded() const { return source_ == Source::Ogg ? ogg_reader_.frames_decoded() : 0; }

    /// Up to `capacity` frames; at the end it continues from the loop point when looping.
    /// @return frames; fewer than `capacity` only at the end of a track that doesn't loop.
    Result<std::uint32_t> read(std::int16_t* out, std::uint32_t capacity);
    /// The same under a decode budget (D74): an Ogg track decodes packets, loop seeks' dropped frames included, only
    /// while `work` (frames) is above 0. With `work` spent it may return fewer than `capacity` before the end.
    Result<std::uint32_t> read(std::int16_t* out, std::uint32_t capacity, std::uint32_t& work);

    /// The track position after `played` frames from its start (loops counted).
    std::uint64_t position_at(std::uint64_t played) const;
    /// What a file track will read (D75, the platform's read-ahead): from `next` on, and for a looping track the offset
    /// its reads stop at (`end`) and where they go on (`restart`); no wrap (end = restart = 0) for a track that doesn't
    /// loop or an Ogg loop point whose page isn't known. All 0 for a memory track.
    platform::ReadAheadPlan read_ahead_plan() const;
    /// Goes to `frame` of the source (hot reload, spec 031: a reopened track goes on where the old one was).
    Result<void> seek(std::uint64_t frame) { return seek_source(frame); }

private:
    enum class Source : std::uint8_t { Wav, Ogg, Memory };
    struct Memory {
        const std::int16_t* pcm = nullptr;
        std::uint32_t frames = 0;
        int channels = 0;
        std::uint32_t rate = 0;
        std::uint32_t cursor = 0;
    };

    Result<std::uint32_t> read_source(std::int16_t* out, std::uint32_t capacity, std::uint32_t& work);
    Result<void> seek_source(std::uint64_t frame);
    Result<void> check_loop(std::uint64_t loop_start);
    std::uint32_t read_memory(std::int16_t* out, std::uint32_t capacity);

    Source source_ = Source::Wav;
    bool loop_ = false;
    std::uint64_t loop_start_ = 0;
    OggDecoder ogg_reader_;
    WavStream wav_reader_;
    Memory memory_{};
};

} // namespace nnh::detail
