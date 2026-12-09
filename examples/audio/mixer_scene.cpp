#include "mixer_scene.hpp"

#include <cstdio>
#include <nnh/gfx.hpp>
#include <nnh/input.hpp>
#include <nnh/transition.hpp>

namespace {

using nnh::AudioGroup;
using nnh::Button;
using nnh::Screen;
namespace audio = nnh::audio;
namespace music = nnh::music;

/// The volume rows: master, then the three groups.
constexpr const char* kRows[] = {"Master", "Effects", "Music", "Dialogue"};
constexpr AudioGroup kGroups[] = {AudioGroup::Effects, AudioGroup::Effects, AudioGroup::Music, AudioGroup::Dialogue};

float row_volume(int row) { return row == 0 ? audio::master_volume() : audio::volume(kGroups[row]); }

void change_volume(int row, float delta) {
    float v = row_volume(row) + delta;
    v = v < 0 ? 0 : (v > 1 ? 1 : v);
    if (row == 0) {
        audio::set_master_volume(v);
    } else {
        audio::set_volume(kGroups[row], v);
    }
}

void draw_bottom() {
    nnh::gfx::draw_text(Screen::Bottom, {12, 16},
                        "A  jump          B  coin\n"
                        "X  hit (hold: rapid fire)\n"
                        "Y  chime (Dialogue group)\n\n"
                        "L  calm track    R  action track\n"
                        "   (2 s crossfade; the intro\n"
                        "    plays once, then it loops)\n\n"
                        "Up/Down   choose a volume\n"
                        "Left/Right  change it\n\n"
                        "SELECT  pause effects\n"
                        "START   exit\n\n"
                        "SELECT + L  frame time overlay");
}

} // namespace

void MixerScene::on_enter() {
    on_sound_ = nnh::events::subscribe<nnh::SoundFinished>([this](const nnh::SoundFinished&) { ++sounds_finished_; });
    on_music_ = nnh::events::subscribe<nnh::MusicFinished>([this](const nnh::MusicFinished&) { ++music_finished_; });
    track_ = "calm";
    if (auto played = music::play("music/calm", {.fade_in = 0.5f}); !played) {
        NNH_LOG_ERROR(demo, "%s", played.error().message);
    }
    NNH_LOG_INFO(demo, "mixer: page");
}

void MixerScene::on_exit() {
    on_sound_ = {};
    on_music_ = {};
}

void MixerScene::update() {
    if (nnh::input::pressed(Button::Start)) return nnh::scenes::pop();
    if (nnh::input::touch_started() && demo_.speech != nullptr) { // spec 035: the speech page
        nnh::transition::replace(*demo_.speech, {.effect = nnh::transition::fade(), .out = nnh::Frames{20},
                                                 .in = nnh::Frames{20}});
        return;
    }
    if (nnh::input::pressed(Button::A)) audio::play(demo_.jump);
    if (nnh::input::pressed(Button::B)) audio::play(demo_.coin, {.pitch = 1.0f});
    if (nnh::input::held(Button::X) && rapid_++ % 5 == 0) {
        // Low priority and a varying pitch: overlapping voices, replaced when they run out.
        audio::play(demo_.hit, {.volume = 0.7f, .pitch = 0.8f + 0.1f * static_cast<float>(rapid_ % 5), .priority = 50});
    }
    if (!nnh::input::held(Button::X)) rapid_ = 0;
    if (nnh::input::pressed(Button::Y)) audio::play(demo_.chime, {.group = AudioGroup::Dialogue});
    // SELECT + L toggles the debug overlay (frame time with music playing): not a demo action.
    const bool overlay_combo = nnh::input::held(Button::Select) && nnh::input::held(Button::L);
    if (nnh::input::pressed(Button::L) && !overlay_combo) {
        track_ = "calm";
        (void)music::crossfade("music/calm", 2.0f);
    }
    if (nnh::input::pressed(Button::R)) {
        track_ = "action";
        (void)music::crossfade("music/action", 2.0f);
    }
    if (nnh::input::pressed(Button::Up)) selected_ = (selected_ + 3) % 4;
    if (nnh::input::pressed(Button::Down)) selected_ = (selected_ + 1) % 4;
    if (nnh::input::pressed(Button::Left)) change_volume(selected_, -0.1f);
    if (nnh::input::pressed(Button::Right)) change_volume(selected_, 0.1f);
    if (nnh::input::pressed(Button::Select) && !overlay_combo) {
        audio::set_paused(AudioGroup::Effects, !audio::paused(AudioGroup::Effects));
    }
}

void MixerScene::draw() {
    using nnh::gfx::draw_text;
    draw_text(Screen::Top, {200, 8}, "NNHGE Audio", {.color = nnh::rgb(255, 210, 80), .scale = 2,
                                                     .align = nnh::TextAlign::Center, .shadow = true});
    char line[96];
    std::snprintf(line, sizeof line, "Music: %s  %.1f s%s", track_, static_cast<double>(music::position()),
                  music::playing() ? "" : "  (stopped)");
    draw_text(Screen::Top, {16, 40}, line);
    draw_text(Screen::Top, {16, 54}, audio::available() ? "Audio output: yes" : "Audio output: none (silent)",
              {.color = audio::available() ? nnh::rgb(120, 220, 120) : nnh::rgb(240, 120, 120)});
    for (int row = 0; row < 4; ++row) {
        const float y = 84.0f + static_cast<float>(row) * 26.0f;
        const bool on = row == selected_;
        draw_text(Screen::Top, {16, y + 4}, kRows[row], {.color = on ? nnh::colors::yellow : nnh::colors::white});
        nnh::gfx::draw_rect(Screen::Top, {110, y, 204, 16}, on ? nnh::colors::yellow : nnh::colors::gray);
        nnh::gfx::fill_rect(Screen::Top, {112, y + 2, 200 * row_volume(row), 12}, nnh::rgb(80, 160, 255));
        if (row == 1 && audio::paused(AudioGroup::Effects)) draw_text(Screen::Top, {324, y + 4}, "PAUSED");
    }
    std::snprintf(line, sizeof line, "SoundFinished: %d   MusicFinished: %d", sounds_finished_, music_finished_);
    draw_text(Screen::Top, {16, 196}, line, {.color = nnh::colors::gray});
    draw_bottom();
}
