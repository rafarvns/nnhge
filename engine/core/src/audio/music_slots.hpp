#pragma once
// Music's two track slots (spec 008; a crossfade plays both): the slot table, opening a track into a slot, closing it,
// filling its platform stream, and music's part of the frame loop. music.cpp holds the public music:: calls.
// Internal; tested through tests/audio/test_music*.cpp.

#include <cstdint>

#include "audio/fade.hpp"
#include "audio/music_track.hpp"
#include "nnh/audio.hpp"
#include "nnh/platform/assets.hpp"
#include "nnh/platform/audio.hpp"

namespace nnh::detail::tracks {

struct Slot {
    bool active = false;
    bool current = false;   ///< the track music:: talks about (not one fading out)
    bool stopping = false;  ///< fading out, closed when the fade ends
    bool finishing = false; ///< everything was decoded; ends when the platform played it
    platform::AssetStream asset = 0;
    std::uint64_t asset_size = 0;
    void* arena = nullptr;
    void* file = nullptr;   ///< a preloaded track's whole file (Options::preload; the asset is closed), or null
    void* ahead = nullptr;  ///< the platform's read-ahead memory for `asset` (D75), or null; freed after asset_close()
    bool preload = false;   ///< Options::preload (a reloaded file is preloaded again)
    float volume = 1.0f;
    detail::Fade fade;
    std::uint64_t submitted = 0;  ///< frames given to the platform since the start
    std::int16_t* buffer = nullptr; ///< the platform buffer in progress (filled over frames, D74), or null
    std::uint32_t capacity = 0;     ///< its capacity in frames
    std::uint32_t filled = 0;       ///< frames decoded into it, not submitted yet
    double silent_played = 0;     ///< frames "played" without audio output
    std::uint64_t loop_option = 0; ///< Options::loop_start as given (a reloaded file applies it again)
    int sound_slot = -1;           ///< music from memory (spec 035): the Sound's slot; -1 for a streamed track
    detail::MusicTrack track;     ///< ~21 KB: the slots are static
};

extern Slot g_slots[platform::kStreams];
extern bool g_paused;

bool output();
bool effective_paused();
void send_params(int i);
void send_pause(int i);
void close_slot(int i);

/// How fill() tops a stream up (D74). Whole: every free buffer, whole (a reopened track). Start: play() and crossfade():
/// a compressed track queues all buffers but one and the frame loop decodes the last under its budget; other tracks fill whole. Budget: what the frame loop does — a compressed track decodes stream_frame_budget()
/// frames into the buffer in progress, or finishes buffers whole while the queue is low (stream_low()); a WAV or memory
/// track still fills whole buffers (one read each).
enum class Fill : std::uint8_t { Whole, Start, Budget };
/// Tops up slot `i`'s platform stream (music_fill.cpp). A buffer may stay in progress across frames (Slot::buffer).
void fill(int i, Fill how = Fill::Whole);
/// Forgets music::stream_stats() (music_fill.cpp; also when music shuts down).
void reset_stream_stats();
/// Counts one read of a track that reads ahead in music::stream_stats() (music_fill.cpp): the platform's counts around
/// it tell a copy from a file read, `ns` its time.
void count_read_ahead(const platform::ReadAheadCounts& before, const platform::ReadAheadCounts& after, std::int64_t ns);
/// Asks the platform to read slot `s`'s streamed asset ahead (D75), once its track is open (the loop's file range is
/// known then): memory of asset_read_ahead_bytes() from the `audio` tag, kept in `ahead` across a reopen. Nothing on a
/// platform without read-ahead, for a preloaded track, or without the memory (the stream reads as before).
void attach_read_ahead(Slot& s);
/// Forgets the buffer in progress (its frames weren't submitted): after a stream stop or restart.
void drop_buffer(Slot& s);
/// Opens `path` in slot `i` and starts its stream (fading in over `fade_in`).
Result<void> open_slot(int i, const char* path, const music::Options& options, float fade_in);
/// Starts slot `i`'s stream once its track is open (volume, fade, the platform stream, the first buffers).
void start_slot(int i, const music::Options& options, float fade_in);
int current_slot();
/// Closes slot `i`; MusicFinished if it was the current track.
void end_track(int i);
/// From now on the frame loop runs music (the hooks of audio_internal.hpp).
void register_music();
/// Reads the slot's asset (a ByteSource callback; `context` is the Slot).
std::size_t read_asset(void* context, std::uint64_t offset, void* out, std::size_t n);
/// The source of slot `s`'s track once its asset is open (`asset`, `asset_size`): the asset, or with `preload` the
/// whole file read into `file` now and the asset closed (a previous `file` is freed). `path` names it in errors.
/// Errors: OutOfMemory, IoError.
Result<detail::ByteSource> track_source(Slot& s, const char* path);

/// The slot a new current track opens in (the one that isn't current), emptied (a track fading out there stops).
/// Registers music. Errors: Unsupported before nnh::init().
Result<int> slot_for_new();
/// A new track opened in `target`: the `previous` current one (or -1) closes at once, or with `crossfade` fades out
/// over `seconds`; `target` becomes current.
void take_over(int previous, int target, bool crossfade, float seconds);

/// Reopens slot `i`'s track after a hot reload changed what it plays (spec 031; a file, or a Sound's samples): the
/// slot's track was closed and `reopen` opens the new data; the track goes on at the sample it had decoded (the loop
/// start, or the end, when the new data is shorter). `what` names it in the warning when the reopen fails (then the
/// track ends with MusicFinished).
void resume_reopened(int i, Result<void> (*reopen)(Slot& s, const void* context), const void* context, const char* what);

/// Music from memory's hooks (music_memory.cpp, spec 035): a Sound reset or reloaded.
void sound_gone(int sound_slot);
void sound_reloaded(int sound_slot);

} // namespace nnh::detail::tracks
