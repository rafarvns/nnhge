// The headroom line (spec 038 T4.6, FR-6, AC-3): parsing, the barrier against the fake console, `expect >= MS` on strict
// (judged) and measured-only results, inconclusive, the typed command printing the console's line.

#include <string>

#include "fake_console.hpp"
#include "remote/script_probe.hpp"
#include "remote/script_runner.hpp"
#include "test.hpp"

using namespace nnh::tool::remote;
using nnh::tool::test::FakeConsole;
namespace wire = nnh::detail::remote;

namespace {

ParsedScript parse(const char* text) { return parse_script(text, "t.nnhs"); }

/// Runs `text` against a fake console answering a probe with `result`. @return the exit code.
int run_with(const char* text, const wire::ProbeRecord& result) {
    ParsedScript p = parse(text);
    CHECK(p.errors.empty());
    ScriptRunner r(p.script, RunnerOptions{});
    FakeConsole c(r);
    c.probe_result = result;
    r.start();
    c.run_until_finished(20000);
    return r.exit_code();
}

/// A judged (strict) result of `headroom_us`.
wire::ProbeRecord judged(std::uint32_t headroom_us) {
    return wire::ProbeRecord{.state = 2, .headroom_us = headroom_us, .grid_us = 250, .confirmations = 2, .windows = 9,
                             .frames = 640};
}

} // namespace

NNH_TEST(script_probe_parse_headroom_options) {
    ParsedScript p = parse("headroom\nheadroom window 120 grid 0.5 strict expect >= 2.0 within 900\n");
    CHECK(p.errors.empty());
    CHECK(p.script.steps.size() == 3);
    const Step& plain = p.script.steps[0];
    CHECK(plain.command == Command::Headroom && plain.frames == kHeadroomDefaultWithin && plain.minimum_us == -1 &&
          !plain.strict && plain.window == 0 && plain.grid_us == 0);
    const wire::ProbeAsk ask = headroom_ask(plain);
    CHECK(ask.window == 60 && ask.grid == 25 && !ask.strict);
    const Step& full = p.script.steps[1];
    CHECK(full.window == 120 && full.grid_us == 500 && full.strict && full.minimum_us == 2000 && full.frames == 900);
    const wire::ProbeAsk a2 = headroom_ask(full);
    CHECK(a2.window == 120 && a2.grid == 50 && a2.strict);
    for (const char* bad : {"headroom window 5\n", "headroom grid 3\n", "headroom grid 0.055\n", "headroom expect > 2\n",
                            "headroom expect >= 20\n", "headroom strict strict\n", "headroom \"x\"\n",
                            "headroom within 0\n", "headroom window\n"}) {
        CHECK(!parse(bad).errors.empty());
    }
    CHECK(parse("pause\nheadroom\nresume\n").errors.empty()); // allowed while paused (FR-5)
}

NNH_TEST(script_probe_strict_1_5_fails_expect_2) {
    CHECK(run_with("wait 10\nheadroom strict expect >= 2.0\n", judged(1500)) == 1);
}

NNH_TEST(script_probe_strict_1_5_passes_expect_1) {
    CHECK(run_with("wait 10\nheadroom strict expect >= 1.0\n", judged(1500)) == 0);
}

NNH_TEST(script_probe_measured_only_passes) {
    wire::ProbeRecord measured = judged(1500);
    measured.flags = wire::kProbeMeasuredOnly;
    CHECK(run_with("wait 10\nheadroom expect >= 2.0\n", measured) == 0);
    wire::ProbeRecord losing = judged(0);
    losing.flags = wire::kProbeLosing;
    CHECK(run_with("wait 10\nheadroom strict expect >= 0.25\n", losing) == 1);
}

NNH_TEST(script_probe_inconclusive_fails_expect) {
    wire::ProbeRecord r = judged(0);
    r.state = 3;
    CHECK(run_with("wait 10\nheadroom strict expect >= 1.0\n", r) == 1);
    CHECK(run_with("wait 10\nheadroom strict\n", r) == 0); // without expect: a warning
}

NNH_TEST(script_probe_barrier_then_the_clock_goes_on) {
    ParsedScript p = parse("wait 10\nheadroom\ntap A\n");
    ScriptRunner r(p.script, RunnerOptions{});
    FakeConsole c(r);
    c.probe_frames = 50;
    r.start();
    c.run_until_finished(2000);
    CHECK(r.exit_code() == 0);
    CHECK(c.noted("line 2: headroom: 3.25 ms (grid 0.25 ms, 2 confirmations, 9 windows, 640 frames)"));
    const auto probes = c.of_type(wire::MessageType::Probe);
    const auto taps = c.of_type(wire::MessageType::Buttons);
    CHECK(probes.size() == 1 && taps.size() == 2);
    CHECK(taps.size() == 2 && probes.size() == 1 && taps[0].frame > probes[0].frame + 50); // after the record
}

NNH_TEST(script_probe_no_answer_times_out) {
    ParsedScript p = parse("wait 10\nheadroom within 40\n");
    ScriptRunner r(p.script, RunnerOptions{});
    FakeConsole c(r);
    c.probe_frames = 100000;
    r.start();
    c.run_until_finished(400);
    CHECK(r.exit_code() == 1);
    CHECK(c.noted("headroom: no result by frame"));
}

NNH_TEST(script_probe_typed_command_prints_line) {
    ScriptRunner r(Script{}, RunnerOptions{.interactive = true, .quit_at_end = false});
    FakeConsole c(r);
    r.start();
    r.on_typed("headroom window 30 strict");
    c.run(60);
    const auto probes = c.of_type(wire::MessageType::Probe);
    CHECK(probes.size() == 1 && probes[0].id == 30 && (probes[0].stick & wire::kProbeStrict) != 0);
    CHECK(c.noted("headroom: probing"));
    CHECK(c.noted("headroom: 3.25 ms (grid 0.25 ms, 2 confirmations, 9 windows, 640 frames)"));
    r.on_typed("help");
    c.run(1);
    CHECK(c.noted("headroom [window N]"));
}
