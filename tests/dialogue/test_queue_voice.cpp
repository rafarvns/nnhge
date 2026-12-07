// A queue's voice (spec 036 FR-3, FR-6, AC-3): the clip plays on the line's first frame and sets its time (90 frames +
// a 20-frame tail = 110), stops on cut, advance and clear, pauses with the queue; the same frames without audio output;
// the group, volume and priority settings; a queue without clips needs no sound.

#include "dialogue_fixture.hpp"

using namespace dialogue_test;
using nnh::DialogueQueue;

namespace {

/// Fake voices playing (and how many of them paused).
int playing(int* paused = nullptr) {
    int n = 0, p = 0;
    for (const auto& v : fake::state().voices) {
        n += v.playing ? 1 : 0;
        p += v.playing && v.paused ? 1 : 0;
    }
    if (paused != nullptr) *paused = p;
    return n;
}

/// Frames until the line with id `id` ends (the queue is updated with nnh frames between).
int frames_shown(DialogueQueue& q, std::uint32_t id) {
    int n = 0;
    while (q.id() == id && n < 1000) {
        q.update();
        frame();
        ++n;
    }
    return n;
}

} // namespace

NNH_TEST(voice_plays_on_first_frame) {
    Voices v = start();
    DialogueQueue q = make(simple());
    CHECK(playing() == 0);
    q.say({.text = "Shield at forty percent.", .voice = &v.ninety, .id = 1});
    CHECK(q.total() == 110 && playing() == 1);
    CHECK(frames_shown(q, 1) == 110);
}

NNH_TEST(voice_stops_on_cut_advance_clear) {
    Voices v = start();
    DialogueQueue q = make(simple());
    q.say({.text = "a", .voice = &v.ninety, .id = 1});
    q.update();
    q.cut({.text = "b", .voice = &v.thirty, .id = 2});
    frame();
    CHECK(playing() == 1 && q.total() == 50); // the cut line's voice only
    q.cut({.text = "c", .id = 3});            // no voice: silence
    frame();
    CHECK(playing() == 0);
    q.clear(); // no breath after a clear
    q.say({.text = "d", .voice = &v.thirty, .id = 4, .show_whole = true});
    updates(q, 30);
    CHECK(q.id() == 4 && playing() == 1);
    q.advance(); // shown whole: ends, and its voice stops
    frame();
    CHECK(playing() == 0);
    q.say({.text = "e", .voice = &v.ninety, .id = 5});
    updates(q, 10);
    CHECK(q.id() == 5 && playing() == 1);
    q.clear();
    frame();
    CHECK(playing() == 0);
}

NNH_TEST(voice_pauses_with_queue) {
    Voices v = start();
    DialogueQueue q = make(simple());
    q.say({.text = "a", .voice = &v.ninety, .id = 1});
    updates(q, 5);
    q.set_paused(true);
    int paused = 0;
    CHECK(playing(&paused) == 1 && paused == 1 && q.paused());
    for (int i = 0; i < 100; ++i) {
        q.update();
        frame();
    }
    CHECK(q.elapsed() == 5 && q.visible_chars() == 1);
    q.set_paused(false);
    CHECK(playing(&paused) == 1 && paused == 0);
    q.update();
    CHECK(q.elapsed() == 6);
}

NNH_TEST(same_frames_without_audio_output) {
    for (bool output : {true, false}) {
        Voices v = start(output);
        DialogueQueue q = make(simple());
        q.say({.text = "one", .voice = &v.ninety, .id = 1});
        q.say({.text = "two", .id = 2});
        q.say({.text = "three", .voice = &v.thirty, .id = 3});
        int started[3] = {-1, -1, -1};
        for (int f = 0; f < 400; ++f) {
            if (q.just_started() && q.id() >= 1 && q.id() <= 3) started[q.id() - 1] = f;
            q.update();
            frame();
        }
        // 110, a breath of 10, 60, a breath, 50
        CHECK(started[0] == 0 && started[1] == 120 && started[2] == 190);
        CHECK(q.idle());
    }
}

NNH_TEST(voice_group_volume_priority) {
    Voices v = start();
    nnh::DialogueDesc d = simple();
    d.voice_group = nnh::AudioGroup::Interface;
    d.voice_volume = 0.5f;
    d.voice_priority = 7;
    DialogueQueue q = make(d);
    nnh::audio::set_volume(nnh::AudioGroup::Interface, 0.5f);
    q.say({.text = "a", .voice = &v.ninety, .id = 1});
    const fake::FakeVoice* voice = nullptr;
    for (const auto& fv : fake::state().voices) {
        if (fv.playing) voice = &fv;
    }
    CHECK(voice != nullptr && voice->params.gain_left > 0.24f && voice->params.gain_left < 0.26f); // 0.5 × 0.5
    nnh::audio::set_paused(nnh::AudioGroup::Interface, true); // the queue's voice is in its group
    frame();
    CHECK(voice != nullptr && voice->paused);
}

NNH_TEST(no_clip_needs_no_sound) {
    nnh::shutdown();
    fake::reset();
    fake::set_audio_available(false);
    CHECK(nnh::init());
    DialogueQueue q = make(simple());
    q.say({.text = "no voice", .id = 1});
    updates(q, 60);
    CHECK(q.idle());
    nnh::Sound empty;
    q.clear(); // the breath after line 1: gone
    q.say({.text = "an empty sound", .voice = &empty, .id = 2}); // not loaded: timed from its text
    CHECK(q.total() == 60);
}
