#pragma once
// The radio page (spec 036 AC-7): a conversation over a moving star field. Three voiced lines are queued; 40 frames into
// the second, an urgent voiced line cuts in (the waiting line is dropped), then a voiced and a text-only line follow.
// The bottom screen shows the line with dialogue::draw_subtitle. A ends the line showing (the first press shows it
// whole); Y starts the conversation again. When the queue has been idle for 30 frames, a fade goes to the pages page.

#include "demo.hpp"

class RadioScene : public nnh::Scene {
public:
    explicit RadioScene(Demo& demo);
    void on_enter() override;
    void update() override;
    void draw() override;

private:
    void start();

    Demo& demo_;
    nnh::DialogueQueue queue_;
    int frame_ = 0;
    int idle_frames_ = 0;
    bool cut_ = false;
};
