#pragma once
// The foundation example's frame instruments (spec 038): the engine's frame meter, the frame's parts, the operator new
// count (the example is built with COUNT_NEW) and the headroom probe, under the top screen's text. X runs the news
// check: one new per frame for 600 frames, then "news: 1 per frame, 600 over 600 frames" (AC-7). Y starts a probe.

#include <cstdint>
#include <nnh/gfx.hpp>
#include <nnh/profile.hpp>

class Instruments {
public:
    /// Starts the news check (also X).
    void start_news();
    /// Once per frame, after nnh::frame(): the meter, X and Y, the news check.
    void update();
    /// The instruments from `y` down.
    void draw(nnh::Screen screen, int y) const;

private:
    void news_frame();

    nnh::profile::FrameMeter meter_;
    int news_left_ = 0;      ///< frames of the news check still to run
    int news_frames_ = 0;    ///< frames whose count was read
    std::uint32_t news_min_ = 0, news_max_ = 0;
    std::uint64_t news_mark_ = 0;
    int* kept_ = nullptr;    ///< the news check's allocation of the frame (deleted the next frame)
};
