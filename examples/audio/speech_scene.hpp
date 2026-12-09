#pragma once
// The speech page (spec 035 AC-11): a looping track played from memory (its facts read first, without loading), an
// ambience loop on a voice, three radio lines on a SoundChannel played one after the other on SoundFinished, duck rules
// (Dialogue lowers Music to 0.3 and Effects to 0.5), a pause that holds the channel, and a scene transition back to
// the mixer page that fades the ambience (fade_out) and the track (music::stop with a fade).
//   A  talk (the three lines)   B  cut to the next line   X  pause / resume the channel   Y  a click (Interface)
//   L  back to the mixer page (a 40-frame fade)   R  the bench   SELECT  the self-check   START  exit

#include <nnh/events.hpp>

#include "demo.hpp"

class SpeechScene : public nnh::Scene {
public:
    explicit SpeechScene(Demo& demo) : demo_(demo) {}
    void on_enter() override;
    void on_exit() override;
    void update() override;
    void draw() override;

private:
    void start_line(int index);
    void on_finished(const nnh::SoundFinished& e);
    void toggle_pause();
    void leave();
    void log_ducks();

    Demo& demo_;
    nnh::SoundChannel radio_{{.cut_fade = 0.03f}};
    nnh::Voice line_voice_{};
    nnh::Voice wind_{};
    nnh::SoundInfo track_info_{};
    int line_ = -1;           ///< the line playing (or last played), -1 before the first
    bool talking_ = false;
    bool ducked_logged_ = false;
    std::uint64_t ended_frame_ = 0; ///< the frame the last line ended (0: not waiting for the release)
    float paused_at_ = -1.0f;      ///< position() in the frame the channel was paused
    float held_at_ = -1.0f;        ///< position() once the pause has landed (kPauseSettle frames later)
    std::uint64_t paused_frame_ = 0; ///< the frame it was paused (0: not paused by X)
    nnh::Subscription on_sound_;
};
