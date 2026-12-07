// The subnormal walk (see subnormal_walk.hpp).

#include "subnormal_walk.hpp"

#include <cstring>

#include <nnh/log.hpp>
#include <nnh/smooth.hpp>

NNH_LOG_CHANNEL_EXTERN(example);

namespace {
constexpr int kWalkFrames = 600;
}

void SubnormalWalk::start(bool raw) {
    raw_ = raw;
    x_ = 0.65f;
    frames_left_ = kWalkFrames;
    landed_at_ = 0;
    NNH_LOG_INFO(example, "walk: %s start", raw ? "raw" : "smooth");
}

void SubnormalWalk::update() {
    if (frames_left_ <= 0) return;
    if (raw_) {
        x_ = x_ + (0.0f - x_) * 0.2f; // the trap: never lands; its step underflows after ~390 frames
    } else {
        x_ = nnh::smooth(x_, 0.0f, 0.2f); // the fix: lands after 60 frames
    }
    if (x_ == 0.0f && landed_at_ == 0) landed_at_ = kWalkFrames - frames_left_ + 1;
    if (--frames_left_ > 0) return;
    std::uint32_t bits;
    std::memcpy(&bits, &x_, 4);
    NNH_LOG_INFO(example, "walk: %s end bits %08X landed %d", raw_ ? "raw" : "smooth", static_cast<unsigned>(bits),
                 landed_at_);
}
