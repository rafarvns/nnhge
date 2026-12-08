// Textures made and changed in code (spec 039 FR-13 – FR-15, AC-8; D69): create_texture's size rule, table and memory,
// update_texture's exact pixels, pitch, checks and stats, and the GPU wait of an update between two frames — on the fake
// platform, whose texture copies and update log show what reached it.

#include <cstdint>
#include <cstring>

#include "gfx_fixture.hpp"
#include "nnh/build.hpp"
#include "nnh/memory.hpp"
#include "nnh/platform_fake.hpp"
#include "nnh/texture_pixels.hpp"
#include "test.hpp"

#include "crash/crash_internal.hpp"
#include "nnh/scene.hpp"

namespace nnh {
NNH_MEM_TAG_EXTERN(textures);
} // namespace nnh

namespace fake = nnh::platform_fake;

namespace {

/// A recognisable pattern: pixel (x, y) = {x, y, seed, 255}.
void pattern(std::uint8_t* rgba, int w, int h, std::uint8_t seed) {
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            std::uint8_t* p = rgba + (y * w + x) * 4;
            p[0] = static_cast<std::uint8_t>(x), p[1] = static_cast<std::uint8_t>(y), p[2] = seed, p[3] = 255;
        }
}

nnh::platform::TextureHandle newest_rgba() {
    return fake::state().last_rgba_texture; // create_texture's texture is the newest RGBA texture
}

nnh::Texture make(int w, int h, const void* px = nullptr) {
    auto t = nnh::create_texture(w, h, px);
    CHECK(t.ok());
    return t ? static_cast<nnh::Texture&&>(t.value()) : nnh::Texture{};
}

bool crashes(void (*fn)()) {
    nnh::detail::crash_install();
    return fake::run_expecting_crash(fn);
}

nnh::Texture g_misuse; // the textures the misuse cases reach (captureless lambdas)
std::uint8_t g_pixels[64 * 4];

} // namespace

NNH_TEST(create_16x16_passes_pixels) {
    gfx_test::restart();
    static std::uint8_t px[16 * 16 * 4];
    pattern(px, 16, 16, 7);
    nnh::Texture t = make(16, 16, px);
    CHECK(t.valid() && t.width() == 16 && t.height() == 16);
    int w = 0, h = 0;
    const std::uint8_t* kept = fake::rgba_texture_pixels(newest_rgba(), w, h);
    CHECK(kept != nullptr && w == 16 && h == 16);
    CHECK(kept != nullptr && std::memcmp(kept, px, sizeof px) == 0);
}

NNH_TEST(null_pixels_transparent) {
    gfx_test::restart();
    nnh::Texture t = make(8, 32);
    int w = 0, h = 0;
    const std::uint8_t* kept = fake::rgba_texture_pixels(newest_rgba(), w, h);
    CHECK(kept != nullptr && w == 8 && h == 32);
    bool zero = kept != nullptr;
    for (int i = 0; zero && i < 8 * 32 * 4; ++i) zero = kept[i] == 0;
    CHECK(zero);
    CHECK(nnh::mem::live_allocations() >= 0); // the transient zeroed buffer was given back (counted below)
}

NNH_TEST(bad_size_invalid_argument) {
    gfx_test::restart();
    const int live = fake::state().live_textures;
    auto a = nnh::create_texture(12, 16);
    auto b = nnh::create_texture(2048, 8);
    auto c = nnh::create_texture(0, 8);
    CHECK(!a.ok() && a.error().code == nnh::ErrorCode::InvalidArgument);
    CHECK(!b.ok() && b.error().code == nnh::ErrorCode::InvalidArgument);
    CHECK(!c.ok() && c.error().code == nnh::ErrorCode::InvalidArgument);
    CHECK(fake::state().live_textures == live);
}

NNH_TEST(table_full_limit_reached) {
    nnh::AppConfig config;
    config.gfx.max_textures = 4;
    gfx_test::restart(config);
    nnh::Texture t[4];
    for (nnh::Texture& each : t) each = make(8, 8);
    const int live = fake::state().live_textures;
    auto one_more = nnh::create_texture(8, 8);
    CHECK(!one_more.ok() && one_more.error().code == nnh::ErrorCode::LimitReached);
    CHECK(fake::state().live_textures == live); // the platform's texture was destroyed again
}

NNH_TEST(before_init_unsupported) {
    nnh::shutdown();
    fake::reset();
    auto t = nnh::create_texture(8, 8);
    CHECK(!t.ok() && t.error().code == nnh::ErrorCode::Unsupported);
}

NNH_TEST(counts_in_textures_tag) {
    gfx_test::restart();
    const std::size_t before = nnh::mem::tag_stats(nnh::NNH_MEM_TAG_REF(textures)).bytes;
    const int allocations = nnh::mem::live_allocations();
    {
        nnh::Texture t = make(32, 16);
        CHECK(nnh::mem::tag_stats(nnh::NNH_MEM_TAG_REF(textures)).bytes == before + 32 * 16 * 4);
        CHECK(nnh::mem::live_allocations() == allocations + 1); // its GPU memory: the zeroed buffer was given back
    }
    CHECK(nnh::mem::tag_stats(nnh::NNH_MEM_TAG_REF(textures)).bytes == before);
}

NNH_TEST(update_4x4_passes_exact_pixels) {
    gfx_test::restart();
    nnh::Texture t = make(16, 16);
    static std::uint8_t px[4 * 4 * 4];
    pattern(px, 4, 4, 9);
    CHECK(nnh::frame());
    nnh::update_texture(t, {5, 6, 4, 4}, px);
    const auto& s = fake::state();
    CHECK(s.texture_updates == 1);
    CHECK(s.last_update_texture == newest_rgba());
    CHECK(s.last_update_x == 5 && s.last_update_y == 6 && s.last_update_w == 4 && s.last_update_h == 4);
    int w = 0, h = 0;
    const std::uint8_t* kept = fake::rgba_texture_pixels(newest_rgba(), w, h);
    bool same = kept != nullptr;
    for (int y = 0; same && y < 16; ++y)
        for (int x = 0; same && x < 16; ++x) {
            const bool inside = x >= 5 && x < 9 && y >= 6 && y < 10;
            const std::uint8_t* k = kept + (y * 16 + x) * 4;
            const std::uint8_t* e = inside ? px + ((y - 6) * 4 + (x - 5)) * 4 : nullptr;
            same = inside ? std::memcmp(k, e, 4) == 0 : (k[0] | k[1] | k[2] | k[3]) == 0;
        }
    CHECK(same);
}

NNH_TEST(pitch_honoured) {
    gfx_test::restart();
    nnh::Texture t = make(8, 8);
    static std::uint8_t px[8 * 8 * 4];
    pattern(px, 8, 8, 3);
    CHECK(nnh::frame());
    nnh::update_texture(t, {0, 0, 2, 3}, px + (1 * 8 + 4) * 4, 8 * 4); // the 2 × 3 block at (4, 1) of an 8-wide image
    int w = 0, h = 0;
    const std::uint8_t* kept = fake::rgba_texture_pixels(newest_rgba(), w, h);
    CHECK(kept != nullptr && kept[0] == 4 && kept[1] == 1 && kept[4] == 5);
    CHECK(kept != nullptr && kept[(2 * 8 + 1) * 4 + 0] == 5 && kept[(2 * 8 + 1) * 4 + 1] == 3);
}

NNH_TEST(stats_count_pixels) {
    gfx_test::restart();
    nnh::Texture t = make(16, 8);
    const nnh::TexturePixelStats before = nnh::texture_pixel_stats();
    CHECK(nnh::frame());
    nnh::update_texture(t, {0, 0, 4, 4}, g_pixels);
    nnh::update_texture(t, {8, 0, 8, 2}, g_pixels);
    const nnh::TexturePixelStats after = nnh::texture_pixel_stats();
    CHECK(after.updates == before.updates + 2);
    CHECK(after.pixels == before.pixels + 32);
    CHECK(after.gpu_waits == before.gpu_waits);
}

NNH_TEST(update_inside_frame_no_wait) {
    gfx_test::restart();
    nnh::Texture t = make(8, 8);
    CHECK(nnh::frame());
    CHECK(nnh::frame()); // a frame was submitted: the GPU may draw it until this frame's begin
    const int waits = fake::state().finish_frames_calls;
    nnh::update_texture(t, {0, 0, 2, 2}, g_pixels);
    CHECK(fake::state().finish_frames_calls == waits);
    CHECK(fake::state().texture_updates_while_gpu_busy == 0);
}

namespace {
nnh::Texture* g_scene_texture = nullptr;
struct Writer : nnh::Scene {
    void on_exit() override {
        nnh::update_texture(*g_scene_texture, {0, 0, 2, 2}, g_pixels);
        nnh::update_texture(*g_scene_texture, {2, 2, 2, 2}, g_pixels);
    }
};
} // namespace

NNH_TEST(update_between_frames_waits_once) {
    gfx_test::restart();
    nnh::Texture t = make(8, 8);
    g_scene_texture = &t;
    static Writer writer;
    nnh::scenes::push(writer);
    CHECK(nnh::frame());
    CHECK(nnh::frame());
    nnh::scenes::pop(); // applied in the next frame(): after the frame is submitted, before the next begins
    const int waits = fake::state().finish_frames_calls;
    const nnh::TexturePixelStats before = nnh::texture_pixel_stats();
    CHECK(nnh::frame());
    CHECK(fake::state().finish_frames_calls == waits + 1); // two updates, one wait
    CHECK(nnh::texture_pixel_stats().gpu_waits == before.gpu_waits + 1);
    CHECK(fake::state().texture_updates_while_gpu_busy == 0);
    g_scene_texture = nullptr;
}

NNH_TEST(update_before_first_frame_no_wait) {
    gfx_test::restart();
    nnh::Texture t = make(8, 8);
    nnh::update_texture(t, {0, 0, 2, 2}, g_pixels);
    CHECK(fake::state().finish_frames_calls == 0);
    CHECK(fake::state().texture_updates == 1);
}

NNH_TEST(outside_rect_asserts) {
    gfx_test::restart();
    g_misuse = make(8, 8);
    CHECK(nnh::frame());
    CHECK(crashes([] { nnh::update_texture(g_misuse, {6, 0, 4, 2}, g_pixels); }) == nnh::build::kAssertsEnabled);
    gfx_test::restart();
    g_misuse = make(8, 8);
    CHECK(crashes([] { nnh::update_texture(g_misuse, {0, -1, 2, 2}, g_pixels); }) == nnh::build::kAssertsEnabled);
    gfx_test::restart();
    g_misuse = make(8, 8);
    CHECK(crashes([] { nnh::update_texture(g_misuse, {0, 0, 0, 2}, g_pixels); }) == nnh::build::kAssertsEnabled);
    CHECK(fake::state().texture_updates == 0);
    g_misuse.reset();
}

NNH_TEST(loaded_texture_asserts) {
    gfx_test::restart();
    g_misuse = gfx_test::load("tile");
    CHECK(crashes([] { nnh::update_texture(g_misuse, {0, 0, 2, 2}, g_pixels); }) == nnh::build::kAssertsEnabled);
    CHECK(fake::state().texture_updates == 0);
    g_misuse.reset();
}

NNH_TEST(stale_handle_asserts) {
    gfx_test::restart();
    g_misuse = make(8, 8);
    nnh::Texture copy_of_slot = static_cast<nnh::Texture&&>(g_misuse); // g_misuse is now empty
    CHECK(crashes([] { nnh::update_texture(g_misuse, {0, 0, 2, 2}, g_pixels); }) == nnh::build::kAssertsEnabled);
    gfx_test::restart(); // the old handle is stale after a restart
    CHECK(crashes([] {
              static nnh::Texture old;
              nnh::update_texture(old, {0, 0, 2, 2}, g_pixels);
          }) == nnh::build::kAssertsEnabled);
    CHECK(fake::state().texture_updates == 0);
}

NNH_TEST(null_pixels_asserts) {
    gfx_test::restart();
    g_misuse = make(8, 8);
    CHECK(crashes([] { nnh::update_texture(g_misuse, {0, 0, 2, 2}, nullptr); }) == nnh::build::kAssertsEnabled);
    gfx_test::restart();
    g_misuse = make(8, 8);
    CHECK(crashes([] { nnh::update_texture(g_misuse, {0, 0, 2, 2}, g_pixels, 4); }) == nnh::build::kAssertsEnabled);
    CHECK(fake::state().texture_updates == 0);
    g_misuse.reset();
}

NNH_TEST(fractional_rect_asserts) {
    gfx_test::restart();
    g_misuse = make(8, 8);
    CHECK(crashes([] { nnh::update_texture(g_misuse, {0.5f, 0, 2, 2}, g_pixels); }) == nnh::build::kAssertsEnabled);
    gfx_test::restart();
    g_misuse = make(8, 8);
    CHECK(crashes([] { nnh::update_texture(g_misuse, {0, 0, 2, 2.25f}, g_pixels); }) == nnh::build::kAssertsEnabled);
    gfx_test::restart(); // review 039: values no int holds are refused before any conversion
    g_misuse = make(8, 8);
    CHECK(crashes([] { nnh::update_texture(g_misuse, {3e9f, 0, 2, 2}, g_pixels); }) == nnh::build::kAssertsEnabled);
    CHECK(fake::state().texture_updates == 0);
    g_misuse.reset();
}

NNH_TEST(release_does_nothing_on_misuse) {
    if constexpr (nnh::build::kAssertsEnabled) return; // Release preset only: every misuse writes nothing
    gfx_test::restart();
    nnh::Texture t = make(8, 8);
    nnh::Texture loaded = gfx_test::load("tile");
    nnh::Texture empty;
    CHECK(nnh::frame());
    nnh::update_texture(t, {6, 0, 4, 2}, g_pixels);
    nnh::update_texture(t, {0.5f, 0, 2, 2}, g_pixels);
    nnh::update_texture(t, {0, 0, 2, 2}, nullptr);
    nnh::update_texture(loaded, {0, 0, 2, 2}, g_pixels);
    nnh::update_texture(empty, {0, 0, 2, 2}, g_pixels);
    CHECK(fake::state().texture_updates == 0);
    CHECK(nnh::texture_pixel_stats().updates == 0 || fake::state().texture_updates == 0);
}
