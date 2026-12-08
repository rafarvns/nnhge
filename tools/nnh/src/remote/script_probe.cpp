// The headroom line of a script (see script_probe.hpp).

#include "remote/script_probe.hpp"

#include <cstdio>

#include "nnh/profile.hpp"

namespace nnh::tool::remote {
namespace {

const char* const kUsage = "usage: headroom [window N] [grid MS] [strict] [expect >= MS] [within N]";

/// Milliseconds with at most 3 decimals ("2", "0.25") into microseconds. False for anything else.
bool parse_ms(const std::string& s, std::int64_t& us) {
    std::int64_t whole = 0, frac = 0;
    int digits = 0, decimals = -1;
    for (char c : s) {
        if (c == '.' && decimals < 0) {
            decimals = 0;
        } else if (c >= '0' && c <= '9') {
            if (decimals >= 0) {
                if (++decimals > 3) return false;
                frac = frac * 10 + (c - '0');
            } else {
                whole = whole * 10 + (c - '0');
                if (++digits > 4) return false;
            }
        } else {
            return false;
        }
    }
    if (digits == 0 || decimals == 0) return false;
    for (int d = decimals < 0 ? 0 : decimals; d < 3; ++d) frac *= 10;
    us = whole * 1000 + frac;
    return true;
}

/// "1.50 ms" from microseconds.
std::string ms_words(std::int64_t us) {
    char text[32];
    std::snprintf(text, sizeof text, "%lld.%02lld ms", static_cast<long long>(us / 1000),
                  static_cast<long long>(us % 1000 / 10));
    return text;
}

} // namespace

std::string read_headroom_arguments(const std::vector<Token>& a, Step& step) {
    step.frames = kHeadroomDefaultWithin;
    bool window = false, grid = false, expect = false, within = false;
    for (std::size_t i = 1; i < a.size();) {
        if (a[i].quoted) return kUsage;
        const std::string w = lower(a[i].text);
        const bool has_next = i + 1 < a.size() && !a[i + 1].quoted;
        if (w == "strict" && !step.strict) {
            step.strict = true;
            ++i;
        } else if (w == "window" && has_next && !window) {
            std::uint32_t n = 0;
            if (!parse_frames(a[i + 1].text, n) || n < 10 || n > 600) return "window is 10 to 600 frames";
            step.window = static_cast<std::uint16_t>(n);
            window = true;
            i += 2;
        } else if (w == "grid" && has_next && !grid) {
            std::int64_t us = 0;
            if (!parse_ms(a[i + 1].text, us) || us < 50 || us > 2000 || us % 10 != 0)
                return "grid is 0.05 to 2 ms in steps of 0.01";
            step.grid_us = static_cast<std::uint32_t>(us);
            grid = true;
            i += 2;
        } else if (w == "expect" && i + 2 < a.size() && !expect) {
            if (a[i + 1].text != ">=") return "expect is 'expect >= MS'";
            std::int64_t us = 0;
            if (a[i + 2].quoted || !parse_ms(a[i + 2].text, us) || us > 16'714) return "expect >= MS: 0 to 16.714 ms";
            step.minimum_us = us;
            expect = true;
            i += 3;
        } else if (w == "within" && has_next && !within) {
            if (!parse_frames(a[i + 1].text, step.frames)) return "frames must be a whole number 1 to 216000";
            within = true;
            i += 2;
        } else {
            return kUsage;
        }
    }
    return "";
}

detail::remote::ProbeAsk headroom_ask(const Step& step) {
    detail::remote::ProbeAsk ask;
    ask.strict = step.strict;
    if (step.window != 0) ask.window = step.window;
    if (step.grid_us != 0) ask.grid = static_cast<std::uint16_t>(step.grid_us / 10);
    return ask;
}

std::string headroom_line(const detail::remote::ProbeRecord& r) {
    profile::HeadroomResult result;
    result.state = static_cast<profile::HeadroomState>(r.state);
    result.headroom = Duration::from_us(r.headroom_us);
    result.grid = Duration::from_us(r.grid_us);
    result.losing = (r.flags & detail::remote::kProbeLosing) != 0;
    result.confirmations = r.confirmations;
    result.windows = r.windows;
    result.frames = static_cast<int>(r.frames);
    result.verdict = (r.flags & detail::remote::kProbeMeasuredOnly) != 0 ? profile::Verdict::MeasuredOnly
                                                                         : profile::Verdict::Pass;
    char line[profile::kMeterLineChars];
    profile::format(line, sizeof line, result);
    return line;
}

std::string headroom_check(const Step& step, const detail::remote::ProbeRecord& r) {
    using profile::HeadroomState;
    const auto state = static_cast<HeadroomState>(r.state);
    if (state == HeadroomState::Running) return "a probe already runs on the console (started by the game?)";
    if (state == HeadroomState::Cancelled || state == HeadroomState::Idle) return "the probe was cancelled";
    if (step.minimum_us < 0) return "";
    if ((r.flags & detail::remote::kProbeMeasuredOnly) != 0) return ""; // the simulator, a Debug build: measured only
    if (state == HeadroomState::Inconclusive) return "headroom inconclusive, expected >= " + ms_words(step.minimum_us);
    if ((r.flags & detail::remote::kProbeLosing) != 0 || r.headroom_us < step.minimum_us) {
        return "headroom " + ms_words(r.headroom_us) + ", expected >= " + ms_words(step.minimum_us);
    }
    return "";
}

} // namespace nnh::tool::remote
