// The showcase (see determinism_scene.hpp).

#include "determinism_scene.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <nnh/checksum.hpp>
#include <nnh/floats.hpp>
#include <nnh/gfx.hpp>
#include <nnh/input.hpp>
#include <nnh/log.hpp>
#include <nnh/smooth.hpp>

#include "fp_probe.hpp"
#include "self_check.hpp"
#include "star_field.hpp"

NNH_LOG_CHANNEL_EXTERN(example);

namespace {

constexpr std::uint32_t kStarSeed = 37;
constexpr int kHitStopFrames = 12;

} // namespace

void DeterminismScene::on_enter() {
    const char* shot = std::getenv("DETERMINISM_SHOT");
    shot_ = shot != nullptr ? shot : "";
    restart_run();
    watches_[0] = nnh::live::watch("fp/subnormals", &subnormal_frames_);
    watches_[1] = nnh::live::watch("world/steps", &world_steps_);
    watches_[2] = nnh::live::watch("world/rate", &rate_percent_);
    const char* demo = std::getenv("DETERMINISM_DEMO");
    if (demo != nullptr && std::strcmp(demo, "bench") == 0) bench_.start();
    if (demo != nullptr && std::strcmp(demo, "probe") == 0) probe_.start();
    NNH_LOG_INFO(example, "determinism: showcase");
}

void DeterminismScene::restart_run() {
    world_ = nnh::StepClock{};
    cursor_clock_ = nnh::StepClock{};
    rng_ = nnh::Random{2026};
    ship_.set({60, 120});
    target_ = {200, 120};
    cursor_ = cursor_target_ = {160, 120};
    for (Spark& spark : sparks_) spark = Spark{};
    frames_ = world_steps_ = last_sum_ = 0;
    rate_percent_ = 100;
    slow_ = false;
    // The pulse lives in the tween set, which only advances on world steps: slow motion slows it, hit-stop stops it.
    pulse_ = 0;
    tweens_ = nnh::TweenSet{{.tweens = 2}};
    tweens_.to(&pulse_, 1.0f, nnh::Frames{24},
               {.ease = nnh::Ease::SineInOut, .loops = nnh::kForever, .loop_mode = nnh::LoopMode::Yoyo});
}

void DeterminismScene::on_exit() {
    for (nnh::live::Handle& h : watches_) h = nnh::live::Handle{};
    tweens_ = nnh::TweenSet{};
}

void DeterminismScene::read_controls() {
    using nnh::Button;
    bool slow = nnh::input::held(Button::L);
    bool hit = nnh::input::pressed(Button::B);
    if (nnh::input::touching()) {
        const nnh::TouchPoint touch = nnh::input::touch_position();
        cursor_target_ = {static_cast<float>(touch.x), static_cast<float>(touch.y)};
        target_ = {static_cast<float>(touch.x) * 1.25f, static_cast<float>(touch.y)}; // 320 px wide -> 400
    }
    if (shot_[0] != '\0' && std::strcmp(shot_, "stars") != 0) { // DETERMINISM_SHOT=slow|hold: its own inputs
        cursor_target_ = {264, 60};
        target_ = {330, 60};
        slow = std::strcmp(shot_, "slow") == 0 && frames_ >= 10;
        hit = std::strcmp(shot_, "hold") == 0 && frames_ == 25;
    }
    if (slow != slow_) { // seen by the clock's next advance(): this frame's, in update() below
        slow_ = slow;
        world_.set_rate(slow ? 3 : 1, slow ? 10 : 1);
        rate_percent_ = slow ? 30 : 100;
        NNH_LOG_INFO(example, "determinism: rate %d/%d", world_.numerator(), world_.denominator());
    }
    if (hit) {
        world_.hold(kHitStopFrames);
        burst();
        NNH_LOG_INFO(example, "determinism: hit-stop %d", kHitStopFrames);
    }
}

void DeterminismScene::burst() {
    for (Spark& spark : sparks_) {
        spark.position.set(ship_.current);
        const float vx = rng_.range(-3.0f, 3.0f); // two statements: the order of the draws is fixed
        spark.velocity = {vx, rng_.range(-3.0f, 3.0f)};
        spark.life = rng_.range(20, 40);
    }
}

void DeterminismScene::step_world() {
    ++world_steps_;
    tweens_.update();
    ship_.step(nnh::smooth(ship_.current, target_, 0.2f));
    for (Spark& spark : sparks_) {
        if (spark.life <= 0) continue;
        --spark.life;
        spark.position.step(spark.position.current + spark.velocity);
    }
}

std::uint32_t DeterminismScene::state_sum() const {
    nnh::Checksum sum;
    sum.add(frames_).add(world_steps_).add(ship_.current).add(target_).add(cursor_).add(pulse_);
    sum.add(rng_.state).add(world_.alpha()).add(world_.held()).add(star_field_sum(kStarSeed, world_steps_));
    for (const Spark& spark : sparks_) sum.add(spark.position.current).add(spark.velocity).add(spark.life);
    return sum.value();
}

void DeterminismScene::update() {
    using nnh::Button;
    if (nnh::input::pressed(Button::A)) { // a new run: the sums count frames from here, whenever the press arrives
        restart_run();
        NNH_LOG_INFO(example, "determinism: run start");
    }
    ++frames_;
    read_controls();
    for (int n = cursor_clock_.advance(); n > 0; --n) cursor_ = nnh::approach(cursor_, cursor_target_, 6.0f);
    for (int n = world_.advance(); n > 0; --n) step_world();
    subnormal_frames_ = static_cast<std::int32_t>(nnh::floats::subnormal_stats().frames);
    if (frames_ % 60 == 0) {
        last_sum_ = state_sum();
        NNH_LOG_INFO(example, "determinism: frame %u sum %s", static_cast<unsigned>(frames_),
                     nnh::hex8(last_sum_).text);
    }
    if (nnh::input::pressed(Button::Y)) {
        const std::uint32_t sum = determinism_self_check();
        NNH_LOG_INFO(example, "determinism: self-check sum %s", nnh::hex8(sum).text);
        if (sum == kDeterminismGolden) NNH_LOG_INFO(example, "determinism: PASS %s", nnh::hex8(sum).text);
        else NNH_LOG_INFO(example, "determinism: FAIL %s", nnh::hex8(sum).text);
    }
    if (nnh::input::pressed(Button::R) && !probe_.running()) probe_.start();
    probe_.update();
    if (nnh::input::pressed(Button::Up) && !walk_.running()) walk_.start(true);
    if (nnh::input::pressed(Button::Down) && !walk_.running()) walk_.start(false);
    walk_.update();
    if (nnh::input::pressed(Button::X) && !bench_.running()) bench_.start();
    bench_.update();
    if (nnh::input::pressed(Button::Start)) nnh::scenes::pop();
}

void DeterminismScene::draw() {
    using nnh::Screen;
    const float alpha = world_.alpha(); // how far the world is into its next step: drawing only
    draw_stars(kStarSeed, world_steps_, alpha);
    for (const Spark& spark : sparks_) {
        if (spark.life <= 0) continue;
        const nnh::Vec2 p = spark.position.at(alpha);
        nnh::gfx::fill_rect(Screen::Top, {p.x - 1, p.y - 1, 3, 3}, nnh::rgb(255, 200, 80));
    }
    const nnh::Vec2 ship = ship_.at(alpha);
    const float half = 6.0f + 3.0f * pulse_;
    nnh::gfx::fill_rect(Screen::Top, {ship.x - half, ship.y - half, half * 2, half * 2}, nnh::rgb(90, 200, 255));
    nnh::gfx::draw_rect(Screen::Top, {target_.x - 4, target_.y - 4, 8, 8}, nnh::rgb(255, 255, 255));

    nnh::gfx::draw_line(Screen::Bottom, {cursor_.x - 6, cursor_.y}, {cursor_.x + 6, cursor_.y}, nnh::colors::yellow);
    nnh::gfx::draw_line(Screen::Bottom, {cursor_.x, cursor_.y - 6}, {cursor_.x, cursor_.y + 6}, nnh::colors::yellow);
    char text[96];
    std::snprintf(text, sizeof text, "world %d/%d  steps %u  held %d", world_.numerator(), world_.denominator(),
                  static_cast<unsigned>(world_steps_), world_.held());
    nnh::gfx::draw_text(Screen::Bottom, {8, 8}, text);
    std::snprintf(text, sizeof text, "frame %u  sum %s", static_cast<unsigned>(frames_), nnh::hex8(last_sum_).text);
    nnh::gfx::draw_text(Screen::Bottom, {8, 20}, text);
    nnh::gfx::draw_text(Screen::Bottom, {8, 200}, "touch: move  L: slow  B: hit-stop",
                        {.color = nnh::rgb(160, 170, 190)});
    nnh::gfx::draw_text(Screen::Bottom, {8, 212}, "Y: check  X: bench  R: float probe",
                        {.color = nnh::rgb(160, 170, 190)});
    nnh::gfx::draw_text(Screen::Bottom, {8, 224}, "UP/DOWN: raw/smooth walk  START: quit",
                        {.color = nnh::rgb(160, 170, 190)});
}
