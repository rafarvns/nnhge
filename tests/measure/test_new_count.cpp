// The operator new count (spec 038 T5.1, FR-12, AC-7), fed by the test framework's own operator new through
// note_new(), as a game's own replacement feeds it: one new per frame reads one, 600 over 600 frames.

#include "alloc_counter.hpp"
#include "nnh/app.hpp"
#include "nnh/build.hpp"
#include "nnh/platform_fake.hpp"
#include "nnh/profile.hpp"
#include "test.hpp"

namespace fake = nnh::platform_fake;

namespace {

void restart() {
    nnh::shutdown();
    fake::reset();
    CHECK(nnh::init({}));
    nnh::test::alloc_counter::on_new(&nnh::profile::note_new);
}

void one_new() {
    int* p = new int(7);
    CHECK(*p == 7);
    delete p;
}

} // namespace

NNH_TEST(new_count_one_new_per_frame_reads_one) {
    restart();
    CHECK(nnh::frame());
    CHECK(nnh::frame());
    for (int i = 0; i < 5; ++i) {
        one_new();
        CHECK(nnh::frame());
        CHECK(nnh::profile::new_calls_last_frame() == (nnh::build::kDevToolsEnabled ? 1u : 0u));
    }
    for (int i = 0; i < 3; ++i) {
        one_new();
        one_new();
        one_new();
    }
    CHECK(nnh::frame());
    CHECK(nnh::profile::new_calls_last_frame() == (nnh::build::kDevToolsEnabled ? 9u : 0u));
    CHECK(nnh::profile::counting_new() == nnh::build::kDevToolsEnabled);
    nnh::test::alloc_counter::on_new(nullptr);
    nnh::shutdown();
}

NNH_TEST(new_count_600_over_600_frames) {
    restart();
    CHECK(nnh::frame());
    const std::uint64_t mark = nnh::profile::new_calls();
    for (int i = 0; i < 600; ++i) {
        one_new();
        CHECK(nnh::frame());
    }
    CHECK(nnh::profile::new_calls() - mark == (nnh::build::kDevToolsEnabled ? 600u : 0u));
    nnh::test::alloc_counter::on_new(nullptr);
    nnh::shutdown();
}

NNH_TEST(new_count_no_new_reads_zero) {
    restart();
    CHECK(nnh::frame());
    CHECK(nnh::frame());
    CHECK(nnh::profile::new_calls_last_frame() == 0); // the engine's frame allocates nothing
    nnh::test::alloc_counter::on_new(nullptr);
    const std::uint64_t mark = nnh::profile::new_calls();
    one_new(); // not fed any more: not counted
    CHECK(nnh::profile::new_calls() == mark);
    nnh::shutdown();
}
