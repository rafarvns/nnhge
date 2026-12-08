// `expect-same-picture NAME_A NAME_B` (spec 039 AC-2, T4.2): the parser takes two names of earlier screenshots; the
// runner compares the pictures once every screenshot is in and fails at the line with the first differing pixel.

#include <string>

#include "fake_console.hpp"
#include "remote/picture_compare.hpp"
#include "remote/script_runner.hpp"
#include "test.hpp"

using namespace nnh::tool::remote;
using nnh::tool::test::FakeConsole;

namespace {

ScriptRunner runner_for(const std::string& text) {
    return ScriptRunner(parse_script(text, "t.nnhs").script, RunnerOptions{.interactive = false, .quit_at_end = false});
}

bool has_error(const ParsedScript& p, const std::string& part) {
    for (const std::string& e : p.errors)
        if (e.find(part) != std::string::npos) return true;
    return false;
}

RgbImage picture(std::uint16_t w, std::uint16_t h, std::uint8_t v) {
    RgbImage i;
    i.width = w, i.height = h;
    i.rgb.assign(static_cast<std::size_t>(w) * h * 3, v);
    return i;
}

} // namespace

NNH_TEST(parses_two_names) {
    const ParsedScript p = parse_script("screenshot glyphs\nwait 2\nscreenshot cached\nexpect-same-picture glyphs cached\n", "t.nnhs");
    CHECK(p.errors.empty());
    CHECK(p.script.steps.size() == 5);
    if (p.script.steps.size() != 5) return;
    const Step& s = p.script.steps[3];
    CHECK(s.command == Command::ExpectSamePicture && s.text == "glyphs" && s.value == "cached" && s.line == 4);
    CHECK(p.script.warnings.empty());
}

NNH_TEST(refuses_unknown_shot) {
    CHECK(has_error(parse_script("screenshot a\nexpect-same-picture a b\n", "t.nnhs"), "t.nnhs:2: no screenshot 'b' earlier"));
    CHECK(has_error(parse_script("expect-same-picture a a\nscreenshot a\n", "t.nnhs"), "no screenshot 'a' earlier"));
    CHECK(has_error(parse_script("screenshot a\nexpect-same-picture a\n", "t.nnhs"), "usage: expect-same-picture NAME_A NAME_B"));
    CHECK(has_error(parse_script("screenshot a\nexpect-same-picture a \"a\"\n", "t.nnhs"), "only TEXT goes in double quotes"));
}

NNH_TEST(refuses_one_picture_compared_with_itself) {
    // review 039: a compare must name two pictures, each taken once (a reshot name would compare the last one)
    CHECK(has_error(parse_script("screenshot a\nexpect-same-picture a a\n", "t.nnhs"), "t.nnhs:2: expect-same-picture compares two different"));
    CHECK(has_error(parse_script("screenshot a\nscreenshot a\nscreenshot b\nexpect-same-picture a b\n", "t.nnhs"),
                    "t.nnhs:4: screenshot 'a' is taken more than once"));
    CHECK(has_error(parse_script("screenshot a\nscreenshot b\nexpect-same-picture a b\nscreenshot a\n", "t.nnhs"),
                    "t.nnhs:4: screenshot 'a' is compared by expect-same-picture"));
    CHECK(parse_script("screenshot a\nscreenshot a\nscreenshot b\nscreenshot c\nexpect-same-picture b c\n", "t.nnhs")
              .errors.empty()); // a name no compare uses may still be reused
}

NNH_TEST(compare_pictures_names_the_first_difference) {
    RgbImage a = picture(4, 3, 9), b = picture(4, 3, 9);
    CHECK(compare_pictures(a, b).empty());
    b.rgb[(2 * 4 + 1) * 3 + 1] = 200;
    b.rgb[(2 * 4 + 3) * 3 + 0] = 1;
    CHECK(compare_pictures(a, b) == "pixel (1, 2): 9,9,9 vs 9,200,9 (2 pixels differ)");
    CHECK(compare_pictures(picture(4, 3, 0), picture(3, 4, 0)) == "sizes differ: 4x3 vs 3x4");
}

NNH_TEST(equal_pictures_pass) {
    ScriptRunner r = runner_for("wait 5\nscreenshot a\nwait 5\nscreenshot b\nexpect-same-picture a b\n");
    FakeConsole c(r);
    r.start();
    c.run_until_finished(200);
    CHECK(r.verdict() == Verdict::Pass);
    c.collect();
    CHECK(c.noted("same picture: a = b"));
}

NNH_TEST(one_pixel_differs_fails_with_position) {
    ScriptRunner r = runner_for("wait 5\nscreenshot a\nwait 5\nscreenshot b\nexpect-same-picture a b\n");
    FakeConsole c(r);
    c.mark_frame = 12, c.mark_x = 7, c.mark_y = 3; // b's frame (a screenshot takes one)
    r.start();
    c.run_until_finished(200);
    CHECK(r.verdict() == Verdict::Fail);
    c.collect();
    CHECK(c.noted("FAIL at t.nnhs:5: a and b differ on the top screen at pixel (7, 3): 127,127,127 vs 16,127,127 "
                  "(1 pixel differs)"));
}
