// The line queue (spec 036 FR-1 – FR-5, FR-8 queries; AC-1, AC-2): lines one after the other with the breath, cut,
// a full queue, keys resolved when a line starts, two queues side by side, copies that don't fit, advancing in two steps
// or one, queries that change at once, refresh, misuse. Frame n = after n update() calls.

#include <cstring>

#include "crash/crash_internal.hpp"
#include "dialogue/queue_block.hpp"
#include "dialogue_fixture.hpp"
#include "nnh/build.hpp"

using namespace dialogue_test;
using nnh::DialogueDesc;
using nnh::DialogueLine;
using nnh::DialogueQueue;
using nnh::DialogueText;

namespace {

const char* g_words[2] = {"", ""};

const char* resolve(std::uint32_t key) {
    if (key == nnh::detail::fnv1a32("greeting")) return g_words[0];
    if (key == 7) return g_words[1];
    return nullptr;
}

bool crashes(void (*fn)()) {
    nnh::detail::crash_install();
    return fake::run_expecting_crash(fn);
}

} // namespace

// Review 2026-12-07 (the final pass's 32-bit run): the block holds a SmallFunction aligned as std::max_align_t (16 on
// i386, more than the 8 the block was allocated with), so its constructor crashed on a misaligned SSE store. Every
// queue's block is aligned as its type asks.
NNH_TEST(queue_block_is_aligned_for_its_type) {
    start();
    for (int i = 0; i < 16; ++i) {
        DialogueDesc d = simple();
        d.capacity = 1 + i;
        d.text_bytes = 3 * i;
        DialogueQueue q = make(d);
        static_assert(sizeof(DialogueQueue) == sizeof(void*), "a queue is its block pointer");
        void* block = nullptr;
        std::memcpy(&block, &q, sizeof block);
        CHECK(block != nullptr && reinterpret_cast<std::uintptr_t>(block) % alignof(nnh::detail::DialogueBlock) == 0);
    }
}

NNH_TEST(three_lines_with_breath) {
    start();
    DialogueQueue q = make(simple());
    CHECK(q.idle() && !q.showing());
    CHECK(q.say({.text = "one", .id = 1}) && q.say({.text = "two", .id = 2}) && q.say({.text = "three", .id = 3}));
    CHECK(q.showing() && q.id() == 1 && q.waiting() == 2 && q.just_started() && q.total() == 60);
    updates(q, 59);
    CHECK(q.id() == 1 && q.elapsed() == 59 && !q.just_started());
    q.update(); // frame 60: line 1 ends, the breath begins
    CHECK(!q.showing() && q.waiting() == 2 && !q.idle() && q.id() == 0 && std::strcmp(q.text(), "") == 0);
    updates(q, 9);
    CHECK(!q.showing());
    q.update(); // frame 70
    CHECK(q.id() == 2 && q.elapsed() == 0 && q.just_started() && std::strcmp(q.text(), "two") == 0);
    updates(q, 70); // frame 140: line 3
    CHECK(q.id() == 3 && q.elapsed() == 0 && q.waiting() == 0);
    updates(q, 60);
    CHECK(q.idle());
}

NNH_TEST(cut_on_frame_40_starts_at_once) {
    start();
    DialogueQueue q = make(simple());
    q.say({.text = "one", .id = 1});
    q.say({.text = "two", .id = 2});
    updates(q, 40);
    q.cut({.text = "urgent", .id = 9});
    CHECK(q.id() == 9 && q.elapsed() == 0 && q.waiting() == 0 && q.just_started());
    CHECK(std::strcmp(q.text(), "urgent") == 0);
    updates(q, 60);
    CHECK(q.idle()); // line 2 was dropped
}

NNH_TEST(full_queue_refuses_and_keeps) {
    start();
    DialogueDesc d = simple();
    d.capacity = 2;
    DialogueQueue q = make(d);
    CHECK(q.say({.text = "one", .id = 1}) && q.say({.text = "two", .id = 2}));
    CHECK(!q.say({.text = "three", .id = 3}));
    CHECK(q.id() == 1 && q.waiting() == 1);
    updates(q, 70);
    CHECK(q.id() == 2);
    CHECK(q.say({.text = "three", .id = 3}) && q.waiting() == 1);
}

NNH_TEST(key_resolved_when_line_starts) {
    start();
    DialogueDesc d = simple();
    d.resolver = &resolve;
    DialogueQueue q = make(d);
    g_words[0] = "hello";
    g_words[1] = "Ada";
    q.say({.text = "first", .id = 1});
    q.say({.text = DialogueText::name("greeting"), .speaker = DialogueText::key(7), .id = 2});
    g_words[0] = "bonjour"; // the language changes before the line starts
    updates(q, 70);
    CHECK(q.id() == 2 && std::strcmp(q.text(), "bonjour") == 0 && std::strcmp(q.speaker(), "Ada") == 0);
    CHECK(q.text_chars() == 7);
    q.cut({.text = DialogueText::key(12345), .id = 3}); // unknown key: ""
    CHECK(std::strcmp(q.text(), "") == 0 && q.text_chars() == 0);
}

NNH_TEST(two_queues_independent) {
    start();
    DialogueQueue radio = make(simple());
    DialogueDesc d = simple();
    d.base = nnh::Frames{30};
    DialogueQueue tips = make(d);
    radio.say({.text = "radio", .id = 1});
    tips.say({.text = "tip", .id = 2});
    updates(radio, 40);
    CHECK(radio.elapsed() == 40 && tips.elapsed() == 0 && tips.id() == 2);
    tips.clear();
    CHECK(tips.idle() && radio.id() == 1);
    updates(tips, 10);
    CHECK(radio.elapsed() == 40);
}

NNH_TEST(copy_that_does_not_fit_is_refused) {
    start();
    DialogueDesc d = simple();
    d.text_bytes = 12;
    DialogueQueue q = make(d);
    CHECK(q.say({.text = "1234567", .id = 1}));           // 8 bytes
    CHECK(!q.say({.text = "abcd", .id = 2}));             // 5 more: no room
    CHECK(!q.say({.text = "ab", .speaker = "xy", .id = 2})); // the text fits, the speaker doesn't: nothing kept
    CHECK(q.say({.text = "abc", .id = 3}));               // 4: exactly the rest
    CHECK(q.say({.text = DialogueText::borrow("borrowed"), .id = 4})); // borrowed texts take no bytes
    CHECK(q.waiting() == 2);
    updates(q, 70);
    CHECK(q.id() == 3 && std::strcmp(q.text(), "abc") == 0);
    CHECK(q.say({.text = "1234567", .id = 5})); // line 1's bytes are free again
}

NNH_TEST(advance_two_steps) {
    start();
    DialogueQueue q = make(simple());
    q.say({.text = "Hello world", .id = 1});
    q.update();
    CHECK(q.visible_chars() < 11 && q.text_chars() == 11 && !q.fully_visible());
    q.advance(); // shows it whole
    CHECK(q.showing() && q.fully_visible() && q.visible_chars() == 11);
    q.advance(); // ends it
    CHECK(!q.showing() && q.idle());
}

NNH_TEST(advance_one_step_setting) {
    start();
    DialogueDesc d = simple();
    d.advance_ends_line = true;
    DialogueQueue q = make(d);
    q.say({.text = "Hello world", .id = 1});
    q.update();
    q.advance();
    CHECK(!q.showing());
}

NNH_TEST(breath_after_advanced_line) {
    start();
    DialogueQueue q = make(simple());
    q.say({.text = "a", .id = 1, .show_whole = true});
    q.say({.text = "b", .id = 2});
    CHECK(q.fully_visible());
    q.update();
    q.advance(); // whole already: ends
    CHECK(!q.showing() && q.waiting() == 1);
    updates(q, 9);
    CHECK(!q.showing());
    q.update();
    CHECK(q.id() == 2);
}

NNH_TEST(queries_change_at_once) {
    start();
    DialogueQueue q = make(simple());
    CHECK(q.idle() && q.id() == 0 && q.elapsed() == 0 && q.total() == 0 && q.visible_chars() == 0 && !q.just_started());
    q.say({.text = "abc", .speaker = "Ada", .id = 4});
    CHECK(!q.idle() && q.showing() && q.id() == 4 && std::strcmp(q.speaker(), "Ada") == 0 && q.visible_chars() >= 1);
    q.clear();
    CHECK(q.idle() && !q.showing() && q.waiting() == 0 && std::strcmp(q.speaker(), "") == 0);
    q.say({.text = "again", .id = 5}); // no breath after clear: at once
    CHECK(q.id() == 5);
    DialogueQueue empty;
    CHECK(empty.idle() && !empty.showing() && empty.waiting() == 0 && std::strcmp(empty.text(), "") == 0);
    empty.update();
    empty.advance();
    empty.clear();
}

NNH_TEST(refresh_resolves_again) {
    start();
    DialogueDesc d = simple();
    d.resolver = &resolve;
    DialogueQueue q = make(d);
    g_words[0] = "hello";
    q.say({.text = DialogueText::name("greeting"), .id = 1});
    updates(q, 5);
    g_words[0] = "bonjour!";
    CHECK(std::strcmp(q.text(), "hello") == 0);
    q.refresh();
    CHECK(std::strcmp(q.text(), "bonjour!") == 0 && q.text_chars() == 8 && q.elapsed() == 5);
}

NNH_TEST(misuse_asserts_or_is_ignored) {
    start();
    const bool asserted = crashes([] {
        DialogueQueue empty;
        empty.say({.text = "x"});
    });
    CHECK(asserted == nnh::build::kAssertsEnabled);
    start();
    DialogueDesc d;
    d.capacity = 0;
    CHECK(!DialogueQueue::create(d).ok());
    d = {};
    d.text_bytes = -1;
    CHECK(!DialogueQueue::create(d).ok());
    d = {};
    d.pace = nnh::RevealPace::Fixed;
    d.chars_per_frame = 0.0f;
    CHECK(!DialogueQueue::create(d).ok());
    d = {};
    d.breath = nnh::Duration{-1};
    CHECK(!DialogueQueue::create(d).ok());
}
