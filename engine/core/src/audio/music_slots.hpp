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
    float volume = 1.0f;
    detail::Fade fade;
    std::uint64_t submitted = 0;  ///< frames given to the platform since the start
    double silent_played = 0;     ///< frames "played" without audio output
    std::uint64_t loop_option = 0; ///< Options::loop_start as given (a reloaded file applies it again)
    detail::MusicTrack track;     ///< ~21 KB: the slots are static
};

extern Slot g_slots[platform::kStreams];
extern bool g_paused;

bool output();
bool effective_paused();
void send_params(int i);
void send_pause(int i);
void close_slot(int i);
void fill(int i);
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

} // namespace nnh::detail::tracks
