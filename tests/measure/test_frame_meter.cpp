// The frame meter (nnh/profile.hpp, spec 038 FR-1, FR-2, AC-1): counts from given times, the verdict and its line.

#include <cstring>

#include "nnh/log.hpp"
#include "nnh/platform_fake.hpp"
#include "nnh/profile.hpp"
#include "test.hpp"

namespace fake = nnh::platform_fake;
using nnh::Duration;
using nnh::profile::FrameMeter;
using nnh::profile::Verdict;

namespace {

Duration us(std::int64_t v) { return Duration::from_us(v); }

void add_n(FrameMeter& m, int n, Duration d) {
    for (int i = 0; i < n; ++i) m.add(d);
}

FrameMeter strict() { return FrameMeter({.strict = true}); }

} // namespace

NNH_TEST(frame_meter_600_frames_pass) {
    fake::reset(); // the fake "simulator": frame times not judged
    FrameMeter m = strict();
    add_n(m, 600, us(16'700));
    CHECK(m.counts().frames == 600);
    CHECK(m.counts().slots == 600);
    CHECK(m.counts().slots_lost == 0);
    CHECK(m.counts().late == 0);
    CHECK(m.verdict() == Verdict::Pass);
    CHECK(m.passed());
    FrameMeter measured;
    add_n(measured, 600, us(16'700));
    CHECK(measured.verdict() == Verdict::MeasuredOnly);
    CHECK(measured.passed());
}

NNH_TEST(frame_meter_one_34_fails_judged) {
    fake::reset();
    FrameMeter m = strict();
    add_n(m, 300, us(16'700));
    m.add(us(34'000));
    add_n(m, 299, us(16'700));
    CHECK(m.counts().frames == 600);
    CHECK(m.counts().slots_lost == 1);
    CHECK(m.verdict() == Verdict::Fail);
    CHECK(!m.passed());
    FrameMeter measured; // AC-1: the default verdict on the "simulator" is measured only and passes
    add_n(measured, 300, us(16'700));
    measured.add(us(34'000));
    CHECK(measured.counts().slots_lost == 1);
    CHECK(measured.verdict() == Verdict::MeasuredOnly);
    CHECK(measured.passed());
}

NNH_TEST(frame_meter_late_and_stalls_counted) {
    FrameMeter m = strict();
    add_n(m, 10, us(17'500));
    m.add(us(100'000));
    CHECK(m.counts().late == 10);
    CHECK(m.counts().stalls == 1);
    CHECK(m.counts().slots_lost == 5);
    CHECK(m.counts().slots == 16);
    CHECK(m.verdict() == Verdict::Fail);
    FrameMeter late = strict();
    add_n(late, 10, us(17'500)); // late frames are reported, not judged
    CHECK(late.verdict() == Verdict::Pass);
}

NNH_TEST(frame_meter_skipped_not_counted) {
    FrameMeter m = strict();
    m.skip(2);
    m.add(us(100'000));
    m.add(us(50'000));
    m.add(us(16'700));
    CHECK(m.counts().frames == 1);
    CHECK(m.counts().skipped == 2);
    CHECK(m.counts().slots_lost == 0);
    CHECK(m.verdict() == Verdict::Pass);
    m.add(Duration{}); // no time measured (a Release build's update()): not a frame
    m.add(Duration{-5});
    CHECK(m.counts().frames == 1);
}

NNH_TEST(frame_meter_stop_keeps_counts) {
    FrameMeter m = strict();
    CHECK(m.running());
    add_n(m, 3, us(16'000));
    m.stop();
    CHECK(!m.running());
    m.add(us(16'000));
    CHECK(m.counts().frames == 3);
    m.start();
    CHECK(m.running());
    CHECK(m.counts().frames == 0); // start() counts afresh
    m.add(us(16'000));
    m.reset();
    CHECK(m.counts().frames == 0);
    CHECK(m.running());
    CHECK(m.verdict() == Verdict::None);
    CHECK(!m.passed());
}

NNH_TEST(frame_meter_worst_and_average) {
    FrameMeter m;
    m.add(us(16'000));
    m.add(us(18'000));
    m.add(us(17'000));
    CHECK(m.counts().worst == us(18'000));
    CHECK(m.counts().total == us(51'000));
    CHECK(m.counts().average() == us(17'000));
    CHECK(FrameMeter{}.counts().average() == Duration{});
}

NNH_TEST(frame_meter_works_in_every_build) {
    // The arithmetic is the same in Release (Q11): this test runs in pc-release too.
    FrameMeter m = strict();
    add_n(m, 5, us(16'700));
    CHECK(m.counts().frames == 5);
    CHECK(m.verdict() == Verdict::Pass);
}

NNH_TEST(frame_meter_line_fits_log_message) {
    FrameMeter m = strict();
    add_n(m, 9999, us(16'700));
    m.add(us(9'999'000)); // a 10 s frame: the widest numbers a window shows
    char line[nnh::profile::kMeterLineChars];
    const int n = m.format(line, sizeof line, "a label of twenty-four c");
    CHECK(n > 0);
    CHECK(n < nnh::profile::kMeterLineChars);
    CHECK(static_cast<int>(std::strlen(line)) == n);
    CHECK(nnh::profile::kMeterLineChars <= static_cast<int>(nnh::log::kMaxLineLength) - 32); // room for the prefix
    char small[16];
    const int s = m.format(small, sizeof small, "x");
    CHECK(s == 15);
    CHECK(std::strlen(small) == 15);
}

NNH_TEST(frame_meter_line_words_pass_fail_measured_only) {
    fake::reset();
    char line[nnh::profile::kMeterLineChars];
    FrameMeter pass = strict();
    add_n(pass, 600, us(16'700));
    pass.add(us(17'400));
    pass.format(line, sizeof line, "replay");
    CHECK(std::strcmp(line, "replay: 601 frames, 0 slots lost, 1 late, 0 stalls, worst 17.4 ms, avg 16.7 ms: "
                            "60 Hz PASS") == 0);
    FrameMeter fail = strict();
    fail.add(us(34'000));
    fail.format(line, sizeof line, "doors");
    CHECK(std::strcmp(line, "doors: 1 frames, 1 slots lost, 0 late, 0 stalls, worst 34.0 ms, avg 34.0 ms: "
                            "60 Hz FAIL") == 0);
    FrameMeter measured;
    measured.add(us(34'000));
    measured.format(line, sizeof line, nullptr);
    CHECK(std::strcmp(line, "1 frames, 1 slots lost, 0 late, 0 stalls, worst 34.0 ms, avg 34.0 ms: "
                            "60 Hz PASS (measured only)") == 0);
}

NNH_TEST(frame_meter_no_frames_line) {
    char line[nnh::profile::kMeterLineChars];
    FrameMeter m;
    m.format(line, sizeof line, "gate");
    CHECK(std::strcmp(line, "gate: no frames") == 0);
}
