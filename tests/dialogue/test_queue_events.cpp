// A queue's events (spec 036 FR-8, AC-4): a scripted conversation (say ×3, advance twice, cut, clear) gives a golden
// list of (frame, event, id, reason); every event carries the queue's tag; nothing is published without `publish`.

#include <vector>

#include "dialogue_fixture.hpp"

using namespace dialogue_test;
using nnh::DialogueQueue;
using nnh::LineEnd;

namespace {

struct Seen {
    int frame;
    char what; ///< 'S' started, 'E' ended, 'I' idle
    std::uint32_t tag;
    std::uint32_t id;
    LineEnd reason;
    bool operator==(const Seen&) const = default;
};

std::vector<Seen> g_seen;
int g_frame = 0;

struct Listen {
    nnh::Subscription a = nnh::events::subscribe<nnh::DialogueLineStarted>(
        [](const nnh::DialogueLineStarted& e) { g_seen.push_back({g_frame, 'S', e.tag, e.id, LineEnd::Finished}); });
    nnh::Subscription b = nnh::events::subscribe<nnh::DialogueLineEnded>(
        [](const nnh::DialogueLineEnded& e) { g_seen.push_back({g_frame, 'E', e.tag, e.id, e.reason}); });
    nnh::Subscription c = nnh::events::subscribe<nnh::DialogueIdle>(
        [](const nnh::DialogueIdle& e) { g_seen.push_back({g_frame, 'I', e.tag, 0, LineEnd::Finished}); });
};

/// Frame f: update (from frame 1), the script's actions, then nnh::frame() delivers what was published.
template <typename Script>
void run(DialogueQueue& q, int frames, Script&& script) {
    for (g_frame = 0; g_frame <= frames; ++g_frame) {
        if (g_frame > 0) q.update();
        script(g_frame);
        frame();
    }
}

} // namespace

NNH_TEST(scripted_conversation_matches_golden) {
    start();
    g_seen.clear();
    Listen listen;
    nnh::DialogueDesc d = simple();
    d.publish = true;
    d.tag = 5;
    DialogueQueue q = make(d);
    run(q, 90, [&](int f) {
        if (f == 0) {
            q.say({.text = "one two three four", .id = 1});
            q.say({.text = "two", .id = 2});
            q.say({.text = "three", .id = 3});
        }
        if (f == 30 || f == 35) q.advance(); // whole, then ended
        if (f == 50) q.cut({.text = "urgent", .id = 9});
        if (f == 80) q.clear();
    });
    const std::vector<Seen> golden = {
        {0, 'S', 5, 1, LineEnd::Finished},  {35, 'E', 5, 1, LineEnd::Advanced}, {45, 'S', 5, 2, LineEnd::Finished},
        {50, 'E', 5, 2, LineEnd::Cut},      {50, 'S', 5, 9, LineEnd::Finished}, {80, 'E', 5, 9, LineEnd::Cleared},
        {80, 'I', 5, 0, LineEnd::Finished},
    };
    CHECK(g_seen == golden);
    if (g_seen != golden) {
        for (const Seen& s : g_seen) std::printf("    %d %c %u %u %d\n", s.frame, s.what, s.tag, s.id, int(s.reason));
    }
}

NNH_TEST(events_carry_the_queue_tag) {
    start();
    g_seen.clear();
    Listen listen;
    nnh::DialogueDesc d = simple();
    d.publish = true;
    d.base = nnh::Frames{5};
    d.tag = 1;
    DialogueQueue a = make(d);
    d.tag = 2;
    DialogueQueue b = make(d);
    a.say({.text = "a", .id = 10});
    b.say({.text = "b", .id = 20});
    for (g_frame = 0; g_frame < 8; ++g_frame) {
        a.update();
        b.update();
        frame();
    }
    // started a, started b (frame 0's say, delivered in the first frame), then each one's end and idle on frame 4
    const std::vector<Seen> golden = {
        {0, 'S', 1, 10, LineEnd::Finished}, {0, 'S', 2, 20, LineEnd::Finished}, {4, 'E', 1, 10, LineEnd::Finished},
        {4, 'I', 1, 0, LineEnd::Finished},  {4, 'E', 2, 20, LineEnd::Finished}, {4, 'I', 2, 0, LineEnd::Finished},
    };
    CHECK(g_seen == golden);
}

NNH_TEST(no_events_without_publish) {
    start();
    g_seen.clear();
    Listen listen;
    DialogueQueue q = make(simple());
    run(q, 80, [&](int f) {
        if (f == 0) q.say({.text = "x", .id = 1});
        if (f == 10) q.cut({.text = "y", .id = 2});
        if (f == 20) q.advance();
    });
    CHECK(g_seen.empty());
}
