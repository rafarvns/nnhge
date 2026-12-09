#include "bench_scene.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <nnh/assets.hpp>
#include <nnh/build.hpp>
#include <nnh/gfx.hpp>
#include <nnh/input.hpp>
#include <nnh/profile.hpp>
#include <nnh/time.hpp>

namespace {

using nnh::AudioGroup;
namespace audio = nnh::audio;
namespace music = nnh::music;

constexpr int kCases = 6;
constexpr const char* kNames[kCases] = {"mix",           "stream ogg 32k", "stream ogg 32k preloaded", "stream wav 32k",
                                        "stream ogg 16k", "memory"};
constexpr const char* kTracks[kCases] = {nullptr, "music/calm", "music/calm", "bench/wav32k", "bench/ogg16k", nullptr};
constexpr bool kPreload[kCases] = {false, false, true, false, false, false}; // decoding without reads (option F)

/// What a case must meet in Development builds (D74, D75; set from the Old 3DS XL run of 2026-12-09 and accepted by the
/// maintainer): display slots lost per 600 frames (spec 038's FrameMeter: a frame rounded to whole slots; -1 = reported
/// only), the worst frame of the "audio music" and "audio seek" scopes (0 = reported only). A streamed case must also
/// loop. The Ogg decode worst is one or two packets (up to ~8 ms at 32 kHz stereo), not the plan's 4 ms. The cases that
/// read the card while they play are judged again since D75 (the read-ahead thread): their reads should be copies, so an
/// Ogg case's music worst is its decoding's (the preloaded case's 8.5 ms) and the WAV case's a 16 KB copy (2 ms: the
/// plan's line between a copy and a read); confirmed by the console run of 2026-12-09 (every case 0 slots lost).
struct Target {
    int lost_per_600;
    double music_worst_ms;
    double seek_worst_ms;
};
constexpr Target kTargets[kCases] = {
    {0, 0, 0},
    {1, 8.5, 5.0}, // Ogg 32 kHz, streamed (before D75: 7 lost of 631, music worst 15.4 ms: a read in the frame)
    {1, 8.5, 5.0}, // Ogg 32 kHz, preloaded: decoding alone (console: 0 lost, music worst 7.8 ms)
    {1, 2.0, 5.0}, // WAV (before D75: 1 lost of 598, music worst 11.5 ms: one read per buffer)
    {1, 8.5, 5.0}, // Ogg 16 kHz, streamed (before D75: 2 lost of 598, music worst 11.3 ms)
    {0, 0, 0},
};

double ms(std::int64_t ns) { return static_cast<double>(ns) / 1e6; }
double us(std::int64_t ns) { return static_cast<double>(ns) / 1e3; }

/// The previous frame's time in a profile scope (0 without it: the scopes exist in Debug and Development builds).
std::int64_t scope_ns(const char* name) {
    nnh::profile::ScopeStats scopes[nnh::profile::kMaxScopes];
    const int n = nnh::profile::slowest(scopes, nnh::profile::kMaxScopes);
    for (int i = 0; i < n; ++i) {
        if (std::strcmp(scopes[i].name, name) == 0) return scopes[i].total.ns;
    }
    return 0;
}

/// One whole-file read of the WAV through assets::load: what the platform's reads cost per KB, without streaming.
void time_one_load() {
    const nnh::Duration start = nnh::time::now();
    auto data = nnh::assets::load("bench/wav32k.wav");
    const std::int64_t took = (nnh::time::now() - start).ns;
    if (!data) return (void)NNH_LOG_ERROR(demo, "audio io: %s", data.error().message);
    NNH_LOG_INFO(demo, "audio io: %u KB in %.2f ms", static_cast<unsigned>(data.value().size() / 1024), ms(took));
}

} // namespace

void BenchScene::Part::add(std::int64_t ns, int frame) {
    sum += ns;
    if (ns > worst) {
        worst = ns;
        at = frame;
    }
}

void BenchScene::on_enter() {
    const char* frames = std::getenv("AUDIO_BENCH_FRAMES");
    frames_per_case_ = frames != nullptr && std::atoi(frames) > 0 ? std::atoi(frames) : 600;
    case_ = 0;
    failed_ = done_ = false;
    remove_speech_rules(); // the bench moves the ducks itself
    music::set_read_ahead_check(false); // D75's byte check doubles the reads: never while timing (verify.nnhs checks)
    audio::set_paused(AudioGroup::Dialogue, true); // a line the speech page was playing waits
    if (!demo_.memory_track.valid()) demo_.memory_track = load("music/memory");
    voices_[0] = audio::play(demo_.wind, {.volume = 0.4f, .loop = true});
    voices_[1] = audio::play(demo_.lines[0], {.volume = 0.3f, .loop = true, .group = AudioGroup::Interface});
    voices_[2] = audio::play(demo_.chime, {.volume = 0.2f, .loop = true});
    NNH_LOG_INFO(demo, "audio bench: started (%d frames per case)", frames_per_case_);
    time_one_load();
    start_case();
}

void BenchScene::on_exit() {
    for (nnh::Voice v : voices_) audio::stop(v);
    music::stop();
    audio::release_duck(AudioGroup::Music);
    audio::release_duck(AudioGroup::Effects);
    audio::set_paused(AudioGroup::Dialogue, false);
    add_speech_rules();
}

void BenchScene::start_case() {
    frame_ = 0;
    meter_.reset();
    sum_ns_ = worst_ns_ = mix_ns_ = music_ns_ = 0;
    music_part_ = read_ = decode_ = seek_ = decode_only_ = Part{};
    whole_fills_ = most_decoded_ = 0;
    first_whole_at_ = most_decoded_at_ = -1;
    worst_at_ = 0;
    looped_at_ = -1;
    last_position_ = 0;
    const auto played = kTracks[case_] != nullptr ? music::play(kTracks[case_], {.preload = kPreload[case_]})
                                                   : music::play(demo_.memory_track);
    if (!played) {
        NNH_LOG_ERROR(demo, "audio bench: %s", played.error().message);
        failed_ = true;
    }
    music::reset_stream_stats(); // what the frame loop does from now on (play() itself isn't counted)
}

bool BenchScene::case_over() const {
    const bool streamed = kTracks[case_] != nullptr;
    if (frame_ < frames_per_case_) return false;
    return !streamed || looped_at_ >= 0 || frame_ >= 3 * frames_per_case_; // a streamed case waits for its loop
}

void BenchScene::finish_case() {
    const std::int64_t timed = frame_ > 2 ? frame_ - 2 : 1;
    const std::int64_t avg = sum_ns_ / timed;
    const nnh::profile::MeterCounts& m = meter_.counts();
    NNH_LOG_INFO(demo, "audio bench: %s avg %.2f worst %.2f lost %d/%d stalls %d mix %.1f music %.1f loop f%d",
                 kNames[case_], ms(avg), ms(worst_ns_), m.slots_lost, m.frames, m.stalls, us(mix_ns_ / timed),
                 us(music_ns_ / timed), looped_at_);
    NNH_LOG_INFO(demo,
                 "audio parts: %s worst frame f%d music worst %.2f (f%d) read %.2f/%.2f decode %.2f/%.2f seek %.2f (f%d)",
                 kNames[case_], worst_at_, ms(music_part_.worst), music_part_.at, ms(read_.sum / timed), ms(read_.worst),
                 ms(decode_.sum / timed), ms(decode_.worst), ms(seek_.worst), seek_.at);
    const music::StreamStats stats = music::stream_stats();
    NNH_LOG_INFO(demo, "audio fills: %s whole %u (f%d) queued min %d decoded max %u (f%d) decode-only %.2f (f%d)",
                 kNames[case_], static_cast<unsigned>(stats.whole_fills), first_whole_at_,
                 static_cast<int>(stats.least_queued), static_cast<unsigned>(stats.most_in_a_frame), most_decoded_at_,
                 ms(decode_only_.worst), decode_only_.at);
    NNH_LOG_INFO(demo, "audio ahead: %s hits %u waits %u misses %u slowest miss %.2f ms", kNames[case_], // D75
                 static_cast<unsigned>(stats.ahead_hits), static_cast<unsigned>(stats.ahead_waits),
                 static_cast<unsigned>(stats.ahead_misses), ms(stats.slowest_miss_ns));
    const Target& target = kTargets[case_];
    const int allowed = target.lost_per_600 < 0 ? m.slots_lost : target.lost_per_600 * ((m.frames + 599) / 600);
    const bool slow_music = target.music_worst_ms > 0 && ms(music_part_.worst) > target.music_worst_ms;
    const bool slow_seek = target.seek_worst_ms > 0 && ms(seek_.worst) > target.seek_worst_ms;
    const bool no_loop = kTracks[case_] != nullptr && looped_at_ < 0;
    const bool wrong = stats.ahead_mismatches > 0; // only with the byte check on (off here: verify.nnhs turns it on)
    if (m.slots_lost > allowed || slow_music || slow_seek || no_loop || wrong) {
        failed_ = true;
        NNH_LOG_WARN(demo,
                     "audio target: %s lost %d (at most %d), music worst %.2f ms (at most %.2f), seek worst %.2f ms "
                     "(at most %.2f), looped %s, wrong bytes %u",
                     kNames[case_], m.slots_lost, allowed, ms(music_part_.worst), target.music_worst_ms, ms(seek_.worst),
                     target.seek_worst_ms, kTracks[case_] == nullptr ? "n/a" : no_loop ? "no" : "yes",
                     static_cast<unsigned>(stats.ahead_mismatches));
    }
    if (++case_ == kCases) {
        done_ = true; // the verdict follows next frame: a script expects one line per frame
        return;
    }
    start_case();
}

void BenchScene::update() {
    if (nnh::input::pressed(nnh::Button::Start)) return nnh::scenes::pop();
    if (done_) {
        const bool judged = nnh::build::flavor() == nnh::build::Flavor::Development;
        NNH_LOG_INFO(demo, "audio bench: %s", !judged ? "done (not judged in Debug)" : failed_ ? "FAIL" : "PASS");
        return nnh::scenes::pop();
    }
    if (case_ == 0 && frame_ % 40 == 0) { // both ducks always moving: down over 0.3 s, up over 0.3 s
        const bool down = frame_ % 80 == 0;
        for (AudioGroup g : {AudioGroup::Music, AudioGroup::Effects}) {
            if (down) audio::duck(g, {.level = 0.3f, .attack = 0.3f, .hold = 0.0f, .release = 0.3f});
            else audio::release_duck(g);
        }
    }
    if (frame_ > 1) { // the first two frames of a case settle
        const std::int64_t d = nnh::time::delta().ns;
        sum_ns_ += d;
        if (d > worst_ns_) { // delta and the scopes are the previous frame's
            worst_ns_ = d;
            worst_at_ = frame_ - 1;
        }
        meter_.update(); // the same interval, rounded to whole display slots
        mix_ns_ += scope_ns("audio mix");
        const std::int64_t music = scope_ns("audio music");
        music_ns_ += music;
        music_part_.add(music, frame_ - 1);
        const std::int64_t decode = scope_ns("audio decode"), read = scope_ns("audio read"), seek = scope_ns("audio seek");
        read_.add(read, frame_ - 1);
        decode_.add(decode, frame_ - 1);
        seek_.add(seek, frame_ - 1);
        decode_only_.add(decode - read - seek, frame_ - 1); // read and seek run inside decode
    }
    const music::StreamStats stats = music::stream_stats(); // what the last frame loop added
    if (stats.whole_fills > whole_fills_ && first_whole_at_ < 0) first_whole_at_ = frame_ > 0 ? frame_ - 1 : 0;
    whole_fills_ = stats.whole_fills;
    if (stats.most_in_a_frame > most_decoded_) most_decoded_at_ = frame_ > 0 ? frame_ - 1 : 0;
    most_decoded_ = stats.most_in_a_frame;
    const float position = music::position();
    if (looped_at_ < 0 && position < last_position_) looped_at_ = frame_; // back to the loop point
    last_position_ = position;
    ++frame_;
    if (case_over()) finish_case();
}

void BenchScene::draw() {
    char line[64];
    std::snprintf(line, sizeof line, "audio bench: %s  %d/%d", done_ ? "done" : kNames[case_], frame_, frames_per_case_);
    nnh::gfx::draw_text(nnh::Screen::Bottom, {12, 220}, line, {.layer = 9});
}
