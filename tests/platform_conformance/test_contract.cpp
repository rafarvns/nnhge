// Platform contract conformance (docs/architecture/platforms.md).
// Uses only nnh/platform/*.hpp, so the same file is linked against every platform library:
// nnh_conformance_fake and nnh_conformance_pc (headless) in CI; on 3DS through an example later.

#include "nnh/platform/app.hpp"
#include "nnh/platform/assets.hpp"
#include "nnh/platform/audio.hpp"
#include "nnh/platform/fs.hpp"
#include "nnh/platform/input.hpp"
#include "nnh/platform/reload.hpp"
#include "nnh/platform/log.hpp"
#include "nnh/platform/remote.hpp"
#include "nnh/platform/system.hpp"
#include "nnh/platform/time.hpp"
#include "nnh/platform/video.hpp"
#include "test.hpp"

#include <cstring>

namespace platform = nnh::platform;

namespace {

nnh::AppConfig config() {
    nnh::AppConfig c;
    c.title = "conformance";
    c.pc_window_scale = 1;
    return c;
}

} // namespace

NNH_TEST(init_succeeds_and_shutdown_allows_init_again) {
    CHECK(platform::init(config()));
    platform::shutdown();
    CHECK(platform::init(config()));
    platform::shutdown();
}

NNH_TEST(poll_events_keeps_running_after_init) {
    CHECK(platform::init(config()));
    CHECK(platform::poll_events());
    platform::shutdown();
}

NNH_TEST(frames_can_begin_draw_and_end_repeatedly) {
    CHECK(platform::init(config()));
    for (int i = 0; i < 3; ++i) {
        CHECK(platform::poll_events());
        platform::begin_frame(nnh::colors::black, nnh::colors::gray);
        platform::DrawItem2D far_away;
        far_away.kind = platform::DrawItem2D::Kind::FillRect;
        far_away.x = 500; // outside the screen: clipped
        far_away.y = 500;
        far_away.w = 10;
        far_away.h = 10;
        platform::draw_2d(nnh::Screen::Bottom, &far_away, 1);
        platform::end_frame();
    }
    platform::shutdown();
}

NNH_TEST(texture_create_rejects_data_it_cannot_decode) {
    CHECK(platform::init(config()));
    const unsigned char garbage[] = {1, 2, 3, 4, 5, 6, 7, 8};
    platform::TextureInfo info;
    CHECK(!platform::texture_create(garbage, sizeof garbage, info));
    CHECK(info.handle == 0);
    platform::shutdown();
}

NNH_TEST(texture_create_rgba_accepts_pixels) {
    CHECK(platform::init(config()));
    static unsigned char pixels[16 * 8 * 4];
    for (unsigned i = 0; i < sizeof pixels; ++i) pixels[i] = static_cast<unsigned char>(i);
    platform::TextureInfo info;
    CHECK(platform::texture_create_rgba(pixels, 16, 8, info));
    CHECK(info.handle != 0 && info.width == 16 && info.height == 8 && info.bytes >= 16u * 8u * 4u);
    platform::texture_destroy(info.handle);
    platform::shutdown();
}

NNH_TEST(texture_create_alpha_accepts_coverage) {
    CHECK(platform::init(config()));
    static unsigned char coverage[1024 * 1024];
    for (unsigned i = 0; i < sizeof coverage; ++i) coverage[i] = static_cast<unsigned char>((i % 16) * 17);
    for (int side = 8; side <= 1024; side *= 2) {
        const int h = side >= 16 ? side / 2 : side;
        platform::TextureInfo info;
        CHECK(platform::texture_create_alpha(coverage, side, h, info));
        CHECK(info.handle != 0 && info.width == side && info.height == h);
        CHECK(info.bytes == static_cast<std::size_t>(side) * static_cast<std::size_t>(h));
        if (side == 8) { // a frame drawing a sprite of it
            CHECK(platform::poll_events());
            platform::begin_frame(nnh::colors::black, nnh::colors::black);
            platform::DrawItem2D glyph;
            glyph.texture = info.handle;
            glyph.region = {0, 0, 8, 8};
            glyph.x = 10;
            glyph.y = 10;
            glyph.w = 8;
            glyph.h = 8;
            glyph.color = nnh::colors::red;
            platform::draw_2d(nnh::Screen::Top, &glyph, 1);
            platform::end_frame();
            platform::finish_frames();
        }
        platform::texture_destroy(info.handle);
    }
    platform::shutdown();
}

NNH_TEST(system_language_is_a_well_formed_tag_and_stable) {
    CHECK(platform::init(config()));
    const char* first = platform::system_language();
    CHECK(first != nullptr);
    const std::size_t n = first != nullptr ? std::strlen(first) : 0;
    CHECK(n >= 2 && n <= 15);
    CHECK(n >= 2 && first[0] >= 'a' && first[0] <= 'z' && first[1] >= 'a' && first[1] <= 'z');
    for (std::size_t i = 0; i < n; ++i) {
        const char c = first[i];
        CHECK((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-');
    }
    const char* again = platform::system_language();
    CHECK(again != nullptr && first != nullptr && std::strcmp(first, again) == 0);
    platform::shutdown();
}

NNH_TEST(draw_2d_accepts_empty_and_shape_passes) {
    CHECK(platform::init(config()));
    CHECK(platform::poll_events());
    platform::begin_frame(nnh::colors::black, nnh::colors::black);
    platform::draw_2d(nnh::Screen::Top, nullptr, 0);
    platform::DrawItem2D shapes[3];
    shapes[0].kind = platform::DrawItem2D::Kind::FillRect;
    shapes[1].kind = platform::DrawItem2D::Kind::RectOutline;
    shapes[2].kind = platform::DrawItem2D::Kind::Line;
    for (auto& s : shapes) {
        s.x = 10;
        s.y = 10;
        s.w = 20;
        s.h = 20;
        s.color = nnh::colors::red;
    }
    platform::draw_2d(nnh::Screen::Bottom, shapes, 3);
    platform::end_frame();
    platform::shutdown();
}

NNH_TEST(draw_tiles_accepts_empty_and_every_orientation_between_2d_passes) {
    CHECK(platform::init(config()));
    static unsigned char pixels[16 * 16 * 4];
    for (unsigned i = 0; i < sizeof pixels; ++i)
        pixels[i] = static_cast<unsigned char>(i * 7);
    platform::TextureInfo info;
    CHECK(platform::texture_create_rgba(pixels, 16, 16, info));
    CHECK(platform::poll_events());
    platform::begin_frame(nnh::colors::black, nnh::colors::black);
    platform::TileBatch2D batch;
    batch.texture = info.handle;
    batch.tile_w = 8;
    batch.tile_h = 8;
    platform::draw_tiles(nnh::Screen::Top, batch); // no quads
    platform::TileQuad2D quads[9];
    for (int i = 0; i < 8; ++i) {
        quads[i] = {static_cast<std::int16_t>(i * 8), 0, 8, 8, static_cast<std::uint8_t>(i)};
    }
    quads[8] = {-4, 236, 0, 0, 0}; // partly outside the screen: clipped
    batch.quads = quads;
    batch.count = 9;
    batch.color = nnh::rgba(255, 255, 255, 128);
    platform::draw_2d(nnh::Screen::Bottom, nullptr, 0);
    platform::draw_tiles(nnh::Screen::Bottom, batch);
    platform::draw_tiles(nnh::Screen::Top, batch);
    platform::end_frame();
    platform::texture_destroy(info.handle);
    platform::shutdown();
}

NNH_TEST(a_missing_asset_cannot_be_read_and_unmount_is_safe) {
    CHECK(platform::init(config()));
    const bool mounted = platform::assets_mount(); // the tests have no assets folder: usually false
    std::size_t size = 123;
    char buffer[8];
    std::size_t read = 99;
    CHECK(!platform::asset_size("definitely/missing.bin", size));
    CHECK(!platform::asset_read("definitely/missing.bin", buffer, sizeof buffer, read));
    CHECK(read == 0);
    platform::assets_unmount();
    (void)mounted;
    platform::shutdown();
}

NNH_TEST(audio_either_plays_voices_or_says_why_not) {
    CHECK(platform::init(config()));
    if (!platform::audio_init(4)) {
        // No output (no device, stub, missing firmware): a reason, and shutdown is still safe.
        CHECK(platform::last_error()[0] != '\0');
        platform::audio_shutdown();
        platform::shutdown();
        return;
    }
    platform::SampleInfo info;
    CHECK(platform::sample_create(64, 2, info));
    CHECK(info.handle != 0 && info.frames != nullptr && info.bytes >= 64 * 2 * 2);
    for (int i = 0; i < 128; ++i) info.frames[i] = 0;
    platform::sample_ready(info.handle);
    CHECK(!platform::voice_playing(0));
    platform::voice_start(0, info.handle, 64, 2, true, {0.0f, 0.0f, 32000.0f}); // silent, looping
    CHECK(platform::voice_playing(0));
    CHECK(platform::voice_position(0) < 64); // inside the sample (spec 035), wherever the output is
    platform::voice_update(0, {0.0f, 0.0f, 16000.0f});
    platform::voice_pause(0, true);
    CHECK(platform::voice_playing(0)); // paused is still playing
    platform::voice_stop(0);
    CHECK(!platform::voice_playing(0) && platform::voice_position(0) == 0);
    platform::sample_destroy(info.handle);
    // A stream: buffers to fill, queued in order, dropped by stop.
    platform::stream_start(0, 2, {0.0f, 0.0f, 32000.0f});
    std::uint32_t capacity = 0;
    std::int16_t* buffer = platform::stream_buffer(0, capacity);
    CHECK(buffer != nullptr && capacity == platform::kStreamBufferFrames);
    if (buffer != nullptr) {
        for (std::uint32_t i = 0; i < 2 * capacity; ++i) buffer[i] = 0;
        platform::stream_submit(0, capacity);
        CHECK(platform::stream_queued(0) <= capacity);
    }
    platform::stream_pause(0, true);
    platform::stream_stop(0);
    CHECK(platform::stream_queued(0) == 0);
    platform::audio_shutdown();
    platform::shutdown();
}

NNH_TEST(audio_stream_buffer_stays_core_s_until_it_is_submitted) {
    // D74: core fills a stream buffer over several frames; the platform leaves it alone until stream_submit(),
    // stream_stop() or stream_start().
    CHECK(platform::init(config()));
    if (!platform::audio_init(4)) {
        platform::audio_shutdown();
        platform::shutdown();
        return;
    }
    const platform::VoiceParams params{0.0f, 0.0f, 32000.0f};
    platform::stream_start(0, 2, params);
    platform::stream_pause(0, true); // nothing plays: what is queued stays queued
    std::uint32_t capacity = 0;
    std::int16_t* buffer = platform::stream_buffer(0, capacity);
    CHECK(buffer != nullptr && capacity == platform::kStreamBufferFrames);
    if (buffer != nullptr) {
        for (std::uint32_t i = 0; i < 2 * capacity; ++i) buffer[i] = static_cast<std::int16_t>(i * 7 % 3001 - 1500);
        const std::uint32_t before = platform::stream_queued(0);
        for (int k = 0; k < 4; ++k) { // frames go by with the buffer in progress
            (void)platform::stream_queued(0);
            platform::stream_update(0, params);
            platform::stream_pause(0, k % 2 == 0);
        }
        platform::stream_pause(0, true);
        bool intact = true;
        for (std::uint32_t i = 0; i < 2 * capacity; ++i) {
            intact = intact && buffer[i] == static_cast<std::int16_t>(i * 7 % 3001 - 1500);
        }
        CHECK(intact);
        platform::stream_submit(0, capacity);
        CHECK(platform::stream_queued(0) > before);
    }
    // Stopped with a buffer held, then started again: a buffer is handed out as usual.
    CHECK(platform::stream_buffer(0, capacity) != nullptr);
    platform::stream_stop(0);
    platform::stream_start(0, 2, params);
    std::int16_t* again = platform::stream_buffer(0, capacity);
    CHECK(again != nullptr && capacity == platform::kStreamBufferFrames);
    if (again != nullptr) {
        for (std::uint32_t i = 0; i < 2 * capacity; ++i) again[i] = 0;
        platform::stream_submit(0, capacity);
    }
    platform::stream_stop(0);
    CHECK(platform::stream_queued(0) == 0);
    platform::audio_shutdown();
    platform::shutdown();
}

NNH_TEST(a_missing_asset_cannot_be_opened_as_a_stream) {
    CHECK(platform::init(config()));
    (void)platform::assets_mount();
    platform::AssetStream stream = 123;
    CHECK(!platform::asset_open("definitely/missing.ogg", stream));
    platform::asset_close(0); // closing "none" is safe
    platform::assets_unmount();
    platform::shutdown();
}

// D75: a stream hinted to read ahead reads exactly what a plain stream of the same file reads, for reads that go on,
// seek, cross a loop and pass the file's end (the fake reads ahead; the PC declines the hint: the same bytes either way).
NNH_TEST(an_asset_stream_reads_the_same_bytes_with_read_ahead) {
    const char* path = "read_ahead_conformance.bin";
    constexpr std::size_t kSize = 9000;
    static unsigned char bytes[kSize];
    for (std::size_t i = 0; i < kSize; ++i) bytes[i] = static_cast<unsigned char>((i * 131u) ^ (i >> 6));
    const platform::FsChunk chunk{bytes, kSize};
    CHECK(platform::fs_write(path, &chunk, 1));
    platform::AssetStream plain = 0, ahead = 0;
    CHECK(platform::reload_stream_open(path, plain) && platform::reload_stream_open(path, ahead));
    if (plain == 0 || ahead == 0) return;
    alignas(16) static unsigned char memory[4096]; // two chunks of 2 KB: reads both shorter and longer than them
    const platform::ReadAheadPlan loop{.end = 8000, .restart = 1000};
    const bool accepted = platform::asset_read_ahead(ahead, memory, sizeof memory, loop);
    const platform::ReadAheadCounts before = platform::asset_read_ahead_counts();
    static unsigned char a[4096], b[4096];
    std::uint32_t state = 42;
    std::uint64_t at = 0;
    bool same = true;
    for (int n = 0; n < 600; ++n) {
        state = state * 1664525u + 1013904223u;
        if (state % 7 == 0) at = (state >> 8) % kSize;          // a seek
        if (at >= loop.end && state % 3 != 0) at = loop.restart; // mostly a loop's wrap
        if (at >= kSize) at = 0;
        const std::size_t size = 1 + (state >> 12) % (state % 5 == 0 ? 4000u : 1500u);
        std::size_t read_a = 0, read_b = 0;
        const bool ok_a = platform::asset_read_at(plain, at, a, size, read_a);
        const bool ok_b = platform::asset_read_at(ahead, at, b, size, read_b);
        same = same && ok_a == ok_b && read_a == read_b && std::memcmp(a, b, read_a) == 0;
        at += read_a;
    }
    CHECK(same);
    if (accepted) CHECK(platform::asset_read_ahead_counts().hits > before.hits);
    platform::asset_close(ahead); // stops reading ahead before `memory` may go
    platform::asset_close(plain);
    CHECK(platform::fs_remove(path));
}

NNH_TEST(idle_input_is_zero) {
    CHECK(platform::init(config()));
    CHECK(platform::poll_events());
    platform::InputSample sample;
    sample.buttons = ~0u; // read_input must overwrite everything
    sample.circle_x = sample.cstick_y = 5.0f;
    sample.touching = true;
    platform::read_input(sample);
    CHECK(sample.buttons == 0);
    CHECK(sample.circle_x == 0.0f && sample.circle_y == 0.0f && sample.cstick_x == 0.0f && sample.cstick_y == 0.0f);
    CHECK(!sample.touching);
    platform::shutdown();
}

NNH_TEST(clock_never_goes_backwards) {
    CHECK(platform::init(config()));
    std::int64_t previous = platform::ticks_ns();
    for (int i = 0; i < 1000; ++i) {
        const std::int64_t now = platform::ticks_ns();
        CHECK(now >= previous);
        previous = now;
    }
    platform::shutdown();
}

NNH_TEST(console_accepts_lines_of_every_level) {
    for (int l = 0; l <= static_cast<int>(nnh::LogLevel::Fatal); ++l) {
        platform::log_console(static_cast<nnh::LogLevel>(l), "[f0        0.000s] I test   conformance line");
    }
}

NNH_TEST(remote_without_a_connection_reads_nothing_and_sends_nothing) {
    // Conformance runs without nnh: no connection, so the remote never reads, sends or keeps a buffer.
    CHECK(platform::init(config()));
    unsigned char buffer[16];
    CHECK(platform::remote_receive(buffer, sizeof buffer) == -1);
    CHECK(!platform::remote_send(buffer, sizeof buffer));
    platform::remote_capture_release(); // nothing to release: safe
    platform::shutdown();
}

NNH_TEST(remote_capture_is_refused_while_a_frame_is_being_drawn) {
    // A screenshot is "what the frame that just ended drew": core asks only after end_frame().
    CHECK(platform::init(config()));
    CHECK(platform::poll_events());
    platform::begin_frame(nnh::colors::black, nnh::colors::black);
    platform::ScreenPixels pixels;
    CHECK(!platform::remote_capture(nnh::Screen::Top, pixels));
    CHECK(platform::last_error()[0] != '\0');
    platform::end_frame();
    platform::remote_capture_release();
    platform::shutdown();
}

NNH_TEST(last_error_is_never_null) {
    CHECK(platform::last_error() != nullptr);
}

