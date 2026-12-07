#pragma once
// The bodies of spec 035's acceptance tests that run twice: with audio output (in their own test files) and without it
// (test_audio_misuse.cpp, AC-8). Each takes `output`: whether the fake platform has audio output.

namespace mixer_bodies {

void duck_reads_level_on_frame_12(bool output);        // test_duck.cpp, AC-1
void rules_two_lines_never_raise_music(bool output);   // test_duck_rules.cpp, AC-2
void rules_paused_voice_releases(bool output);         // test_duck_rules.cpp, AC-2
void fade_out_runs_during_transition_out(bool output); // test_voice_fade.cpp, AC-3
void fade_and_duck_hold_under_dev_pause(bool output);  // test_voice_fade.cpp, AC-3
void groups_effects_paused_others_play(bool output);   // test_groups.cpp, AC-4
void channel_three_plays(bool output);                 // test_channel.cpp, AC-5
void channel_position_holds_while_paused(bool output); // test_channel.cpp, AC-5
void channel_cut_fade(bool output);                    // test_channel.cpp, AC-5

} // namespace mixer_bodies
