// The frame's stamps (frame_stamps.hpp), last_frame_interval() (nnh/profile.hpp, spec 038).

#include "measure/frame_stamps.hpp"

#include "measure/frame_parts.hpp"
#include "measure/new_count.hpp"
#include "nnh/platform/time.hpp"
#include "nnh/platform/video.hpp"

namespace nnh::detail {

void (*g_present_hook)() = nullptr;

namespace {

FrameStamps g_stamps;           // the frame being measured (previous_present = ④ of the last one)
bool g_have_present = false;    // a present point was taken since init()
std::int64_t g_interval = 0;    // ④ₙ − ④ₙ₋₁
profile::FrameParts g_parts;    // of the previous frame

} // namespace

void stamp_entry() { g_stamps.entry = g_stamps.submitted = platform::ticks_ns(); }

void stamp_submitted() { g_stamps.submitted = platform::ticks_ns(); }

void stamp_before_wait() { g_stamps.before_wait = platform::ticks_ns(); }

void stamp_present() {
    g_stamps.present = platform::ticks_ns();
    if (g_have_present) {
        std::int64_t gpu = 0;
        const bool known = platform::gpu_frame_time(gpu);
        g_parts = split_frame(g_stamps, known, gpu);
        g_interval = g_stamps.present - g_stamps.previous_present;
    }
    g_have_present = true;
    g_stamps = FrameStamps{.previous_present = g_stamps.present};
    g_stamps.entry = g_stamps.submitted = g_stamps.before_wait = g_stamps.present; // a frame without ①-③ (frame 1)
    new_count_frame();
    if (g_present_hook != nullptr) g_present_hook();
}

void stamps_reset() {
    g_present_hook = nullptr; // a probe of an earlier init() ends
    g_stamps = FrameStamps{};
    g_have_present = false;
    g_interval = 0;
    g_parts = profile::FrameParts{};
}

void stamps_add_load(std::int64_t ns) { g_stamps.load += ns; }

const profile::FrameParts& stamps_last_parts() { return g_parts; }

} // namespace nnh::detail

namespace nnh::profile {

Duration last_frame_interval() { return Duration{nnh::detail::g_interval}; }

} // namespace nnh::profile
