// Engine lifecycle and the frame loop (nnh/app.hpp).

#include "nnh/app.hpp"

#include "app/data_folder.hpp"
#include "app/dev_pause.hpp"
#include "assets/assets_internal.hpp"
#include "audio/audio_internal.hpp"
#include "core/engine_state.hpp"
#include "core/input_hooks.hpp"
#include "core/shutdown_hooks.hpp"
#include "crash/crash_internal.hpp"
#include "debug/dev_tools.hpp"
#include "debug/live_hook.hpp"
#include "events/events_internal.hpp"
#include "floats/subnormal_watch.hpp"
#include "scene/scenes_internal.hpp"
#include "nnh/input.hpp"
#include "nnh/platform/system.hpp"
#include "nnh/time.hpp"
#include "gfx/gfx_internal.hpp"
#include "gfx/gfx_replay.hpp"
#include "input/input_internal.hpp"
#include "log/engine_channels.hpp"
#include "log/file_sink.hpp"
#include "measure/frame_stamps.hpp"
#include "nnh/build.hpp"
#include "nnh/log.hpp"
#include "nnh/memory.hpp"
#include "nnh/platform/app.hpp"
#include "nnh/platform/fs.hpp"
#include "nnh/platform/input.hpp"
#include "nnh/platform/time.hpp"
#include "nnh/platform/video.hpp"
#include "nnh/version.hpp"
#include "remote/remote_internal.hpp"
#include "reload/reload_hooks.hpp"
#include "time/time_internal.hpp"

namespace nnh {
namespace {

bool g_initialized = false;
bool g_frame_open = false;
bool g_gpu_busy = false; // a frame was submitted and the platform hasn't waited for the GPU since (D47)
std::uint64_t g_frame_count = 0;
bool g_reload_frame = false; // spec 031: a hot reload batch was applied (or refused) at this frame's start
char g_data_folder[48];

/// Ends the open frame: 2D passes per screen, then the debug pass (text, overlay) on top, then the platform starts
/// the GPU on it (D47: it may draw until the next begin_frame(), so what was released waits for that wait).
void close_frame() {
    if (g_frame_open) {
        detail::gfx_submit();
        if constexpr (build::kDevToolsEnabled) { // live values (spec 030): follows, dumps, per-frame watches' sweep
            if (detail::g_live_ops != nullptr) {
                if (g_reload_frame) detail::g_live_ops->reload_compare(); // spec 031 FR-23
                detail::g_live_ops->frame_end(static_cast<std::uint32_t>(g_frame_count), false);
            }
            g_reload_frame = false;
            detail::g_debug_game_mark = detail::g_debug_recorded; // the game's debug entries, replayed while paused
        }
        detail::overlay_draw();     // recorded after the game's debug text, so it covers it
        detail::debug_text_flush(); // the debug pass
        platform::end_frame();
        if constexpr (build::kDevToolsEnabled) detail::stamp_submitted(); // spec 038: ②
        g_gpu_busy = true;
        if constexpr (build::kDevToolsEnabled) detail::remote_frame_ended(g_frame_count); // screenshots
        g_frame_open = false;
        detail::gfx_frame_submitted(); // what was released until now waits for the next wait
    }
}

} // namespace

void (*detail::g_run_input_hooks)() = nullptr; // D32: one pointer, set while a module has after-input hooks

bool detail::frame_open() { return g_frame_open; }
bool detail::gpu_may_use_resources() { return g_frame_open || g_gpu_busy; }
bool detail::engine_initialized() { return g_initialized; }
bool detail::gpu_wait_if_between_frames() {
    if (g_frame_open || !g_gpu_busy) return false;
    platform::finish_frames(); // the wait the next begin_frame() would do, done earlier (D69)
    g_gpu_busy = false;
    return true;
}

bool init(const AppConfig& config) {
    if (g_initialized) return true;
    // Platforms always receive a sanitized data folder name.
    AppConfig resolved = config;
    detail::derive_data_folder(config.data_folder != nullptr ? config.data_folder : config.title, g_data_folder,
                               sizeof g_data_folder);
    resolved.data_folder = g_data_folder;
    if (!platform::init(resolved)) {
        NNH_LOG_ERROR(app, "platform init failed: %s", platform::last_error());
        return false;
    }
    if (!detail::events_init(config.events)) {
        platform::shutdown();
        return false;
    }
    detail::assets_init(); // before gfx: textures may load from assets
    if (!detail::gfx_init(config.gfx)) {
        detail::assets_shutdown();
        detail::events_shutdown();
        platform::shutdown();
        return false;
    }
    if (!detail::audio_init(config.audio)) { // after assets: sounds load from them
        detail::gfx_shutdown();
        detail::assets_shutdown();
        detail::events_shutdown();
        platform::shutdown();
        return false;
    }
    g_initialized = true;
    g_frame_count = 0;
    detail::input_reset();
    detail::time_reset(platform::ticks_ns());
    detail::profile_reset();
    detail::overlay_reset();
    detail::debug_text_clear();
    detail::crash_install();
    if constexpr (build::kDevToolsEnabled) {
        detail::remote_reset();
        detail::dev_pause_reset();
        detail::stamps_reset();
    }
    detail::log_file_start();
    // spec 034 FR-4: which engine ran, and its flavour (said once: the line below no longer repeats it)
    NNH_LOG_INFO(app, "NNHGE %s (%s)", version_string(), build::flavor_name());
    NNH_LOG_INFO(app, "started \"%s\", data in %s", config.title, platform::fs_root());
    if constexpr (build::kDevToolsEnabled) detail::subnormal_watch_reset(); // spec 037: init's own arithmetic dropped
    return true;
}

bool frame() {
    if (!g_initialized) return false;
    if constexpr (build::kDevToolsEnabled) detail::stamp_entry(); // spec 038 (D70, D71): ①, the frame's stamps
    // Spec 037 (D59): the CPU's float flags since the last frame() belong to the game's code of the frame that ended;
    // the engine's drawing below is not the game's, scene changes are.
    if constexpr (build::kDevToolsEnabled) detail::subnormal_watch_frame(g_frame_count);
    close_frame();
    if constexpr (build::kDevToolsEnabled) detail::subnormal_watch_drop();
    detail::scenes_apply_pending(); // changes requested during the frame that just ended
    if constexpr (build::kDevToolsEnabled) detail::subnormal_watch_keep();
    if (!platform::poll_events()) return false;
    detail::time_frame_started(platform::ticks_ns());
    platform::InputSample input_sample;
    platform::read_input(input_sample);
    if constexpr (build::kDevToolsEnabled) {
        // The PC's input enters before the frame's input is read (spec 013): queries and events see it.
        if (!detail::remote_frame_start(g_frame_count + 1, input_sample)) return false;
        // Spec 030 (D52): engine controls, the overlay's pages and the pause; paused ticks run inside.
        detail::g_dev_frame_requests = platform::poll_dev_requests();
        if (!detail::dev_frame_begin(g_frame_count + 1, input_sample, detail::g_dev_frame_requests)) return false;
    }
    detail::input_update(input_sample);
    detail::profile_frame_boundary();
    // Engine controls read the raw buttons: a game's or a transition's input block never blocks them (spec 023).
    if constexpr (build::kDevToolsEnabled) {
        detail::overlay_update(time::delta(), detail::input_engine_held_mask(), detail::input_engine_pressed_mask(),
                               detail::g_dev_frame_requests);
    } else {
        detail::overlay_update(time::delta(), detail::input_engine_held_mask(), detail::input_engine_pressed_mask(),
                               platform::poll_dev_requests());
    }
    if constexpr (build::kDevToolsEnabled) detail::stamp_before_wait(); // ③
    platform::begin_frame(detail::clear_color(Screen::Top), detail::clear_color(Screen::Bottom));
    if constexpr (build::kDevToolsEnabled) detail::stamp_present(); // ④ the present point (then a probe's load)
    g_gpu_busy = false;
    detail::gfx_gpu_idle(); // the GPU finished the previous frame: free what was retired when it was submitted
    if constexpr (build::kDevToolsEnabled) detail::gfx_begin_recording(); // the held lists go (spec 030)
    g_frame_open = true;
    ++g_frame_count;
    if constexpr (build::kDevToolsEnabled) {
        // Hot reload (spec 031 FR-6): a batch due now is applied first, so the live point and the game see it.
        g_reload_frame = detail::g_reload_apply != nullptr;
        if (g_reload_frame) detail::g_reload_apply(static_cast<std::uint32_t>(g_frame_count));
        // Live values (spec 030 FR-3): the one point where edits apply.
        if (detail::g_live_ops != nullptr) {
            detail::g_live_ops->frame_start(static_cast<std::uint32_t>(g_frame_count));
            if (g_reload_frame) detail::g_live_ops->reload_snapshot(); // FR-23: what the panel set, before the game runs
        }
    }
    if constexpr (build::kDevToolsEnabled) detail::subnormal_watch_drop(); // the platform's work and paused ticks
    detail::input_publish_events();
    if (detail::g_run_input_hooks != nullptr) detail::g_run_input_hooks(); // D32: input actions, before dispatch
    detail::audio_frame(time::delta()); // ended voices -> SoundFinished
    detail::events_dispatch(); // after input, before the game's update
    return true;
}

void shutdown() {
    if (!g_initialized) return;
    close_frame();
    if (g_gpu_busy) platform::finish_frames(); // nothing below may free what the GPU still draws
    g_gpu_busy = false;
    NNH_LOG_INFO(app, "shutdown after %llu frames", static_cast<unsigned long long>(g_frame_count));
    detail::scenes_shutdown(); // on_exit() may still unsubscribe: before the bus goes away
    detail::events_shutdown();
    detail::gfx_shutdown(); // after scenes: on_exit() may still release textures
    detail::audio_shutdown(); // after scenes too (sounds); before assets
    // Optional modules (data assets) free what they keep, before the leak report. Release has no leak report and
    // skips this, so games that don't use those modules stay byte-for-byte the same (spec 014 AC-6).
    if constexpr (build::kDevToolsEnabled) {
        detail::run_shutdown_hooks();
        detail::g_reload_applied_frame = 0; // spec 031: the next init's frame 2 is no batch frame (frames restart at 0)
        g_reload_frame = false;
    }
    detail::assets_shutdown();
    if constexpr (build::kDevToolsEnabled) mem::report_leaks();
    detail::log_file_stop();
    if constexpr (build::kDevToolsEnabled) detail::remote_shutdown(); // before the platform closes the socket
    platform::shutdown();
    g_initialized = false;
}

std::uint64_t frame_count() { return g_frame_count; }

} // namespace nnh
