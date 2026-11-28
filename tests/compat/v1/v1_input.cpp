// Frozen 1.x compatibility check (spec 034 FR-12; README.md): input (spec 003) and input actions (spec 017),
// written against docs/api/input.md and docs/api/actions.md. Compiled, never run.

#include <nnh/actions.hpp>
#include <nnh/input.hpp>

namespace compat_v1 {

enum class Act { Move, Jump, Pause };
enum class Ctx { Play, Menu };

float read_input() {
    float score = 0.0f;
    if (nnh::input::pressed(nnh::Button::A)) score += 1.0f;
    if (nnh::input::held(nnh::Button::B) || nnh::input::released(nnh::Button::Start)) score += 1.0f;
    const nnh::Stick pad = nnh::input::circle_pad();
    score += pad.x + pad.y + static_cast<float>(nnh::input::held_mask());
    if (nnh::input::touching()) {
        const nnh::TouchPoint at = nnh::input::touch_position();
        score += static_cast<float>(at.x + at.y);
    }
    (void)nnh::input::touch_started();
    nnh::input::set_circle_pad_mirrors_dpad(true);
    return score;
}

float read_actions() {
    nnh::ActionSet controls{{.actions = 3, .contexts = 2}};
    controls.add_context(Ctx::Play, "play");
    controls.add_context(Ctx::Menu, "menu", false);
    controls.add(Act::Move,
                 {.name = "move",
                  .kind = nnh::ActionKind::Vector,
                  .bindings = {{nnh::Source::stick(nnh::AnalogStick::CirclePad)}, {nnh::Source::dpad()}}});
    controls.add(Act::Jump, {.name = "jump", .bindings = {{nnh::Source::button(nnh::Button::A)}}});
    controls.add(
        Act::Pause,
        {.name = "pause", .bindings = {{.source = nnh::Source::button(nnh::Button::Start), .locked = true}}});
    float x = controls.vector(Act::Move).x;
    if (controls.pressed(Act::Jump) || controls.held(Act::Jump) || controls.released(Act::Pause)) x += 1.0f;
    x += static_cast<float>(controls.held_frames(Act::Jump) + controls.frames_since_pressed(Act::Jump));
    controls.enable(Ctx::Menu, true);
    controls.reset_all();
    (void)controls.save("controls.bin");
    (void)controls.load("controls.bin");
    return x + controls.value(Act::Jump);
}

} // namespace compat_v1
