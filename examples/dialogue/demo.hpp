#pragma once
// What the dialogue example's scenes share: the voice clips, the scenes (to move between them), the log channel, the
// star field drawn behind the radio page and the line logger.

#include <cstdint>

#include <nnh/audio.hpp>
#include <nnh/dialogue.hpp>
#include <nnh/events.hpp>
#include <nnh/log.hpp>
#include <nnh/scene.hpp>

NNH_LOG_CHANNEL_EXTERN(demo);

enum Clip { kRadio1, kRadio2, kRadio3, kUrgent, kPilot, kTower, kClipCount };

struct Demo {
    nnh::Sound clips[kClipCount];
    nnh::Scene* radio = nullptr;
    nnh::Scene* pages = nullptr;
    nnh::Scene* cutscene = nullptr;
    nnh::Scene* check = nullptr;
    nnh::Scene* bench = nullptr;
};

/// Queue tags: each page's queue logs under its own name.
enum QueueTag : std::uint32_t { kTagRadio = 1, kTagPages = 2, kTagCutscene = 3 };

/// Logs "<page>: line N started" / "ended (reason)" / "idle" for every queue that publishes (subscribed while alive;
/// the game keeps one).
class LineLog {
public:
    LineLog();

private:
    nnh::Subscription started_, ended_, idle_;
};

/// The name of a line's end.
const char* end_name(nnh::LineEnd why);

/// A scrolling star field (deterministic: integer positions from a fixed seed), drawn on a screen.
void draw_stars(nnh::Screen screen, int frame, int speed);

/// "SELECT: self-check" and "R: bench" are on every page: the page asks for them here.
bool demo_switch(Demo& demo);
