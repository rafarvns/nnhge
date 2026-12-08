// The cinematic mode (spec 036 FR-13 – FR-16, D62): bars in and out over whole frames, a blocker of its own (counted
// over the active modes), the advance and skip buttons read from the engine's raw buttons below the block. A button
// held when the mode begins counts only after its release, so the press that started a cutscene doesn't skip it. While
// the debug overlay's live panel has the controls (the DevPanel blocker), the mode reads none of them.

#include "dialogue/cinematic_internal.hpp"
#include "input/input_block.hpp"
#include "input/input_internal.hpp"
#include "nnh/events.hpp"

namespace nnh {
namespace {

int g_active_modes = 0; ///< modes between begin() and end(): the blocker is on while > 0

void block(bool on) {
    g_active_modes += on ? 1 : -1;
    if (g_active_modes < 0) g_active_modes = 0;
    if (on && g_active_modes == 1) detail::input_block(detail::InputBlocker::Cinematic, true);
    if (!on && g_active_modes == 0) detail::input_block(detail::InputBlocker::Cinematic, false);
}

/// `frame` of `from` frames as the same progress over `to` frames, rounded.
int rescale(int frame, int from, int to) {
    if (from <= 0) return to;
    return (frame * to + from / 2) / from;
}

} // namespace

Cinematic::~Cinematic() {
    if (scene_ != nullptr) CinematicAccess::detach(*this);
    if (active_) block(false); // no event: the game destroyed it
}

void Cinematic::begin(const CinematicOptions& options) {
    const int was_out = phase_ == 2 ? frame_ : -1;
    const int old_out = options_.frames_out;
    options_ = options;
    if (options_.frames_in < 0) options_.frames_in = 0;
    if (options_.frames_out < 0) options_.frames_out = 0;
    if (active_) return;
    active_ = true;
    phase_ = 1;
    frame_ = was_out >= 0 ? rescale(was_out, old_out, options_.frames_in) : 0;
    if (options_.frames_in == 0) frame_ = 0;
    skip_requested_ = false;
    skip_held_ = 0;
    const std::uint32_t held = detail::input_engine_held_mask();
    skip_armed_ = (held & options_.skip) == 0;
    advance_armed_ = (held & options_.advance) == 0;
    block(true);
    events::publish(CinematicStarted{options_.tag});
}

void Cinematic::end() {
    if (!active_) return;
    active_ = false;
    skip_held_ = 0;
    block(false);
    const int in = options_.frames_in;
    const int at = in == 0 ? options_.frames_out : rescale(frame_, in, options_.frames_out);
    phase_ = options_.frames_out == 0 ? 0 : 2;
    frame_ = at;
    events::publish(CinematicEnded{options_.tag});
}

void Cinematic::update() {
    if (phase_ == 1 && frame_ < options_.frames_in) ++frame_;
    if (phase_ == 2 && --frame_ <= 0) {
        frame_ = 0;
        phase_ = 0;
    }
    if (!active_) return;
    if (detail::input_blocked_by(detail::InputBlocker::DevPanel)) { // the live panel's controls: buttons down now
        advance_armed_ = skip_armed_ = false;                         // count only after their release
        skip_held_ = 0;
        return;
    }
    const std::uint32_t held = detail::input_engine_held_mask();
    const std::uint32_t pressed = detail::input_engine_pressed_mask();
    if (!advance_armed_ && (held & options_.advance) == 0) advance_armed_ = true;
    if (!skip_armed_ && (held & options_.skip) == 0) skip_armed_ = true;
    if (advance_armed_ && (pressed & options_.advance) != 0 && options_.queue != nullptr) options_.queue->advance();
    if (!skip_armed_ || options_.skip == 0) return;
    bool request = false;
    if (options_.skip_hold <= 0) {
        request = (pressed & options_.skip) != 0;
    } else if ((held & options_.skip) != 0) {
        request = ++skip_held_ == options_.skip_hold;
    } else {
        skip_held_ = 0;
    }
    if (request) {
        skip_requested_ = true;
        events::publish(CinematicSkipRequested{options_.tag});
    }
}

float Cinematic::progress() const {
    float t = 0.0f;
    if (phase_ == 1) t = options_.frames_in > 0 ? static_cast<float>(frame_) / static_cast<float>(options_.frames_in) : 1.0f;
    if (phase_ == 2) t = options_.frames_out > 0 ? static_cast<float>(frame_) / static_cast<float>(options_.frames_out) : 0.0f;
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;
    return options_.ease(t);
}

float Cinematic::skip_progress() const {
    if (options_.skip_hold <= 0 || skip_held_ <= 0) return 0.0f;
    return skip_held_ >= options_.skip_hold ? 1.0f : static_cast<float>(skip_held_) / static_cast<float>(options_.skip_hold);
}

void CinematicAccess::end_now(Cinematic& c) {
    c.end();
    c.phase_ = 0;
    c.frame_ = 0;
    c.skip_requested_ = false;
}

} // namespace nnh
