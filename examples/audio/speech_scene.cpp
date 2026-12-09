#include "speech_scene.hpp"

#include <cstdio>
#include <nnh/app.hpp>
#include <nnh/gfx.hpp>
#include <nnh/input.hpp>
#include <nnh/transition.hpp>

namespace {

using nnh::AudioGroup;
using nnh::Button;
using nnh::Screen;
namespace audio = nnh::audio;
namespace music = nnh::music;

constexpr const char* kSubtitles[3] = {"KITE: Tower, Kite. Requesting a low pass.",
                                       "TOWER: Kite, granted. Mind the crosswind.",
                                       "KITE: Copy. Going in low and slow."};
constexpr const char* kGroupNames[nnh::kAudioGroupCount] = {"Effects", "Music", "Dialogue", "Interface"};
constexpr nnh::Frames kLeaveOut{40};
// The 3DS's DSP takes a pause at its next audio frame (about 5 ms each): up to ~10 ms more plays after set_paused(),
// and position() follows the output. Three frames later the pause has landed everywhere; from then on it must hold.
constexpr std::uint64_t kPauseSettle = 3;

void draw_bottom() {
    nnh::gfx::draw_text(Screen::Bottom, {12, 16},
                        "A  talk: three lines in a row\n"
                        "B  cut to the next line\n"
                        "X  pause / resume the channel\n"
                        "Y  a click (Interface group)\n\n"
                        "While someone talks, Music ducks\n"
                        "to 0.3 and Effects to 0.5.\n\n"
                        "L  back to the mixer page\n"
                        "   (fades the wind and the track)\n"
                        "R  bench    SELECT  self-check\n"
                        "Down  read-ahead, HOME, sleep\n"
                        "START  exit");
}

} // namespace

void SpeechScene::on_enter() {
    // FR-9: the track's facts before loading it (a loading screen's numbers).
    if (auto facts = audio::sound_info("music/memory")) {
        track_info_ = facts.value();
        NNH_LOG_INFO(demo, "speech: memory track %u frames %u Hz %d ch %.2f s %u bytes fits %s", track_info_.frames,
                     track_info_.rate, track_info_.channels, static_cast<double>(track_info_.seconds),
                     static_cast<unsigned>(track_info_.bytes), track_info_.fits() ? "yes" : "no");
    } else {
        NNH_LOG_ERROR(demo, "speech: %s", facts.error().message);
    }
    if (!demo_.memory_track.valid()) demo_.memory_track = load("music/memory");
    if (auto played = music::crossfade(demo_.memory_track, 1.0f); !played) {
        NNH_LOG_ERROR(demo, "speech: %s", played.error().message);
    }
    wind_ = audio::play(demo_.wind, {.volume = 0.6f, .loop = true});
    add_speech_rules();
    on_sound_ = nnh::events::subscribe<nnh::SoundFinished>([this](const nnh::SoundFinished& e) { on_finished(e); });
    line_ = -1;
    talking_ = ducked_logged_ = false;
    ended_frame_ = 0;
    paused_at_ = held_at_ = -1.0f;
    paused_frame_ = 0;
    NNH_LOG_INFO(demo, "speech: page");
}

void SpeechScene::on_exit() {
    remove_speech_rules();
    radio_.stop();
    audio::stop(wind_);
    on_sound_ = {};
}

void SpeechScene::start_line(int index) {
    line_ = index;
    line_voice_ = radio_.play(demo_.lines[index]);
    NNH_LOG_INFO(demo, "speech: line %d started (%.2f s)", index + 1, static_cast<double>(demo_.lines[index].duration()));
}

void SpeechScene::on_finished(const nnh::SoundFinished& e) {
    if (!(e.voice == line_voice_)) return;
    NNH_LOG_INFO(demo, "speech: line %d finished", line_ + 1);
    if (line_ < 2) return start_line(line_ + 1); // the next one, when this one ends
    talking_ = false;
    ended_frame_ = nnh::frame_count();
}

void SpeechScene::toggle_pause() {
    const bool pause = !radio_.paused();
    radio_.set_paused(pause);
    if (pause) {
        paused_at_ = radio_.position();
        held_at_ = -1.0f;
        paused_frame_ = nnh::frame_count();
        NNH_LOG_INFO(demo, "speech: channel paused at %.3f s", static_cast<double>(paused_at_));
        return;
    }
    const float at = radio_.position();
    paused_frame_ = 0;
    if (held_at_ < 0.0f) { // resumed before the pause landed: nothing to judge
        NNH_LOG_INFO(demo, "speech: channel resumed at %.3f s (paused for under %d frames)", static_cast<double>(at),
                     static_cast<int>(kPauseSettle));
        return;
    }
    NNH_LOG_INFO(demo, "speech: channel resumed at %.3f s (%s)", static_cast<double>(at),
                 at == held_at_ ? "held" : "MOVED while paused");
}

void SpeechScene::leave() {
    const float seconds = nnh::transition::seconds(kLeaveOut);
    if (!nnh::transition::replace(*demo_.mixer, {.effect = nnh::transition::fade(), .out = kLeaveOut,
                                                 .in = nnh::Frames{24}})) {
        return;
    }
    audio::fade_out(wind_, seconds); // both fade during the transition's out, while no scene updates (FR-4)
    music::stop(seconds);
    NNH_LOG_INFO(demo, "speech: leaving (fading over %.2f s)", static_cast<double>(seconds));
}

void SpeechScene::log_ducks() {
    const float m = audio::duck_level(AudioGroup::Music), fx = audio::duck_level(AudioGroup::Effects);
    if (talking_ && !ducked_logged_ && m == 0.3f && fx == 0.5f) {
        ducked_logged_ = true;
        NNH_LOG_INFO(demo, "speech: ducked music %.2f effects %.2f", static_cast<double>(m), static_cast<double>(fx));
    }
    if (ended_frame_ != 0 && m == 1.0f && fx == 1.0f) {
        NNH_LOG_INFO(demo, "speech: released music 1.00 effects 1.00, %llu frames after the last line",
                     static_cast<unsigned long long>(nnh::frame_count() - ended_frame_ + 1));
        ended_frame_ = 0;
    }
}

void SpeechScene::update() {
    if (nnh::input::pressed(Button::Start)) return nnh::scenes::pop();
    if (nnh::input::pressed(Button::A) && !talking_) {
        talking_ = true;
        ducked_logged_ = false;
        ended_frame_ = 0;
        start_line(0);
    }
    if (nnh::input::pressed(Button::B) && talking_ && line_ < 2) {
        NNH_LOG_INFO(demo, "speech: cut to line %d", line_ + 2);
        start_line(line_ + 1); // the channel replaces the line (a 30 ms cut fade, no SoundFinished)
    }
    if (nnh::input::pressed(Button::X)) toggle_pause();
    if (paused_frame_ != 0 && held_at_ < 0.0f && nnh::frame_count() >= paused_frame_ + kPauseSettle) {
        held_at_ = radio_.position(); // AC-5: from here to the resume the position must not move
        NNH_LOG_INFO(demo, "speech: channel held at %.3f s (%.0f ms after the pause call)", static_cast<double>(held_at_),
                     static_cast<double>((held_at_ - paused_at_) * 1000.0f));
    }
    if (nnh::input::pressed(Button::Y)) audio::play(demo_.coin, {.volume = 0.5f, .pitch = 2.0f, .group = AudioGroup::Interface});
    if (nnh::input::pressed(Button::L)) return leave();
    if (nnh::input::pressed(Button::R) && demo_.bench != nullptr) return nnh::scenes::push(*demo_.bench);
    if (nnh::input::pressed(Button::Select) && demo_.check != nullptr) return nnh::scenes::push(*demo_.check);
    if (nnh::input::pressed(Button::Down) && demo_.suspend != nullptr) return nnh::scenes::push(*demo_.suspend);
    log_ducks();
}

void SpeechScene::draw() {
    using nnh::gfx::draw_text;
    draw_text(Screen::Top, {200, 8}, "Speech and ducking", {.color = nnh::rgb(255, 210, 80), .scale = 2,
                                                            .align = nnh::TextAlign::Center, .shadow = true});
    char line[96];
    std::snprintf(line, sizeof line, "Music from memory  %.1f s%s", static_cast<double>(music::position()),
                  music::playing() ? "" : "  (stopped)");
    draw_text(Screen::Top, {16, 40}, line);
    std::snprintf(line, sizeof line, "memory.ogg: %.1f s, %u KB decoded (%s)", static_cast<double>(track_info_.seconds),
                  static_cast<unsigned>(track_info_.bytes / 1024), track_info_.fits() ? "fits" : "too big");
    draw_text(Screen::Top, {16, 54}, line, {.color = nnh::colors::gray});
    for (int g = 0; g < nnh::kAudioGroupCount; ++g) {
        const float y = 76.0f + static_cast<float>(g) * 20.0f;
        const float d = audio::duck_level(static_cast<AudioGroup>(g));
        draw_text(Screen::Top, {16, y + 2}, kGroupNames[g]);
        nnh::gfx::draw_rect(Screen::Top, {110, y, 204, 14}, nnh::colors::gray);
        nnh::gfx::fill_rect(Screen::Top, {112, y + 2, 200 * d, 10}, d < 1.0f ? nnh::rgb(255, 150, 60) : nnh::rgb(80, 160, 255));
        std::snprintf(line, sizeof line, "%.2f", static_cast<double>(d));
        draw_text(Screen::Top, {324, y + 2}, line);
    }
    if (line_ >= 0 && radio_.playing()) {
        std::snprintf(line, sizeof line, "Channel: line %d/3  %.2f / %.2f s%s", line_ + 1,
                      static_cast<double>(radio_.position()), static_cast<double>(demo_.lines[line_].duration()),
                      radio_.paused() ? "  PAUSED" : "");
        draw_text(Screen::Top, {16, 166}, line);
        draw_text(Screen::Top, {16, 190}, kSubtitles[line_], {.color = nnh::rgb(255, 255, 160)});
    } else {
        draw_text(Screen::Top, {16, 166}, talking_ ? "Channel: ..." : "Channel: quiet (A: talk)", {.color = nnh::colors::gray});
    }
    draw_bottom();
}
