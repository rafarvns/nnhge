// Music (nnh::music): the public calls over the two track slots of music_slots.cpp (a crossfade plays both), and the
// reopening of a slot whose file a hot reload changed (spec 031). Music from memory is in music_memory.cpp.

#include <cstring>

#include "audio/audio_internal.hpp"
#include "audio/music_slots.hpp"
#include "nnh/assets.hpp"
#include "nnh/platform/assets.hpp"
#include "reload/reload_assets.hpp"

namespace nnh {

namespace {

using detail::audio_state;
using namespace detail::tracks;

Result<void> start_track(const char* path, const music::Options& options, bool crossfade, float seconds) {
    if (!audio_state().ready) return Error::make(ErrorCode::Unsupported, "music before nnh::init()");
    if (path == nullptr) return Error::make(ErrorCode::InvalidArgument, "music path is null");
    const int previous = current_slot();
    auto target = slot_for_new();
    if (!target) return target.error();
    auto opened = open_slot(target.value(), path, options, crossfade ? seconds : options.fade_in);
    if (!opened) return opened.error();
    take_over(previous, target.value(), crossfade, seconds);
    return {};
}

/// Opens the slot's asset again after a reload: Errors as open_slot's. `context` is the asset path.
Result<void> reopen_file(Slot& s, const void* context) {
    const auto* asset = static_cast<const char*>(context);
    const bool loop = s.track.loops();
    s.track.close();
    if (s.asset != 0) platform::asset_close(s.asset);
    s.asset = 0;
    const std::size_t n = std::strlen(asset);
    const bool ogg = n > 4 && std::strcmp(asset + n - 4, ".ogg") == 0;
    auto size = assets::size(asset);
    if (!size || detail::g_reload_asset_ops == nullptr || !detail::g_reload_asset_ops->open(asset, s.asset, true)) {
        return Error::make(ErrorCode::IoError, "\"%s\": can't open", asset);
    }
    s.asset_size = size.value();
    if (ogg && s.arena == nullptr) return Error::make(ErrorCode::OutOfMemory, "\"%s\": no Ogg decoder", asset);
    auto source = track_source(s, asset); // a preloaded track reads the new file whole
    if (!source) return source.error();
    auto opened = s.track.open(source.value(), ogg, s.arena, detail::OggDecoder::kDefaultArenaBytes, s.loop_option, loop);
    if (opened) attach_read_ahead(s); // the new file reads ahead in the same memory (the old stream let go of it)
    return opened;
}

} // namespace

/// Hot reload (spec 031, music_reload.cpp's commit): the slot's file changed; its track goes on in the new file from the
/// sample it had decoded (the loop start, or the end, when the new file is shorter); the player keeps hearing the old
/// file's queued buffers first; music::position() and the fade go on unchanged. A file that can't be opened ends the
/// track (MusicFinished), with a warning.
void detail::music_reload_reopen(int i, const char* asset) { resume_reopened(i, reopen_file, asset, asset); }

bool detail::music_reload_active(int i) {
    return i >= 0 && i < platform::kStreams && g_slots[i].active && g_slots[i].sound_slot < 0;
}
std::uint64_t detail::music_reload_loop_option(int i) { return g_slots[i].loop_option; }
bool detail::music_reload_loops(int i) { return g_slots[i].track.loops(); }

namespace music {

Result<void> play(const char* path, const Options& options) { return start_track(path, options, false, 0.0f); }

Result<void> crossfade(const char* path, float seconds, const Options& options) {
    return start_track(path, options, true, seconds);
}

void stop(float fade_out) {
    const int i = current_slot();
    if (i < 0) return;
    Slot& s = g_slots[i];
    if (fade_out <= 0) {
        close_slot(i);
        return;
    }
    s.current = false;
    s.stopping = true;
    s.fade = detail::Fade::between(s.fade.value(), 0.0f, fade_out);
}

void set_paused(bool paused) {
    g_paused = paused;
    for (int i = 0; i < platform::kStreams; ++i) {
        if (g_slots[i].active) send_pause(i);
    }
}

bool paused() { return g_paused; }

void set_volume(float volume) {
    const int i = current_slot();
    if (i < 0) return;
    g_slots[i].volume = detail::clamp_volume(volume);
    send_params(i);
}

bool playing() { return current_slot() >= 0; }

float position() {
    const int i = current_slot();
    if (i < 0) return 0.0f;
    const Slot& s = g_slots[i];
    const std::uint64_t played = output() ? s.submitted - platform::stream_queued(i)
                                          : static_cast<std::uint64_t>(s.silent_played);
    return static_cast<float>(static_cast<double>(s.track.position_at(played)) / s.track.rate());
}

} // namespace music
} // namespace nnh
