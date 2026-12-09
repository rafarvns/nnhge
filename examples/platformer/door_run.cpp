#include "door_run.hpp"

#include <cstdio>
#include <nnh/log.hpp>

NNH_LOG_CHANNEL_EXTERN(platformer);

namespace {

const char* demo_name(Demo demo) { return demo == Demo::Bonus ? "bonus" : "level1"; }

} // namespace

void DoorRun::start() {
    *this = {};
    running_ = true;
    std::snprintf(line_, sizeof line_, "doors: started");
    log();
}

PlayerInput DoorRun::input() const { return {.run = 1}; }

void DoorRun::frame(nnh::Duration frame) {
    if (!running_) return;
    ++frames_;
    if (frames_ > 1) meter_.add(frame); // the first frame's time includes whatever came before the run
}

void DoorRun::door(Demo from, Demo to) {
    if (!running_) return;
    ++doors_;
    std::snprintf(line_, sizeof line_, "doors: %d %s -> %s frame %d", doors_, demo_name(from), demo_name(to),
                  frames_);
    log();
}

void DoorRun::door_done() {
    if (!running_ || ++finished_ < kDoors) return;
    running_ = false;
    // The engine's verdict (spec 038 D70): judged on the console in Development and Release builds, "measured only"
    // in the simulator and in Debug builds.
    meter_.format(line_, sizeof line_, "doors: done 10 irises");
    log();
}

void DoorRun::log() { NNH_LOG_INFO(platformer, "%s", line_); }
