// The engine version line at start (spec 034 FR-4, AC-1): Debug and Development builds log `NNHGE <version>
// (<flavour>)` right before the `started "..."` line; Release builds log neither (their info lines are
// compiled out).

#include "nnh/app.hpp"
#include "nnh/build.hpp"
#include "nnh/log.hpp"
#include "nnh/platform_fake.hpp"
#include "nnh/version.hpp"
#include "test.hpp"

#include <cstdio>
#include <cstring>

namespace fake = nnh::platform_fake;

namespace {

struct Lines {
    int count = 0;
    char text[8][nnh::log::kMaxLineLength] = {};
};

void keep(nnh::LogLevel, const char* line, void* user) {
    auto* lines = static_cast<Lines*>(user);
    if (lines->count < 8) std::snprintf(lines->text[lines->count], sizeof lines->text[0], "%s", line);
    ++lines->count;
}

/// Index of the first line holding `part`, else -1.
int find(const Lines& lines, const char* part) {
    for (int k = 0; k < lines.count && k < 8; ++k) {
        if (std::strstr(lines.text[k], part) != nullptr) return k;
    }
    return -1;
}

} // namespace

NNH_TEST(init_logs_the_engine_version_right_before_the_started_line) {
    nnh::shutdown();
    fake::reset();
    nnh::log::reset();
    Lines lines;
    CHECK(nnh::log::add_sink(keep, &lines));
    CHECK(nnh::init());
    char expected[64];
    std::snprintf(expected, sizeof expected, "NNHGE %s (%s)", nnh::version_string(),
                  nnh::build::flavor_name());
    const int version_at = find(lines, expected);
    const int started_at = find(lines, "started \"");
#if NNH_LOG_MIN_LEVEL <= 2
    CHECK(version_at >= 0);
    CHECK(started_at == version_at + 1);
#else
    CHECK(version_at < 0 && started_at < 0);
#endif
    nnh::log::remove_sink(keep, &lines);
    nnh::shutdown();
}
