#pragma once
// The cutscene page (spec 036 AC-7, FR-13 – FR-16): a cinematic mode bound to the scene brings the bars in and takes
// the controls; A advances the queue's lines (through the mode), START asks for a skip. The game's skip is a fade
// (spec 023's cover): while covered, the lines are cleared and the mode ends; the ship is docked. Without a skip, the
// mode ends after the last line. Then "A: again" goes back to the radio page.

#include "demo.hpp"

class CutsceneScene : public nnh::Scene {
public:
    explicit CutsceneScene(Demo& demo);
    void on_enter() override;
    void update() override;
    void draw() override;

private:
    void finish(const char* how);

    Demo& demo_;
    nnh::DialogueQueue queue_;
    nnh::Cinematic mode_;
    nnh::Subscription started_, ended_;
    int frame_ = 0;
    bool over_ = false;
    bool skipping_ = false;
};
