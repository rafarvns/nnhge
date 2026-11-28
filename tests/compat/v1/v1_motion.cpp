// Frozen 1.x compatibility check (spec 034 FR-12; README.md): easings, timers and tweens (spec 015), sprite
// animation (spec 016), particles (spec 024), camera helpers (spec 018) and scene transitions (spec 023),
// written against docs/api/tween.md, animation.md, particles.md, camera.md and transition.md. Compiled, never
// run.

#include <nnh/animation.hpp>
#include <nnh/camera.hpp>
#include <nnh/ease.hpp>
#include <nnh/gfx.hpp>
#include <nnh/particles.hpp>
#include <nnh/scene.hpp>
#include <nnh/time.hpp>
#include <nnh/transition.hpp>
#include <nnh/tween.hpp>
#include <utility>

namespace compat_v1 {

struct IntroFinished {};

class Title final : public nnh::Scene {
  public:
    void on_enter() override {
        tweens_.sequence({.publish = IntroFinished{}})
            .from_to(&panel_y_, 250.0f, 70.0f, nnh::Duration::from_ms(500), {.ease = nnh::Ease::BackOut})
            .join()
            .from_to(&tint_, nnh::rgb(20, 20, 40), nnh::rgb(30, 120, 140), nnh::Duration::from_ms(500))
            .wait(nnh::Frames{12})
            .call([this] { ready_ = true; });
        rig_.set_limits({0, 0, 1600, 480});
        rig_.snap({0, 0, 16, 16});
        rig_.apply();
    }
    void update() override {
        if (timer_.update() > 0) rig_.add_trauma(0.3f);
        rig_.update({panel_y_, 0, 16, 16});
        rig_.apply();
        if (ready_) nnh::transition::replace(*this, {.out = nnh::Frames{24}, .in = nnh::Frames{24}});
        (void)nnh::transition::running();
    }

  private:
    nnh::TweenSet tweens_{*this, {.tweens = 16, .steps = 8}};
    nnh::Timer timer_ = nnh::Timer::repeating(nnh::Frames{30});
    nnh::CameraRig rig_{{.dead_zone = nnh::CameraSettings::centered_zone(48, 32), .smoothing = {1, 0.15f}}};
    float panel_y_ = 250;
    nnh::Color tint_{};
    bool ready_ = false;
};

float curves() {
    return nnh::ease(nnh::Ease::QuadInOut, 0.5f) + nnh::ease(nnh::Ease::Linear, 0.25f);
}

void animate(const nnh::Texture& sheet) {
    auto made = nnh::SpriteLibrary::create({.frames = 4,
                                            .clips = 4,
                                            .clip_frames = 5,
                                            .markers = 2,
                                            .states = 4,
                                            .pivot = nnh::SpritePivot::BottomCenter});
    if (!made) return;
    nnh::SpriteLibrary lib = std::move(made.value());
    (void)lib.add_grid(
        {.frame_width = 16, .frame_height = 16, .count = 4, .image_width = 64, .image_height = 16});
    const nnh::SpriteClipId run =
        lib.add_clip({.name = "run", .first = 1, .count = 2, .frame_time = nnh::Frames{8}}).value();
    (void)lib.add_marker(run, 0, "step");
    const nnh::SpriteStateId s_run = lib.add_state("run", run).value();
    nnh::SpriteAnimator anim{lib, s_run};
    anim.request(s_run);
    anim.set_flip(true);
    for (const nnh::SpriteNotice& n : anim.update())
        (void)(n.marker == nnh::sprite_name("step"));
    nnh::gfx::draw(nnh::Screen::Top, sheet, {100, 100}, anim.draw_options());
    (void)nnh::load_sprite_library("art/hero", {.extra_states = 6, .extra_transitions = 3});
}

void sparkle(nnh::Vec2 at) {
    nnh::ParticleDesc sparks;
    sparks.shape = nnh::ParticleShape::Circle;
    sparks.radius = 4;
    sparks.spread = nnh::kFullTurn;
    sparks.speed = {60, 120};
    sparks.gravity = {0, 200};
    sparks.lifetime = {nnh::Frames{20}, nnh::Frames{30}};
    sparks.color_keys[0] = {0, nnh::colors::yellow};
    sparks.color_keys[1] = {1, nnh::rgba(255, 60, 0, 0)};
    sparks.size = {2, 3};
    auto fx = nnh::ParticleEmitter::create(sparks, 256);
    if (!fx) return;
    fx.value().emit_at(at, 16);
    fx.value().update();
    fx.value().draw(nnh::Screen::Top, {.layer = 3});
}

} // namespace compat_v1
