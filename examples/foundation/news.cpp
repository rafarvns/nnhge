#include "news.hpp"

#include <cstdio>
#include <nnh/debug.hpp>
#include <nnh/input.hpp>
#include <nnh/log.hpp>

NNH_LOG_CHANNEL_EXTERN(demo);

namespace {
constexpr int kNewsFrames = 600;
} // namespace

void Instruments::start_news() {
    if (news_left_ > 0 || news_frames_ > 0) return;
    news_left_ = kNewsFrames;
    news_frames_ = 0;
    news_min_ = 0xFFFFFFFFu;
    news_max_ = 0;
    news_mark_ = nnh::profile::new_calls();
    NNH_LOG_INFO(demo, "news: started (%s)", nnh::profile::counting_new() ? "counting" : "not counting");
}

void Instruments::news_frame() {
    if (news_left_ < kNewsFrames) { // the frame before allocated once: read it
        const std::uint32_t n = nnh::profile::new_calls_last_frame();
        if (n < news_min_) news_min_ = n;
        if (n > news_max_) news_max_ = n;
        ++news_frames_;
    }
    if (news_left_ > 0) {
        delete kept_;
        kept_ = new int(news_left_--); // the one new of this frame
        return;
    }
    const std::uint64_t total = nnh::profile::new_calls() - news_mark_;
    if (news_min_ == news_max_)
        NNH_LOG_INFO(demo, "news: %u per frame, %llu over %d frames", static_cast<unsigned>(news_min_),
                     static_cast<unsigned long long>(total), news_frames_);
    else
        NNH_LOG_WARN(demo, "news: %u..%u per frame, %llu over %d frames", static_cast<unsigned>(news_min_),
                     static_cast<unsigned>(news_max_), static_cast<unsigned long long>(total), news_frames_);
    delete kept_;
    kept_ = nullptr;
    news_frames_ = 0;
}

void Instruments::update() {
    meter_.update();
    if (nnh::input::pressed(nnh::Button::X)) start_news();
    if (nnh::input::pressed(nnh::Button::Y) && nnh::profile::headroom_start()) NNH_LOG_INFO(demo, "headroom: started");
    if (news_left_ > 0 || news_frames_ > 0) news_frame();
}

void Instruments::draw(nnh::Screen screen, int y) const {
    const int line = nnh::debug::line_height();
    const nnh::profile::MeterCounts& c = meter_.counts();
    nnh::debug::printf(screen, 8, y, "meter: %d frames, %d lost, %d late, %d stalls", c.frames, c.slots_lost,
                       c.late, c.stalls);
    const nnh::profile::Verdict v = meter_.verdict();
    nnh::debug::printf(screen, 8, y + line, "  worst %.1f ms: %s", static_cast<double>(c.worst.ns) / 1e6,
                       v == nnh::profile::Verdict::MeasuredOnly ? "PASS (measured only)"
                       : v == nnh::profile::Verdict::Pass       ? "PASS"
                       : v == nnh::profile::Verdict::Fail       ? "FAIL"
                                                                : "no frames");
    const nnh::profile::FrameParts p = nnh::profile::frame_parts();
    nnh::debug::printf(screen, 8, y + 2 * line, "game %.2f submit %.2f engine %.2f wait %.2f ms",
                       static_cast<double>(p.game.ns) / 1e6, static_cast<double>(p.submit.ns) / 1e6,
                       static_cast<double>(p.engine.ns) / 1e6, static_cast<double>(p.wait.ns) / 1e6);
    nnh::debug::printf(screen, 8, y + 3 * line, "new last frame %u (%s)",
                       static_cast<unsigned>(nnh::profile::new_calls_last_frame()),
                       nnh::profile::counting_new() ? "counting" : "not counting");
    const nnh::profile::HeadroomResult r = nnh::profile::headroom_result();
    nnh::debug::printf(screen, 8, y + 4 * line, "headroom %.2f ms (%s)", static_cast<double>(r.headroom.ns) / 1e6,
                       r.state == nnh::profile::HeadroomState::Running ? "running"
                       : r.state == nnh::profile::HeadroomState::Done  ? "done"
                                                                       : "Y: probe");
    nnh::debug::print(screen, 8, y + 5 * line, "X: news check   Y: headroom probe");
}
