// A sound's facts without loading it (spec 035 FR-9, FR-10, FR-16, AC-7): every valid fixture's facts equal what
// load_sound reports; truncated and damaged files answer Corrupted; an unknown format Unsupported; the reader asks for a
// bounded part of the file; the path and bytes forms agree; the bytes form works without nnh::init(); the limit.

#include <cstdio>
#include <cstring>

#include "audio/audio_internal.hpp"
#include "audio/sound_facts.hpp"
#include "audio_test_util.hpp"
#include "nnh/audio.hpp"
#include "test.hpp"

namespace fake = nnh::platform_fake;
namespace audio = nnh::audio;
using nnh::ErrorCode;
using nnh::SoundInfo;

namespace {

std::uint8_t g_file[64 * 1024];

/// tests/data/<dir>/<name> into g_file. @return its size (0 on failure).
std::size_t fixture(const char* dir, const char* name) {
    char path[512];
    std::snprintf(path, sizeof path, "%s/%s/%s", NNH_TEST_DATA_DIR, dir, name);
    std::FILE* f = std::fopen(path, "rb");
    if (f == nullptr) return 0;
    const std::size_t size = std::fread(g_file, 1, sizeof g_file, f);
    std::fclose(f);
    return size < sizeof g_file ? size : 0;
}

/// A result's error code, or None when it succeeded (so a wrong success fails a CHECK instead of crashing the run).
ErrorCode code_of(const nnh::Result<SoundInfo>& r) { return r ? ErrorCode::None : r.error().code; }

/// A byte source over g_file that counts the bytes it was asked for.
struct Counting {
    std::size_t size = 0;
    std::size_t asked = 0;
};

std::size_t read_counting(void* context, std::uint64_t offset, void* out, std::size_t n) {
    auto* c = static_cast<Counting*>(context);
    if (offset >= c->size) return 0;
    const std::size_t k = n < c->size - offset ? n : static_cast<std::size_t>(c->size - offset);
    c->asked += k;
    std::memcpy(out, g_file + offset, k);
    return k;
}

struct Valid {
    const char* dir;
    const char* name;
    const char* asset; ///< where the test engine finds it
};
constexpr Valid kValid[] = {
    {"sounds", "ok_mono16.wav", "s/ok_mono16.wav"},
    {"sounds", "sweep_mono_22k.ogg", "s/sweep_mono_22k.ogg"},
    {"sounds", "sweep_stereo_32k_loop.ogg", "s/sweep_stereo_32k_loop.ogg"},
    {"audio", "big_list.wav", "s/big_list.wav"},
};

bool same(const SoundInfo& a, const SoundInfo& b) {
    return a.frames == b.frames && a.rate == b.rate && a.channels == b.channels && a.bytes == b.bytes &&
           a.seconds == b.seconds;
}

} // namespace

NNH_TEST(facts_equal_load_sound_for_every_fixture) {
    for (const Valid& v : kValid) {
        nnh::shutdown();
        fake::reset();
        const std::size_t size = fixture(v.dir, v.name);
        CHECK(size > 0);
        char index[64];
        std::snprintf(index, sizeof index, "%s\n", v.asset);
        fake::add_asset(".nnh_assets", index, std::strlen(index));
        fake::add_asset(v.asset, g_file, size);
        CHECK(nnh::init());
        char path[64];
        std::snprintf(path, sizeof path, "%.*s", static_cast<int>(std::strlen(v.asset) - 4), v.asset);
        auto facts = audio::sound_info(path);
        CHECK(facts.ok());
        auto sound = nnh::load_sound(path);
        CHECK(sound.ok());
        if (!facts || !sound) continue;
        const nnh::detail::SoundSlot& s = nnh::detail::audio_state().sounds[nnh::SoundAccess::slot(sound.value())];
        CHECK(facts.value().frames == s.frames && facts.value().rate == s.rate && facts.value().channels == s.channels);
        CHECK(facts.value().bytes == s.bytes && facts.value().fits());
        CHECK(facts.value().seconds == sound.value().duration());
        auto bytes = audio::sound_info(g_file, size);
        CHECK(bytes.ok() && same(bytes.value(), facts.value())); // the two forms agree
    }
    // An 8-bit stereo WAV made here: 16-bit bytes, not the file's.
    std::uint8_t wav[64 + 300 * 2];
    const std::size_t n = audio_test::make_wav(wav, 2, 8, 11025, 300, [](std::uint32_t i) { return int(i & 0xFF); });
    auto eight = audio::sound_info(wav, n);
    CHECK(eight.ok() && eight.value().frames == 300 && eight.value().channels == 2 && eight.value().bytes == 1200);
    nnh::shutdown();
}

NNH_TEST(facts_truncated_is_corrupted) {
    for (const char* name : {"truncated.wav", "truncated.ogg"}) {
        const std::size_t size = fixture("audio", name);
        CHECK(size > 0);
        CHECK(code_of(audio::sound_info(g_file, size)) == ErrorCode::Corrupted);
    }
    const std::size_t size = fixture("sounds", "sweep_stereo_32k_loop.ogg");
    for (std::size_t cut : {std::size_t{3}, std::size_t{20}, std::size_t{60}, size - 1}) {
        CHECK(audio::sound_info(g_file, cut).ok() == false);
    }
}

NNH_TEST(facts_bad_crc_is_corrupted) {
    for (const char* name : {"bad_crc_first.ogg", "bad_crc_last.ogg"}) {
        const std::size_t size = fixture("audio", name);
        CHECK(size > 0);
        CHECK(code_of(audio::sound_info(g_file, size)) == ErrorCode::Corrupted);
    }
}

NNH_TEST(facts_unknown_format_is_unsupported) {
    std::size_t size = fixture("audio", "unknown.bin");
    CHECK(size > 0 && code_of(audio::sound_info(g_file, size)) == ErrorCode::Unsupported);
    size = fixture("sounds", "bad_not_ogg.ogg");
    CHECK(code_of(audio::sound_info(g_file, size)) == ErrorCode::Unsupported);
    for (const char* name : {"bad_24bit.wav", "bad_3ch.wav", "bad_96k.wav"}) {
        size = fixture("sounds", name);
        CHECK(code_of(audio::sound_info(g_file, size)) == ErrorCode::Unsupported); // what load_sound refuses
    }
    CHECK(audio::sound_info(g_file, 0).error().code == ErrorCode::Unsupported);
    CHECK(audio::sound_info(nullptr, 5).error().code == ErrorCode::InvalidArgument);
}

NNH_TEST(facts_reads_a_bounded_part) {
    Counting c;
    c.size = fixture("audio", "big_list.wav");
    auto facts = nnh::detail::read_sound_facts({&c, c.size, read_counting});
    CHECK(facts.ok() && c.asked < 128); // the headers, not the 10 KB LIST chunk nor the samples
    c = Counting{};
    c.size = fixture("sounds", "sweep_mono_22k.ogg");
    facts = nnh::detail::read_sound_facts({&c, c.size, read_counting});
    CHECK(facts.ok() && c.asked < c.size / 2); // the first page and the last one (a 21 KB file)
}

NNH_TEST(sound_info_path_and_bytes_agree) {
    nnh::shutdown();
    fake::reset();
    std::uint8_t wav[64 + 1000 * 4];
    const std::size_t n = audio_test::make_wav(wav, 2, 16, 32000, 1000, [](std::uint32_t i) { return int(i); });
    static constexpr char kIndex[] = "voice/a.wav\n";
    fake::add_asset(".nnh_assets", kIndex, sizeof kIndex - 1);
    fake::add_asset("voice/a.wav", wav, n);
    CHECK(nnh::init());
    auto by_path = audio::sound_info("voice/a");
    auto by_bytes = audio::sound_info(wav, n);
    CHECK(by_path.ok() && by_bytes.ok() && same(by_path.value(), by_bytes.value()));
    CHECK(by_path.value().frames == 1000 && by_path.value().bytes == 4000 && by_path.value().seconds == 1000.0f / 32000.0f);
    CHECK(fake::state().open_asset_streams == 0); // closed again
    CHECK(audio::sound_info("voice/missing").error().code == ErrorCode::NotFound);
    CHECK(audio::sound_info("../x").error().code == ErrorCode::InvalidArgument);
    CHECK(audio::sound_info(static_cast<const char*>(nullptr)).error().code == ErrorCode::InvalidArgument);
    nnh::shutdown();
    CHECK(audio::sound_info("voice/a").error().code == ErrorCode::Unsupported);
}

NNH_TEST(sound_info_without_init) {
    nnh::shutdown();
    const std::size_t size = fixture("sounds", "sweep_stereo_32k_loop.ogg");
    auto facts = audio::sound_info(g_file, size); // a host test: no engine
    CHECK(facts.ok() && facts.value().channels == 2 && facts.value().rate == 32000);
}

NNH_TEST(sound_info_without_audio_output) {
    nnh::shutdown();
    fake::reset();
    fake::set_audio_available(false);
    const std::size_t size = fixture("sounds", "ok_mono16.wav");
    static constexpr char kIndex[] = "s/ok.wav\n";
    fake::add_asset(".nnh_assets", kIndex, sizeof kIndex - 1);
    fake::add_asset("s/ok.wav", g_file, size);
    CHECK(nnh::init({.audio = {.max_sounds = 1}}));
    auto loaded = nnh::load_sound("s/ok"); // the only sound slot is taken: facts need none
    CHECK(loaded.ok());
    auto facts = audio::sound_info("s/ok");
    CHECK(facts.ok() && facts.value().rate == 16000 && facts.value().channels == 1);
    nnh::shutdown();
}

NNH_TEST(sound_info_fits) {
    SoundInfo info;
    CHECK(!info.fits());
    info.bytes = nnh::kMaxSoundBytes;
    CHECK(info.fits());
    info.bytes = nnh::kMaxSoundBytes + 1;
    CHECK(!info.fits());
    static_assert(nnh::kMaxSoundBytes == 4u * 1024 * 1024);
}
