// No allocation (spec 036 FR-17, AC-7): 600 frames of lines with and without voices, cuts, advances, clears, a bound-free
// cinematic mode with its controls and the subtitle call operator new 0 times and leave nnh::mem's allocations where
// they were after create().

#include "alloc_counter.hpp"
#include "dialogue_fixture.hpp"
#include "nnh/memory.hpp"

using namespace dialogue_test;

NNH_TEST(dialogue_makes_no_allocation) {
    Voices v = start();
    nnh::DialogueDesc d = simple();
    d.publish = true;
    nnh::DialogueQueue q = make(d);
    nnh::Cinematic mode;
    q.say({.text = "warm up", .voice = &v.thirty, .id = 1}); // the first channel play registers the mixer step
    frame();
    q.clear();
    frame();
    const std::uint64_t news = alloc_counter::news();
    const int live = nnh::mem::live_allocations();
    const char* lines[] = {"Shield at forty percent.", "Two contacts, bearing two seven zero.", "Hold your fire."};
    for (int f = 0; f < 600; ++f) {
        if (f % 45 == 0) q.say({.text = lines[f % 3], .speaker = "Radio", .voice = f % 90 == 0 ? &v.ninety : nullptr,
                                .id = static_cast<std::uint32_t>(f)});
        if (f % 130 == 0) q.cut({.text = nnh::DialogueText::borrow("Urgent!"), .voice = &v.thirty, .id = 999});
        if (f % 37 == 0) q.advance();
        if (f % 250 == 249) q.clear();
        if (f == 100) mode.begin({.frames_in = 10, .queue = &q});
        if (f == 400) mode.end();
        fake::set_held_buttons(f % 20 < 2 ? static_cast<std::uint32_t>(nnh::Button::A) : 0u);
        frame();
        q.update();
        mode.update();
        mode.draw();
        nnh::dialogue::draw_subtitle(nnh::Screen::Bottom, {8, 180, 304, 52}, q);
    }
    CHECK(alloc_counter::news() == news);
    CHECK(nnh::mem::live_allocations() == live);
    nnh::shutdown();
}
