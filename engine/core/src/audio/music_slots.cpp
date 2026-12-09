// Music's track slots (music_slots.hpp): each streams its track into a platform stream. Every frame, core tops up the
// stream (music_fill.cpp: a compressed track a frame's worth at a time, D74); a track that doesn't loop ends when the
// platform has played all it was given. Without audio output, time is kept by the clock.

#include "audio/music_slots.hpp"

#include <cstring>

#include "assets/assets_internal.hpp"
#include "audio/audio_internal.hpp"
#include "audio/ogg_pages.hpp"
#include "log/engine_channels.hpp"
#include "nnh/assets.hpp"
#include "nnh/build.hpp"
#include "nnh/events.hpp"
#include "nnh/log.hpp"
#include "nnh/platform/app.hpp"
#include "nnh/platform/reload.hpp"
#include "nnh/platform/time.hpp"
#include "nnh/profile.hpp"
#include "reload/reload_assets.hpp"

namespace nnh::detail::tracks {

Slot g_slots[platform::kStreams];
bool g_paused = false;

bool output() { return audio_state().available; }
bool effective_paused() { return g_paused || audio_state().mixer.group_paused(AudioGroup::Music); }

std::size_t read_asset(void* context, std::uint64_t offset, void* out, std::size_t n) {
    NNH_PROFILE_SCOPE("audio read"); // the file reads of streaming, inside "audio decode" (the audio bench splits them)
    const Slot& s = *static_cast<const Slot*>(context);
    std::size_t read = 0;
    if (s.ahead == nullptr) return platform::asset_read_at(s.asset, offset, out, n, read) ? read : 0;
    const platform::ReadAheadCounts before = platform::asset_read_ahead_counts();
    const std::int64_t start = platform::ticks_ns();
    const bool ok = platform::asset_read_at(s.asset, offset, out, n, read);
    count_read_ahead(before, platform::asset_read_ahead_counts(), platform::ticks_ns() - start);
    return ok ? read : 0;
}

void attach_read_ahead(Slot& s) {
    const std::size_t bytes = platform::asset_read_ahead_bytes();
    if (bytes == 0 || s.asset == 0 || s.file != nullptr) return;
    if (s.ahead == nullptr) s.ahead = mem::alloc(MemRegion::Heap, detail::audio_memory_tag(), bytes, 16);
    if (s.ahead == nullptr) return; // no memory: the track reads the file as before
    if (platform::asset_read_ahead(s.asset, s.ahead, bytes, s.track.read_ahead_plan())) return;
    static bool told = false; // once: the platform declines the same way each time
    if (!told) NNH_LOG_INFO(audio, "music reads without read-ahead: %s", platform::last_error());
    told = true;
    mem::free(s.ahead);
    s.ahead = nullptr;
}

namespace {

std::size_t read_preloaded(void* context, std::uint64_t offset, void* out, std::size_t n) {
    const Slot& s = *static_cast<const Slot*>(context);
    if (offset >= s.asset_size) return 0;
    const std::size_t k = n < s.asset_size - offset ? n : static_cast<std::size_t>(s.asset_size - offset);
    std::memcpy(out, static_cast<const std::uint8_t*>(s.file) + offset, k);
    return k;
}

} // namespace

Result<detail::ByteSource> track_source(Slot& s, const char* path) {
    mem::free(s.file);
    s.file = nullptr;
    const detail::ByteSource streamed{&s, s.asset_size, read_asset};
    if (!s.preload || s.asset_size == 0) return streamed; // an empty file: the track's open refuses it
    const auto bytes = static_cast<std::size_t>(s.asset_size);
    s.file = mem::alloc(MemRegion::Heap, detail::audio_memory_tag(), bytes, 16);
    if (s.file == nullptr) return Error::make(ErrorCode::OutOfMemory, "\"%s\": no memory to preload it", path);
    if (!detail::read_exact(streamed, 0, s.file, bytes)) return Error::make(ErrorCode::IoError, "\"%s\": can't read", path);
    platform::asset_close(s.asset);
    s.asset = 0;
    return detail::ByteSource{&s, s.asset_size, read_preloaded};
}

void send_params(int i) {
    const Slot& s = g_slots[i];
    if (!output()) return;
    platform::stream_update(i, audio_state().mixer.params(s.volume * s.fade.value(), 0.0f, 1.0f, s.track.rate(), AudioGroup::Music));
}

void send_pause(int i) {
    if (output()) platform::stream_pause(i, effective_paused());
}

void close_slot(int i) {
    Slot& s = g_slots[i];
    if (!s.active && s.asset == 0 && s.arena == nullptr && s.file == nullptr && s.ahead == nullptr) return;
    if (s.active && output()) platform::stream_stop(i);
    s.track.close();
    if (s.asset != 0) platform::asset_close(s.asset); // a read-ahead stops before its memory goes (D75)
    mem::free(s.arena);
    mem::free(s.file);
    mem::free(s.ahead);
    s.active = s.current = s.stopping = s.finishing = s.preload = false;
    s.asset = 0;
    s.arena = nullptr;
    s.file = nullptr;
    s.ahead = nullptr;
    s.submitted = 0;
    drop_buffer(s);
    s.silent_played = 0;
    s.sound_slot = -1;
}

void start_slot(int i, const music::Options& options, float fade_in) {
    Slot& s = g_slots[i];
    s.active = true;
    s.loop_option = options.loop_start;
    s.volume = detail::clamp_volume(options.volume);
    s.fade = fade_in > 0 ? detail::Fade::between(0.0f, 1.0f, fade_in) : detail::Fade{};
    if (output()) {
        platform::stream_start(i, s.track.channels(),
                               audio_state().mixer.params(s.volume * s.fade.value(), 0.0f, 1.0f, s.track.rate(), AudioGroup::Music));
        if (effective_paused()) platform::stream_pause(i, true);
        fill(i, Fill::Start);
    }
}

Result<void> open_slot(int i, const char* path, const music::Options& options, float fade_in) {
    char asset[detail::kMaxAssetPath + 1];
    auto found = detail::find_audio_asset(path, asset);
    if (!found) return found.error();
    const bool ogg = found.value();
    Slot& s = g_slots[i];
    auto size = assets::size(asset);
    if constexpr (build::kDevToolsEnabled) { // spec 031: a received file, or a packed one the build may rewrite
        const bool opened = detail::g_reload_asset_ops != nullptr ? detail::g_reload_asset_ops->open(asset, s.asset, true)
                                                                  : platform::asset_open_shared(asset, s.asset);
        if (!size || !opened) {
            return Error::make(ErrorCode::IoError, "\"%s\": can't open", path);
        }
    } else {
        if (!size || !platform::asset_open(asset, s.asset)) return Error::make(ErrorCode::IoError, "\"%s\": can't open", path);
    }
    s.asset_size = size.value();
    if (ogg) {
        s.arena = mem::alloc(MemRegion::Heap, detail::audio_memory_tag(), detail::OggDecoder::kDefaultArenaBytes, 16);
        if (s.arena == nullptr) {
            close_slot(i);
            return Error::make(ErrorCode::OutOfMemory, "\"%s\": no memory for the Ogg decoder", path);
        }
    }
    s.preload = options.preload;
    auto source = track_source(s, path);
    auto opened = source ? s.track.open(source.value(), ogg, s.arena, detail::OggDecoder::kDefaultArenaBytes,
                                        options.loop_start, options.loop)
                         : Result<void>{source.error()};
    if (!opened) {
        NNH_LOG_WARN(audio, "music \"%s\": %s", path, opened.error().message);
        close_slot(i);
        return opened.error();
    }
    if constexpr (build::kDevToolsEnabled) detail::music_reload_opened(i, asset); // spec 031: reloads with its file
    attach_read_ahead(s); // before the first buffers: play()'s reads aim it
    start_slot(i, options, fade_in);
    return {};
}

int current_slot() {
    for (int i = 0; i < platform::kStreams; ++i) {
        if (g_slots[i].active && g_slots[i].current) return i;
    }
    return -1;
}

void end_track(int i) {
    const bool was_current = g_slots[i].current;
    close_slot(i);
    if (was_current) events::publish(MusicFinished{});
}

Result<int> slot_for_new() {
    if (!audio_state().ready) return Error::make(ErrorCode::Unsupported, "music before nnh::init()");
    register_music(); // from now on the frame loop runs music
    const int target = current_slot() == 0 ? 1 : 0;
    close_slot(target);
    return target;
}

void take_over(int previous, int target, bool crossfade, float seconds) {
    if (previous >= 0 && !crossfade) close_slot(previous);
    if (previous >= 0 && crossfade) {
        Slot& old = g_slots[previous];
        old.current = false;
        old.stopping = true;
        old.fade = detail::Fade::between(old.fade.value(), 0.0f, seconds);
    }
    g_slots[target].current = true;
}

void resume_reopened(int i, Result<void> (*reopen)(Slot& s, const void* context), const void* context, const char* what) {
    Slot& s = g_slots[i];
    if (!s.active) return;
    s.filled = 0; // the buffer in progress starts again: the reopened track goes on at `submitted` (D74)
    const int channels = s.track.channels();
    const std::uint64_t queued = output() ? platform::stream_queued(i) : 0;
    const auto silent = static_cast<std::uint64_t>(s.silent_played);
    const std::uint64_t heard = s.track.position_at(output() ? s.submitted - queued : silent);
    std::uint64_t at = s.track.position_at(output() ? s.submitted : silent);
    const bool loop = s.track.loops();
    auto opened = reopen(s, context);
    const std::uint64_t length = opened ? s.track.length() : 0;
    if (opened && at >= length) at = loop ? s.track.loop_start() : length;
    if (opened && at < length) opened = s.track.seek(at);
    if (!opened) {
        NNH_LOG_WARN(audio, "music \"%s\" stopped: the reloaded data: %s", what, opened.error().message);
        end_track(i);
        return;
    }
    s.finishing = at >= length;
    s.silent_played = static_cast<double>(heard < length ? heard : at);
    s.submitted = queued + (heard < length ? heard : at); // position() goes on from what the player hears
    if (output() && s.track.channels() != channels) { // the queued buffers had another layout: start over
        platform::stream_stop(i);
        drop_buffer(s);
        const auto params = audio_state().mixer.params(s.volume * s.fade.value(), 0.0f, 1.0f, s.track.rate(),
                                                       AudioGroup::Music);
        platform::stream_start(i, s.track.channels(), params);
        if (effective_paused()) platform::stream_pause(i, true);
        s.submitted = at;
    }
    fill(i);
}

namespace {

void music_shutdown() {
    for (int i = 0; i < platform::kStreams; ++i) close_slot(i);
    g_paused = false;
    reset_stream_stats();
}

void music_mix_changed() {
    for (int i = 0; i < platform::kStreams; ++i) {
        if (!g_slots[i].active) continue;
        send_params(i);
        send_pause(i);
    }
}

void music_frame(Duration delta) {
    if (!g_slots[0].active && !g_slots[1].active) return; // no music: no scope either
    static_assert(platform::kStreams == 2);
    NNH_PROFILE_SCOPE("audio music"); // spec 035 AC-13: what streaming (or copying) costs per frame
    const double seconds = delta.seconds();
    for (int i = 0; i < platform::kStreams; ++i) {
        Slot& s = g_slots[i];
        if (!s.active) continue;
        s.fade.advance(seconds);
        if (s.stopping && s.fade.done()) {
            close_slot(i);
            continue;
        }
        send_params(i);
        if (output()) {
            fill(i, Fill::Budget);
            if (s.finishing && platform::stream_queued(i) == 0) end_track(i);
        } else if (!effective_paused()) {
            s.silent_played += seconds * s.track.rate();
            if (!s.track.loops() && s.silent_played >= static_cast<double>(s.track.length())) end_track(i);
        }
    }
}

constexpr detail::MusicHooks kHooks{music_frame, music_shutdown, music_mix_changed, sound_gone, sound_reloaded};

} // namespace

void register_music() { audio_state().music = &kHooks; }

} // namespace nnh::detail::tracks
