#pragma once
// The subnormal walk (spec 037 FR-15, AC-7): the trap the kit exists for, side by side with its fix. `raw` smooths
// 0.65 towards 0 with `x += (0 - x) * 0.2f`: after about 390 frames the step is too small for a float on the 3DS, and
// the simulator's watch says so with the frame number. `smooth` does the same with nnh::smooth, lands on 0 after 60
// frames and never gets near such a value.

#include <cstdint>

class SubnormalWalk {
public:
    void start(bool raw);
    /// Once per frame while running: one step; logs `walk: <kind> end ...` after 600 frames.
    void update();
    bool running() const { return frames_left_ > 0; }

private:
    float x_ = 0;
    int frames_left_ = 0;
    int landed_at_ = 0;
    bool raw_ = false;
};
