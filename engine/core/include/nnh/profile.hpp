#pragma once
/// @file nnh/profile.hpp
/// Lightweight frame profiler: time named scopes, see the slowest ones in the debug overlay.
/// Compiled out in Release. See docs/api/profile.md.
/// Experimental in 1.x: spec 038's additions (the frame meter, the headroom probe, busy(), the frame's parts, scope(),
/// the operator new count) may change in a minor release; the scopes and slowest() are stable.
///
/// @code
/// void update() {
///     NNH_PROFILE_SCOPE("update");
///     ...
/// }
/// @endcode

#include <cstddef>
#include <cstdint>

#include "nnh/build.hpp"
#include "nnh/time.hpp"

namespace nnh::profile {

inline constexpr int kMaxScopes = 64; ///< distinct scope names per frame; extra ones are ignored

struct ScopeStats {
    const char* name;
    Duration total; ///< time spent in the scope during the previous frame (nested scopes included)
    int calls;
};

/// The previous frame's scopes, slowest first. @return how many were written to `out`.
int slowest(ScopeStats* out, int max);

/// RAII timer used by NNH_PROFILE_SCOPE. `name` must be a string literal (its address is the key).
class Scope {
public:
    explicit Scope(const char* name);
    ~Scope();
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;

private:
    const char* name_;
    std::int64_t start_ns_;
};

// ---- Experimental (spec 038, D70, D71): measuring a frame ------------------------------------------------------------
// The frame meter's arithmetic works in every build. Everything that reads the engine's own measurements (the meter's
// update(), the frame's parts, scopes by name, the headroom probe, the busy load, the operator new count) is Debug and
// Development only: in Release those calls are empty inlines that answer zero, so the same game code builds everywhere.

/// One display refresh as the meter counts it: 1/59.83 s, the 3DS's (the PC's 1/60 s rounds to the same slots).
inline constexpr Duration kDisplaySlot{16'714'000};
/// The longest line FrameMeter::format() and format(HeadroomResult) write, '\0' included (fits a log message).
inline constexpr int kMeterLineChars = 128;

enum class Verdict : std::uint8_t {
    None,         ///< no frame measured
    Pass,         ///< judged: no slot lost
    Fail,         ///< judged: at least one slot lost
    MeasuredOnly, ///< not judged here (the simulator, a Debug build): passes
};

/// What a meter counted (FR-1).
struct MeterCounts {
    int frames = 0;     ///< measured
    int skipped = 0;    ///< left out by skip()
    int slots = 0;      ///< display slots the measured frames took (each frame rounded to whole slots, at least 1)
    int slots_lost = 0; ///< refreshes without a new picture: slots - frames
    int late = 0;       ///< one slot, but more than 2 % over it: reported, not judged
    int stalls = 0;     ///< frames of 3 slots or more (their lost slots count too)
    Duration worst{};
    Duration total{};
    Duration average() const { return frames > 0 ? Duration{total.ns / frames} : Duration{}; }
};

struct MeterSettings {
    bool strict = false; ///< judge here too (the simulator, Debug builds)
};

/// Whether 60 Hz is judged here (FR-2): the console in Development and Release builds. False in the simulator and in
/// Debug builds, where meters and probes are "measured only" unless strict.
bool frames_judged();

/// The engine's last frame interval, between two present points (right after the platform's wait for the display).
/// Debug/Development; Release: 0.
Duration last_frame_interval();

/// A frame meter (FR-1, FR-2): a value the game owns, running from construction. update() once per frame reads the
/// engine's last frame interval (Debug/Development; nothing in Release); add() takes a given time (any build). Each
/// frame is rounded to whole display slots: a frame over 1.5 slots lost a slot. No allocation.
class FrameMeter {
public:
    FrameMeter() = default;
    explicit FrameMeter(MeterSettings settings) : settings_(settings) {}
    void start();          ///< forgets the counts and counts from the next update()/add()
    void stop();           ///< keeps the counts; update()/add() count nothing until start()
    void reset();          ///< forgets the counts (keeps running or stopped)
    bool running() const { return running_; }
    void skip(int frames); ///< leaves out the next `frames` frames (a screenshot, a load, a log burst)
    /// Adds the engine's last frame interval (call once per frame). Release: nothing.
    void update() {
        if constexpr (build::kDevToolsEnabled) add(last_frame_interval());
    }
    void add(Duration frame); ///< one frame of `frame` (pure; any build). A frame of 0 or less is not a frame.
    const MeterCounts& counts() const { return counts_; }
    Verdict verdict() const; ///< None without frames; judged when strict or frames_judged(), else MeasuredOnly
    bool passed() const;     ///< Pass or MeasuredOnly
    /// "<label>: 600 frames, 0 slots lost, 2 late, 0 stalls, worst 17.4 ms, avg 16.7 ms: 60 Hz PASS" (also
    /// "... 60 Hz PASS (measured only)", "... 60 Hz FAIL", "<label>: no frames"); `label` may be null. Truncated to
    /// `size` and to kMeterLineChars. @return the length written.
    int format(char* out, std::size_t size, const char* label) const;

private:
    MeterCounts counts_{};
    MeterSettings settings_{};
    int skip_ = 0;
    bool running_ = true;
};

// ---- Headroom (FR-4 – FR-7) ----

struct HeadroomDesc {
    int window = 60;            ///< frames per trial (10..600)
    int settle = 10;            ///< frames left out after each load change (0..120)
    Duration grid{250'000};     ///< the load's step (50 µs .. 2 ms)
    Duration max{16'000'000};   ///< the largest load tried (one grid step .. one slot)
    int confirmations = 2;      ///< extra windows the result must hold (0..5)
    bool strict = false;        ///< judge here too
};

enum class HeadroomState : std::uint8_t { Idle, Running, Done, Inconclusive, Cancelled };

struct HeadroomResult {
    HeadroomState state = HeadroomState::Idle;
    Duration headroom{};   ///< the largest load that held (a multiple of grid); 0 with `losing` when none did
    Duration grid{};
    bool losing = false;   ///< the frame lost slots without any load
    int confirmations = 0; ///< windows that held at `headroom` after the search
    int windows = 0;       ///< trials run
    int frames = 0;        ///< display frames the probe took (paused ticks included)
    Verdict verdict = Verdict::None; ///< MeasuredOnly where not judged and not strict
};

/// "headroom: 3.25 ms (grid 0.25 ms, 2 confirmations, 9 windows, 640 frames)" (+ " measured only"; also "headroom:
/// inconclusive ...", "headroom: none, the frame loses slots without load ...", "headroom: running", "headroom:
/// cancelled"). Any build. @return the length written.
int format(char* out, std::size_t size, const HeadroomResult& result);

// ---- Where the frame went (FR-8, FR-9) ----

struct FrameParts {
    Duration game{};     ///< from the load's end to the next frame() call: update, draw, event dispatch
    Duration submit{};   ///< frame(): the 2D/3D submission, debug pass, end_frame
    Duration engine{};   ///< poll, input, remote, overlay, before the wait
    Duration gpu_wait{}; ///< of the wait, the GPU still drawing (0 when !gpu_measured)
    Duration idle{};     ///< of the wait, idle until the refresh (0 when !gpu_measured)
    Duration wait{};     ///< the whole wait (gpu_wait + idle when measured)
    Duration load{};     ///< a headroom probe's busy load
    Duration gpu{};      ///< the GPU's busy time for the frame (0 when !gpu_measured)
    bool gpu_measured = false;
    Duration total() const { return game + submit + engine + wait + load; } ///< = the frame interval
};

/// The previous frame's scope called `name` (compared as text; FR-9). The engine's scope names are listed in
/// docs/api/profile.md and are not stable. @return false when no such scope ran (and in Release).
bool scope(const char* name, ScopeStats& out);

namespace detail::measure_api { // back ends (src/measure/), Debug/Development only
bool headroom_start(const HeadroomDesc& desc);
void headroom_cancel();
HeadroomResult headroom_result();
void busy(Duration time);
FrameParts frame_parts();
bool can_measure_gpu();
bool counting_new();
std::uint32_t new_calls_last_frame();
std::uint64_t new_calls();
void note_new();
} // namespace detail::measure_api

/// Starts a probe (FR-4): from the next frame, a calibrated busy load right after each present point, searched on
/// `desc.grid` for the largest load a window still holds, then confirmed. Ends by itself (a log line "headroom: ...").
/// @return false if one runs, in Release, or when `desc` is out of range (asserts in Debug/Development).
inline bool headroom_start(const HeadroomDesc& desc = {}) {
    if constexpr (build::kDevToolsEnabled) return detail::measure_api::headroom_start(desc);
    return false;
}
/// Stops a running probe (its result: Cancelled).
inline void headroom_cancel() {
    if constexpr (build::kDevToolsEnabled) detail::measure_api::headroom_cancel();
}
/// The running or last probe (Release: Idle).
inline HeadroomResult headroom_result() {
    if constexpr (build::kDevToolsEnabled) return detail::measure_api::headroom_result();
    return {};
}

/// Spends about `time` of CPU now, by the clock (FR-7): a game's own bench load. At most 100 ms (asserts).
/// Debug/Development; Release: nothing.
inline void busy(Duration time) {
    if constexpr (build::kDevToolsEnabled) detail::measure_api::busy(time);
}

/// The previous frame's parts (Debug/Development; Release: zeros).
inline FrameParts frame_parts() {
    if constexpr (build::kDevToolsEnabled) return detail::measure_api::frame_parts();
    return {};
}
/// Whether this system reports the GPU's time (FR-8): the 3DS (console check pending), not the simulator. Release: false.
inline bool can_measure_gpu() {
    if constexpr (build::kDevToolsEnabled) return detail::measure_api::can_measure_gpu();
    return false;
}

// ---- operator new (FR-12) ----

/// Whether operator new calls are counted: nnh_add_game(... COUNT_NEW), or the game's own operator new calls note_new().
inline bool counting_new() {
    if constexpr (build::kDevToolsEnabled) return detail::measure_api::counting_new();
    return false;
}
/// operator new calls between the last two present points (Release: 0).
inline std::uint32_t new_calls_last_frame() {
    if constexpr (build::kDevToolsEnabled) return detail::measure_api::new_calls_last_frame();
    return 0;
}
/// operator new calls since the program started; a "mark" is a value read earlier (Release: 0).
inline std::uint64_t new_calls() {
    if constexpr (build::kDevToolsEnabled) return detail::measure_api::new_calls();
    return 0;
}
/// For a game that replaces operator new itself: call it there (a plain increment; Release: nothing).
inline void note_new() {
    if constexpr (build::kDevToolsEnabled) detail::measure_api::note_new();
}

} // namespace nnh::profile

#define NNH_PROFILE_CONCAT_(a, b) a##b
#define NNH_PROFILE_CONCAT(a, b) NNH_PROFILE_CONCAT_(a, b)
#if defined(NNH_FLAVOR_RELEASE)
#define NNH_PROFILE_SCOPE(name) ((void)0)
#else
/// Times the enclosing scope under `name` (a string literal).
#define NNH_PROFILE_SCOPE(name) ::nnh::profile::Scope NNH_PROFILE_CONCAT(nnh_profile_scope_, __LINE__)(name)
#endif
