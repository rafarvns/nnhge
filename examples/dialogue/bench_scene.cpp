#include "bench_scene.hpp"

#include <cstring>

#include <nnh/build.hpp>
#include <nnh/gfx.hpp>
#include <nnh/time.hpp>

namespace {

constexpr int kFrames = 600;
constexpr const char* kNames[3] = {"queue update", "cinematic update", "subtitle draw"};
constexpr double kTargets[3] = {0.02, 0.02, 1.0}; // ms per call (spec 036 AC-9; the subtitle: reported only)

double since_ms(nnh::Duration start) { return static_cast<double>((nnh::time::now() - start).ns) / 1e6; }

} // namespace

BenchScene::BenchScene(Demo& demo, bool alone) : demo_(demo), alone_(alone) {}

void BenchScene::on_enter() {
    for (nnh::DialogueQueue& q : queues_) {
        auto made = nnh::DialogueQueue::create({.capacity = 4, .text_bytes = 256});
        if (made) q = static_cast<nnh::DialogueQueue&&>(made.value());
    }
    for (int i = 0; i < kQueues; ++i) modes_[i].begin({.frames_in = 30 + i, .queue = &queues_[i], .tag = 40u + i});
    frame_ = 0;
    late_ = 0;
    for (int i = 0; i < 3; ++i) sums_[i] = worsts_[i] = 0;
    NNH_LOG_INFO(demo, "dialogue bench: start (%d queues, %d modes, %d frames)", kQueues, kQueues, kFrames);
}

void BenchScene::on_exit() {
    for (nnh::Cinematic& m : modes_) m.end();
    for (nnh::DialogueQueue& q : queues_) q = nnh::DialogueQueue{};
}

void BenchScene::update() {
    if (frame_ < 0) return;
    if (frame_ >= kFrames) {
        if (alone_) nnh::scenes::pop();
        else nnh::scenes::replace(*demo_.radio);
        frame_ = -1;
        return;
    }
    if (frame_ > 0 && nnh::time::delta().ns > 17'500'000) ++late_;
    for (int i = 0; i < kQueues; ++i) {
        nnh::DialogueQueue& q = queues_[i];
        if (q.waiting() < 2) q.say({.text = "Bench line with a few words in it.", .voice = i == 0 ? &demo_.clips[kRadio2] : nullptr});
        if ((frame_ + i) % 97 == 0) q.advance();
    }
    nnh::Duration start = nnh::time::now();
    for (nnh::DialogueQueue& q : queues_) q.update();
    const double queue_ms = since_ms(start) / kQueues;
    start = nnh::time::now();
    for (nnh::Cinematic& m : modes_) m.update();
    const double mode_ms = since_ms(start) / kQueues;
    const double ms[2] = {queue_ms, mode_ms};
    for (int i = 0; i < 2; ++i) {
        sums_[i] += ms[i];
        if (ms[i] > worsts_[i]) worsts_[i] = ms[i];
    }
    if (++frame_ == kFrames) report();
}

void BenchScene::draw() {
    if (frame_ < 0) return;
    modes_[0].draw();
    const nnh::Duration start = nnh::time::now();
    nnh::dialogue::draw_subtitle(nnh::Screen::Bottom, {8, 172, 304, 52}, queues_[0]);
    const double ms = since_ms(start);
    sums_[2] += ms;
    if (ms > worsts_[2]) worsts_[2] = ms;
}

void BenchScene::report() {
    const bool judged = nnh::build::flavor() == nnh::build::Flavor::Development;
    bool pass = true;
    char failed[64] = "";
    for (int i = 0; i < 3; ++i) {
        const double avg = sums_[i] / kFrames;
        const bool ok = i == 2 || avg < kTargets[i];
        if (!ok) {
            pass = false;
            std::strncat(failed, i == 0 ? "queue " : "cinematic ", sizeof failed - std::strlen(failed) - 1);
        }
        NNH_LOG_INFO(demo, "dialogue bench: %s avg %.4f ms worst %.4f ms (target < %.2f ms) %s", kNames[i], avg,
                     worsts_[i], kTargets[i], i == 2 ? "reported" : (judged ? (ok ? "PASS" : "FAIL") : "not judged"));
    }
    const bool smooth = late_ <= kFrames / 100; // at most 1 % of the frames over 17.5 ms
    if (!smooth) {
        pass = false;
        std::strncat(failed, "60Hz", sizeof failed - std::strlen(failed) - 1);
    }
    NNH_LOG_INFO(demo, "dialogue bench: sizeof Cinematic %u B, DialogueQueue %u B", static_cast<unsigned>(sizeof(nnh::Cinematic)),
                 static_cast<unsigned>(sizeof(nnh::DialogueQueue)));
    NNH_LOG_INFO(demo, "dialogue bench: 60 Hz: %d late frames of %d %s", late_, kFrames,
                 judged ? (smooth ? "PASS" : "FAIL") : "not judged");
    if (!judged) NNH_LOG_INFO(demo, "dialogue bench: not judged (%s)", nnh::build::flavor_name());
    else if (pass) NNH_LOG_INFO(demo, "dialogue bench: PASS");
    else NNH_LOG_INFO(demo, "dialogue bench: FAIL (%s)", failed);
}
