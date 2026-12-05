// Script runner, script mode (remote/script_runner.hpp, spec 013 T3.5): the console refusing or dropping a message,
// and the Bye after such a FAIL (FB-017), against the fake console of fake_console.hpp (a game built before FB-017).

#include <string>

#include "fake_console.hpp"
#include "remote/script_runner.hpp"
#include "test.hpp"

using namespace nnh::tool::remote;
using nnh::tool::test::FakeConsole;
namespace wire = nnh::detail::remote;

namespace {

Script script_of(const std::string& text) {
    ParsedScript p = parse_script(text, "t.nnhs");
    return p.script;
}

ScriptRunner runner_for(const std::string& text, bool quit = false) {
    return ScriptRunner(script_of(text), RunnerOptions{.interactive = false, .quit_at_end = quit});
}

} // namespace

NNH_TEST(runner_fails_on_rejected_and_dropped_messages) {
    for (int dropped = 0; dropped < 2; ++dropped) {
        ScriptRunner r = runner_for("wait 30\npress A\nwait 30\n");
        FakeConsole c(r);
        r.start();
        c.run(3);
        const wire::Message press = c.of_type(wire::MessageType::Buttons).at(0);
        std::uint8_t out[wire::kMaxFixedRecord];
        const std::size_t n = dropped ? wire::encode_dropped_record(press.seq, out)
                                      : wire::encode_rejected_record(press.seq, wire::Reject::Range, out);
        c.to_pc(out, n);
        CHECK(r.verdict() == Verdict::Fail);
        CHECK(c.noted(dropped ? "FAIL at t.nnhs:2: the console's queue was full (message dropped)"
                              : "FAIL at t.nnhs:2: the console rejected the message (value out of range)"));
    }
}

// FB-017: an expect that matched before a screenshot already sent (frame 6) puts the next input (frame 4) out of
// order. The FAIL's Bye must still be in order, or the console refuses it too and the game never quits.
NNH_TEST(runner_bye_after_a_rejected_message_reaches_the_game) {
    ScriptRunner r = runner_for("wait 5\nscreenshot s\nexpect \"ready\" 300\nrelease A\nwait 30\n", true);
    FakeConsole c(r);
    c.logs[3] = {"ready"};
    r.start();
    c.run(20);
    CHECK(r.verdict() == Verdict::Fail && r.finished() && r.exit_code() == 1);
    CHECK(c.noted("FAIL at t.nnhs:4: the console rejected the message (frame out of order)"));
    CHECK(c.rejected == 1); // the release only
    CHECK(c.byes == 1 && c.quit);
}

// FB-017's second form: a Late input while later input of the segment is already queued on the console.
NNH_TEST(runner_bye_after_late_input_waits_behind_what_was_sent) {
    ScriptRunner r = runner_for("tap A\nwait 30\ntap B\n", true);
    FakeConsole c(r);
    r.start();
    c.run(60);
    CHECK(r.verdict() == Verdict::Fail && c.noted("(late)"));
    CHECK(c.rejected == 0);
    CHECK(c.byes == 1 && c.quit);
    std::uint32_t last = 0;
    for (const wire::Message& m : c.of_type(wire::MessageType::Buttons)) last = m.frame > last ? m.frame : last;
    const auto byes = c.of_type(wire::MessageType::Bye);
    CHECK(last > 30 && byes.size() == 1 && byes[0].frame == last); // tap B's release: the last frame sent
}

// --keep-open: the FAIL's Bye doesn't ask to quit, and it still comes in order behind what was sent.
NNH_TEST(runner_keep_open_bye_after_a_failure_is_in_order_without_quit) {
    ScriptRunner r = runner_for("tap A\nwait 30\ntap B\n", false);
    FakeConsole c(r);
    r.start();
    c.run(60);
    CHECK(r.verdict() == Verdict::Fail && c.noted("(late)"));
    CHECK(c.rejected == 0 && c.byes == 1 && !c.quit);
    const auto byes = c.of_type(wire::MessageType::Bye);
    CHECK(byes.size() == 1 && !byes[0].quit && byes[0].frame > 30);
    CHECK(r.frames_until_quit() == 0); // nothing to wait for: the game stays open
}
