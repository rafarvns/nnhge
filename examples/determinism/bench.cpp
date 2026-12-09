// The example's bench (see bench.hpp).

#include "bench.hpp"

#include <cstring>

#include <nnh/build.hpp>
#include <nnh/checksum.hpp>
#include <nnh/log.hpp>
#include <nnh/random.hpp>
#include <nnh/smooth.hpp>
#include <nnh/step_clock.hpp>
#include <nnh/time.hpp>

NNH_LOG_CHANNEL_EXTERN(example);

namespace {

constexpr int kFrames = 120;
constexpr int kTools = 4;
constexpr int kCalls = 1000;

struct ToolInfo {
    const char* name;
    double target_ms;
};
// Targets of spec 037 AC-10 (Old 3DS, 3ds-dev); budgets are set from the first console run.
constexpr ToolInfo kInfo[kTools] = {
    {"random1000", 0.1}, {"smooth1000", 0.1}, {"checksum1000", 0.1}, {"clock1000", 0.1},
};

double since_ms(nnh::Duration start) { return static_cast<double>((nnh::time::now() - start).ns) / 1e6; }

} // namespace

void DeterminismBench::start() {
    frame_ = 0;
    sink_ = 0;
    for (int i = 0; i < kTools; ++i) sums_[i] = worsts_[i] = 0;
    NNH_LOG_INFO(example, "determinism bench: start");
}

void DeterminismBench::update() {
    if (frame_ < 0) return;
    double ms[kTools];
    nnh::Random rng{static_cast<std::uint64_t>(frame_) + 1u};
    nnh::Duration start = nnh::time::now();
    std::uint32_t folded = 0;
    for (int i = 0; i < kCalls; ++i) folded ^= rng.next();
    ms[0] = since_ms(start);

    volatile float seed_value = 0.65f + static_cast<float>(frame_); // not a constant the compiler can fold through
    float value = seed_value;
    start = nnh::time::now();
    for (int i = 0; i < kCalls; ++i) value = nnh::smooth(value, static_cast<float>(i & 63), 0.2f);
    ms[1] = since_ms(start);

    nnh::Checksum sum;
    start = nnh::time::now();
    for (int i = 0; i < kCalls; ++i) sum.add(value + static_cast<float>(i));
    ms[2] = since_ms(start);

    nnh::StepClock clock{3, 10};
    int steps = 0;
    start = nnh::time::now();
    for (int i = 0; i < kCalls; ++i) steps += clock.advance();
    ms[3] = since_ms(start);

    sink_ ^= folded ^ sum.value() ^ static_cast<unsigned>(steps);
    for (int i = 0; i < kTools; ++i) {
        sums_[i] += ms[i];
        if (ms[i] > worsts_[i]) worsts_[i] = ms[i];
    }
    if (++frame_ < kFrames) return;
    report();
    frame_ = -1;
}

void DeterminismBench::report() const {
    const bool judged = nnh::build::flavor() == nnh::build::Flavor::Development;
    bool pass = true;
    char failed[64] = "";
    for (int i = 0; i < kTools; ++i) {
        const double avg = sums_[i] / kFrames;
        const bool ok = avg < kInfo[i].target_ms;
        if (!ok) {
            pass = false;
            std::strncat(failed, kInfo[i].name, sizeof failed - std::strlen(failed) - 2);
            std::strncat(failed, " ", sizeof failed - std::strlen(failed) - 1);
        }
        NNH_LOG_INFO(example, "determinism bench: %s avg %.4f ms worst %.4f ms (target < %.2f ms) %s", kInfo[i].name,
                     avg, worsts_[i], kInfo[i].target_ms, judged ? (ok ? "PASS" : "FAIL") : "not judged");
    }
    NNH_LOG_INFO(example, "determinism bench: sink %08X, sizes Random %u Checksum %u StepClock %u B", sink_,
                 static_cast<unsigned>(sizeof(nnh::Random)), static_cast<unsigned>(sizeof(nnh::Checksum)),
                 static_cast<unsigned>(sizeof(nnh::StepClock)));
    if (!judged) NNH_LOG_INFO(example, "determinism bench: not judged (%s)", nnh::build::flavor_name());
    else if (pass) NNH_LOG_INFO(example, "determinism bench: PASS");
    else NNH_LOG_INFO(example, "determinism bench: FAIL (%s)", failed);
}
