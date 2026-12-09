// A profile scope of the previous frame by name (spec 038 T3.3, FR-9, AC-5).

#include "nnh/app.hpp"
#include "nnh/build.hpp"
#include "nnh/gfx.hpp"
#include "nnh/platform_fake.hpp"
#include "nnh/profile.hpp"
#include "test.hpp"

namespace fake = nnh::platform_fake;
using nnh::Duration;

namespace {

void fresh() {
    nnh::shutdown();
    fake::reset();
    CHECK(nnh::init());
}

} // namespace

NNH_TEST(profile_scope_engine_scope_found_by_text) {
    nnh::shutdown();
    fake::reset();
    fake::remote_connect(); // a PC attached: the engine's "remote" scope runs every frame
    CHECK(nnh::init());
    CHECK(nnh::frame());
    char name[] = "remote"; // another address, the same text
    nnh::profile::ScopeStats s{};
    CHECK(nnh::frame());
    CHECK(nnh::frame());
    if constexpr (!nnh::build::kDevToolsEnabled) {
        CHECK(!nnh::profile::scope(name, s)); // Release records no scope
        return;
    }
    CHECK(nnh::profile::scope(name, s));
    CHECK(s.calls >= 1);
    {
        NNH_PROFILE_SCOPE("game part");
        fake::advance_time(Duration::from_ms(2));
    }
    {
        NNH_PROFILE_SCOPE("game part"); // a second place with the same name adds up
        fake::advance_time(Duration::from_ms(1));
    }
    CHECK(nnh::frame());
    char game[] = "game part";
    CHECK(nnh::profile::scope(game, s));
    CHECK(s.calls == 2);
    CHECK(s.total.ms() == 3);
    nnh::shutdown();
}

NNH_TEST(profile_scope_unknown_name_false) {
    fresh();
    CHECK(nnh::frame());
    CHECK(nnh::frame());
    nnh::profile::ScopeStats s{nullptr, Duration{7}, 9};
    CHECK(!nnh::profile::scope("no such scope", s));
    CHECK(!nnh::profile::scope(nullptr, s));
    CHECK(s.calls == 9); // untouched
    nnh::shutdown();
}
