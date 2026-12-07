// Music (nnh::music): the public calls over the two track slots of music_slots.cpp (a crossfade plays both), and the
// reopening of a slot whose file a hot reload changed (spec 031).

#include <cstring>

#include "audio/audio_internal.hpp"
#include "audio/music_slots.hpp"
#include "log/engine_channels.hpp"
#include "nnh/assets.hpp"
#include "nnh/log.hpp"
#include "nnh/platform/assets.hpp"
#include "reload/reload_assets.hpp"

namespace nnh {

namespace {

using detail::audio_state;
using namespace detail::tracks;

/// Opens a new current track in the slot that isn't current, replacing a track fading out there.
Result<int> open_new(const char* path, const music::Options& options, float fade_in) {
    if (!audio_state().ready) return Error::make(ErrorCode::Unsupported, "music before nnh::init()");
    if (path == nullptr) return Error::make(ErrorCode::InvalidArgument, "music path is null");
    register_music(); // from now on the frame loop runs music
    const int target = current_slot() == 0 ? 1 : 0;
    close_slot(target);
    auto opened = open_slot(target, path, options, fade_in);
    if (!opened) return opened.error();
    return target;
}

/// Opens the slot's asset again after a reload (its track closed): Errors as open_slot's.
Result<void> reopen_track(Slot& s, const char* asset, bool loop) {
    const std::size_t n = std::strlen(asset);
    const bool ogg = n > 4 && std::strcmp(asset + n - 4, ".ogg") == 0;
    auto size = assets::size(asset);
    if (!size || detail::g_reload_asset_ops == nullptr || !detail::g_reload_asset_ops->open(asset, s.asset, true)) {
        return Error::make(ErrorCode::IoError, "\"%s\": can't open", asset);
    }
    s.asset_size = size.value();
    if (ogg && s.arena == nullptr) return Error::make(ErrorCode::OutOfMemory, "\"%s\": no Ogg decoder", asset);
    const detail::ByteSource source{&s, s.asset_size, read_asset};
    return s.track.open(source, ogg, s.arena, detail::OggDecoder::kDefaultArenaBytes, s.loop_option, loop);
}

} // namespace

/// Hot reload (spec 031, music_reload.cpp's commit): the slot's file changed; its track goes on in the new file from the
/// sample it had decoded (the loop start, or the end, when the new file is shorter); the player keeps hearing the old
/// file's queued buffers first; music::position() and the fade go on unchanged. A file that can't be opened ends the
/// track (MusicFinished), with a warning.
void detail::music_reload_reopen(int i, const char* asset) {
    Slot& s = g_slots[i];
    if (!s.active) return;
    const bool loop = s.track.loops();
    const int channels = s.track.channels();
    const std::uint64_t queued = output() ? platform::stream_queued(i) : 0;
    const auto silent = static_cast<std::uint64_t>(s.silent_played);
    const std::uint64_t heard = s.track.position_at(output() ? s.submitted - queued : silent);
    std::uint64_t at = s.track.position_at(output() ? s.submitted : silent);
    s.track.close();
    if (s.asset != 0) platform::asset_close(s.asset);
    s.asset = 0;
    auto opened = reopen_track(s, asset, loop);
    const std::uint64_t length = opened ? s.track.length() : 0;
    if (opened && at >= length) at = loop ? s.track.loop_start() : length;
    if (opened && at < length) opened = s.track.seek(at);
    if (!opened) {
        NNH_LOG_WARN(audio, "music \"%s\" stopped: the reloaded file: %s", asset, opened.error().message);
        end_track(i);
        return;
    }
    s.finishing = at >= length;
    s.silent_played = static_cast<double>(heard < length ? heard : at);
    s.submitted = queued + (heard < length ? heard : at); // position() goes on from what the player hears
    if (output() && s.track.channels() != channels) { // the queued buffers had another layout: start over
        platform::stream_stop(i);
        const auto params = audio_state().mixer.params(s.volume * s.fade.value(), 0.0f, 1.0f, s.track.rate(),
                                                       AudioGroup::Music);
        platform::stream_start(i, s.track.channels(), params);
        if (effective_paused()) platform::stream_pause(i, true);
        s.submitted = at;
    }
    fill(i);
}

bool detail::music_reload_active(int i) { return i >= 0 && i < platform::kStreams && g_slots[i].active; }
std::uint64_t detail::music_reload_loop_option(int i) { return g_slots[i].loop_option; }
bool detail::music_reload_loops(int i) { return g_slots[i].track.loops(); }

namespace music {

Result<void> play(const char* path, const Options& options) {
    const int previous = current_slot();
    auto opened = open_new(path, options, options.fade_in);
    if (!opened) return opened.error();
    if (previous >= 0) close_slot(previous);
    g_slots[opened.value()].current = true;
    return {};
}

Result<void> crossfade(const char* path, float seconds, const Options& options) {
    const int previous = current_slot();
    auto opened = open_new(path, options, seconds);
    if (!opened) return opened.error();
    if (previous >= 0) {
        Slot& old = g_slots[previous];
        old.current = false;
        old.stopping = true;
        old.fade = detail::Fade::between(old.fade.value(), 0.0f, seconds);
    }
    g_slots[opened.value()].current = true;
    return {};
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
