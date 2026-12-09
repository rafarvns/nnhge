// The fake platform's texture_update and texture_read_alpha (spec 039 FR-14, D69): the RGBA and coverage copies it keeps
// are rewritten row by row with the caller's pitch, each call is logged with its rectangle, and coverage reads back from
// the copy.

#include <cstdint>

#include "nnh/platform/video.hpp"
#include "nnh/platform_fake.hpp"
#include "test.hpp"

namespace fake = nnh::platform_fake;
namespace platform = nnh::platform;

NNH_TEST(fake_update_writes_copy_with_pitch) {
    fake::reset();
    std::uint8_t px[8 * 8 * 4] = {};
    platform::TextureInfo info;
    CHECK(platform::texture_create_rgba(px, 8, 8, info));
    std::uint8_t src[3 * 10 * 4] = {}; // 3 rows of 10 pixels; the update takes 2 × 3 of them
    for (int i = 0; i < 3 * 10 * 4; ++i) src[i] = static_cast<std::uint8_t>(i);
    platform::texture_update(info.handle, 5, 4, 2, 3, src, 10 * 4);
    int w = 0, h = 0;
    const std::uint8_t* kept = fake::rgba_texture_pixels(info.handle, w, h);
    CHECK(kept != nullptr && w == 8 && h == 8);
    if (kept == nullptr) return;
    CHECK(kept[(4 * 8 + 5) * 4 + 0] == 0 && kept[(4 * 8 + 6) * 4 + 3] == 7);
    CHECK(kept[(6 * 8 + 5) * 4 + 0] == 80 && kept[(6 * 8 + 6) * 4 + 3] == 87);
    CHECK(kept[(4 * 8 + 7) * 4 + 0] == 0 && kept[(3 * 8 + 5) * 4 + 0] == 0); // nothing outside
    platform::texture_destroy(info.handle);
}

NNH_TEST(fake_update_logs_rect) {
    fake::reset();
    std::uint8_t cov[16 * 16] = {};
    platform::TextureInfo info;
    CHECK(platform::texture_create_alpha(cov, 16, 16, info));
    const std::uint8_t row[4] = {17, 34, 255, 0};
    platform::texture_update(info.handle, 3, 9, 4, 1, row, 4);
    const auto& s = fake::state();
    CHECK(s.texture_updates == 1 && s.texture_update_pixels == 4);
    CHECK(s.last_update_texture == info.handle);
    CHECK(s.last_update_x == 3 && s.last_update_y == 9 && s.last_update_w == 4 && s.last_update_h == 1);
    CHECK(s.texture_updates_while_gpu_busy == 0);
    int w = 0, h = 0;
    const std::uint8_t* kept = fake::alpha_texture_coverage(info.handle, w, h);
    CHECK(kept != nullptr && kept[9 * 16 + 3] == 17 && kept[9 * 16 + 5] == 255 && kept[9 * 16 + 7] == 0);
    platform::texture_destroy(info.handle);
}

NNH_TEST(fake_read_alpha_returns_coverage) {
    fake::reset();
    std::uint8_t cov[8 * 8];
    for (int i = 0; i < 64; ++i) cov[i] = static_cast<std::uint8_t>((i % 16) * 17);
    platform::TextureInfo info;
    CHECK(platform::texture_create_alpha(cov, 8, 8, info));
    std::uint8_t out[3 * 5] = {};
    platform::texture_read_alpha(info.handle, 2, 1, 3, 2, out, 5);
    CHECK(out[0] == cov[1 * 8 + 2] && out[2] == cov[1 * 8 + 4]);
    CHECK(out[5] == cov[2 * 8 + 2] && out[7] == cov[2 * 8 + 4]);
    CHECK(out[3] == 0 && out[10] == 0); // past the rectangle's width: untouched
    CHECK(fake::state().alpha_reads == 1);
    platform::texture_destroy(info.handle);
}
