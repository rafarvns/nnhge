// approach and smooth for float (spec 037 FR-5, FR-6; T3.1): the first game's reproduction lands and never meets a
// subnormal, large values land, a landed value stays, approach never passes its target.

#include "nnh/smooth.hpp"
#include "test.hpp"

#include <cmath>

NNH_TEST(smooth_lands_the_game_reproduction) {
    // FB-020: x = 0.65 smoothed towards 0 with factor 0.2. The raw `x += (0 - x) * 0.2f` walks down to 2^-148 on a PC.
    float x = 0.65f;
    int landed_at = -1;
    for (int frame = 1; frame <= 1000; ++frame) {
        x = nnh::smooth(x, 0.0f, 0.2f);
        CHECK(std::fpclassify(x) != FP_SUBNORMAL);
        if (x == 0.0f && landed_at < 0) landed_at = frame;
        if (landed_at >= 0) CHECK(x == 0.0f); // and stays
    }
    CHECK(x == 0.0f);
    CHECK(landed_at == 60); // 0.65 * 0.8^60 = 9.9e-7 <= 1e-6: the number on the API page
}

NNH_TEST(smooth_lands_without_progress_near_1000) {
    // Near 1,000 a float's step is 6e-5: the absolute snap of 1e-6 alone would never be reached.
    float x = 900.0f;
    int frames = 0;
    while (x != 1000.0f && frames < 1000) {
        const float before = x;
        x = nnh::smooth(x, 1000.0f, 0.1f);
        CHECK(x > before && x <= 1000.0f);
        ++frames;
    }
    CHECK(x == 1000.0f);
    CHECK(frames < 200);
    x = 4.0e9f; // from above, with huge values
    for (int i = 0; i < 2000; ++i) x = nnh::smooth(x, -4.0e9f, 0.05f);
    CHECK(x == -4.0e9f);
}

NNH_TEST(smooth_stays_on_the_target) {
    CHECK(nnh::smooth(5.0f, 5.0f, 0.3f) == 5.0f);
    CHECK(nnh::smooth(0.0f, 0.0f, 0.3f) == 0.0f);
    CHECK(nnh::smooth(1.0f, 2.0f, 1.0f) == 2.0f);             // factor 1: there at once
    CHECK(nnh::smooth(1.0f, 1.0000005f, 0.5f) == 1.0000005f); // already within the snap
    CHECK(nnh::smooth(0.0f, 10.0f, 0.5f) == 5.0f);
    CHECK(nnh::smooth(0.0f, 1.0f, 0.5f, 0.6f) == 1.0f); // a snap of the game's own
    float x = -3.0f;                                    // the smallest documented factor lands too
    for (int i = 0; i < 4000000 && x != 7.0f; ++i) x = nnh::smooth(x, 7.0f, 1.0f / 65536.0f);
    CHECK(x == 7.0f);
    static_assert(nnh::smooth(0.0f, 8.0f, 0.25f) == 2.0f); // usable at compile time
}

NNH_TEST(approach_never_passes) {
    float x = 0.0f;
    for (int i = 0; i < 100; ++i) {
        const float before = x;
        x = nnh::approach(x, 1.0f, 0.03f);
        CHECK(x >= before && x <= 1.0f);
    }
    CHECK(x == 1.0f);
    CHECK(nnh::approach(1.0f, 1.0f, 0.5f) == 1.0f);
    CHECK(nnh::approach(0.0f, 10.0f, 4.0f) == 4.0f);
    CHECK(nnh::approach(0.0f, -10.0f, 4.0f) == -4.0f);
    CHECK(nnh::approach(8.0f, 10.0f, 4.0f) == 10.0f); // within a step: exactly the target
    CHECK(nnh::approach(3.0f, 10.0f, 0.0f) == 3.0f);  // no step: unchanged
    CHECK(nnh::approach(3.0f, 10.0f, -1.0f) == 3.0f);
    x = 1000.0f; // downwards, with a step that is not a divisor of the distance
    for (int i = 0; i < 3000; ++i) {
        x = nnh::approach(x, -1000.0f, 0.7f);
        CHECK(x >= -1000.0f);
    }
    CHECK(x == -1000.0f);
}
