#pragma once
// The pages page (spec 036 AC-7, FR-9 – FR-12): one long line without a voice, at a fixed pace of one character per
// frame, in a box of three rows: dialogue::draw_subtitle shows the page that holds the last visible character, so the
// pages turn by themselves and no word jumps between lines while it comes in. The page is logged when it changes. A
// shows the line whole (its last page), then ends it. 30 frames after the queue is idle, a fade goes to the cutscene.

#include "demo.hpp"

class PagesScene : public nnh::Scene {
public:
    explicit PagesScene(Demo& demo);
    void on_enter() override;
    void update() override;
    void draw() override;

private:
    Demo& demo_;
    nnh::DialogueQueue queue_;
    int idle_frames_ = 0;
    int page_ = -1;
};
