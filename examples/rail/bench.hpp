#pragma once
// The rail example's bench (spec 042 AC-11): per frame for 120 frames, `bench curve` (64 position-and-frame queries),
// `bench shapes` (1,000 ray-sphere tests) and `bench tweens` (64 Vec3 and 64 Quat tweens against 64 Vec2 tweens).
// Lines "rail bench: <case> avg <ms> worst <ms> (target ...)" and a verdict, judged in Development builds (the
// targets are the spec's until the console run replaces them with budgets); other builds say "not judged".

#include <cstdint>

#include <nnh/curve.hpp>
#include <nnh/math3d.hpp>
#include <nnh/tween.hpp>

class RailBench {
public:
    void start(const nnh::Curve3& curve);
    void update(); ///< once per frame while running
    bool running() const { return frame_ >= 0; }

private:
    void report() const;

    static constexpr int kTweens = 64;
    const nnh::Curve3* curve_ = nullptr;
    nnh::TweenSet vec2_set_{{.tweens = kTweens}};
    nnh::TweenSet vec3_set_{{.tweens = kTweens}};
    nnh::TweenSet quat_set_{{.tweens = kTweens}};
    nnh::Vec2 vec2_[kTweens];
    nnh::Vec3 vec3_[kTweens];
    nnh::Quat quat_[kTweens];
    double sums_[4] = {};   ///< curve, shapes, vec2+vec3 pair as vec3, quat; then the vec2 time apart
    double worsts_[4] = {};
    double vec2_sum_ = 0;
    int frame_ = -1;
    std::uint32_t sink_ = 0;
};
