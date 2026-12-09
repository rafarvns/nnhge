# Audio for speech and mixing (spec 035, part A): every test of the spec in one block. Included by tests/CMakeLists.txt.

target_sources(nnh_tests PRIVATE
    audio/test_ramp.cpp
    audio/test_duck.cpp
    audio/test_duck_rules.cpp
    audio/test_groups.cpp
    audio/test_voice_fade.cpp
    audio/test_voice_position.cpp
    audio/test_channel.cpp
    audio/test_music_memory.cpp
    audio/test_sound_facts.cpp
    audio/test_audio_misuse.cpp
    audio/test_mixer_alloc.cpp
    fuzz/test_fuzz_sound_facts.cpp)

# The sound-facts fuzz target (AC-7): a mini-fuzz above, libFuzzer on the build VM (clang).
target_sources(nnh_fuzz_targets PRIVATE fuzz/fuzz_sound_facts.cpp)
if(NNH_BUILD_FUZZERS)
    add_executable(fuzz_sound_facts fuzz/libfuzzer_sound_facts.cpp)
    target_link_libraries(fuzz_sound_facts PRIVATE nnh_fuzz_targets)
    target_compile_options(fuzz_sound_facts PRIVATE -fsanitize=fuzzer,address)
    target_link_options(fuzz_sound_facts PRIVATE -fsanitize=fuzzer,address)
endif()
