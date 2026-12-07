#pragma once
// A sound file's facts without decoding it (spec 035 FR-9, D60): frames, rate, channel count and the bytes load_sound()
// would take. Reads a bounded part of the file through offset reads: a WAV file's RIFF header and chunk headers (at most
// kMaxWavChunks walked; `fmt ` checked as parse_wav checks it; the `data` size inside the file), or an Ogg Vorbis file's
// first page (checksum, the identification header) and its last page (searched backwards within kMaxOggPageBytes of the
// end; checksum, same stream, end-of-stream flag; its granule is the length). A 4 KiB static scratch, no heap, no
// decoder. A damaged file is Corrupted, never a guess. Pure; tested in tests/audio/test_sound_facts.cpp, fuzzed.

#include <cstddef>
#include <cstdint>

#include "audio/ogg_reader.hpp"
#include "nnh/audio.hpp"
#include "nnh/result.hpp"

namespace nnh::detail {

inline constexpr int kMaxWavChunks = 64;
/// The largest Ogg page: a 27-byte header, 255 lacing values, 255 × 255 body bytes.
inline constexpr std::size_t kMaxOggPageBytes = 27 + 255 + 255 * 255;

/// Errors: Unsupported (neither RIFF/WAVE nor Ogg; an encoding, bit depth, channel count or rate load_sound refuses),
/// Corrupted (a broken structure, a bad checksum, a cut-off file, no samples), IoError (a read failed).
Result<SoundInfo> read_sound_facts(const ByteSource& source);

} // namespace nnh::detail
