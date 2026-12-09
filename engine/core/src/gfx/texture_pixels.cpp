// Textures made and changed in code (nnh/texture_pixels.hpp; spec 039 FR-13 – FR-15, D69): create_texture under
// load_texture's size rule, table and memory, marked made in code; update_texture checked, after the GPU wait a write
// between two frames needs, through platform::texture_update.

#include <cstdio>
#include <cstring>

#include "core/engine_state.hpp"
#include "gfx/gfx_state.hpp"
#include "gfx/texture_rules.hpp"
#include "log/engine_channels.hpp"
#include "memory/memory_internal.hpp"
#include "nnh/assert.hpp"
#include "nnh/log.hpp"
#include "nnh/platform/app.hpp"
#include "nnh/texture_pixels.hpp"

namespace nnh {
namespace {

TexturePixelStats g_stats;

/// FR-15: an assert in Debug/Development (with the reason in the log), nothing in Release.
void misuse([[maybe_unused]] const char* what) {
    NNH_LOG_ERROR(gfx, "update_texture: %s", what);
    NNH_ASSERT(false, "update_texture: %s", what);
}

/// A whole number an int holds (NaN and huge values first: converting them is undefined).
bool whole(float v) { return v >= -1048576.0f && v <= 1048576.0f && v == static_cast<float>(static_cast<int>(v)); }

} // namespace

Result<Texture> create_texture(int width, int height, const void* rgba) {
    detail::GfxState& g = detail::gfx_state();
    if (!g.ready) return Error::make(ErrorCode::Unsupported, "create_texture before nnh::init()");
    if (!detail::valid_texture_size(width, height)) {
        NNH_LOG_WARN(gfx, "create_texture(%d, %d): sides must be 2^n from 8 to 1024", width, height);
        return Error::make(ErrorCode::InvalidArgument, "create_texture %dx%d: sides must be 2^n from 8 to 1024", width,
                           height);
    }
    void* zeroed = nullptr; // transparent pixels: a transient buffer, given back at once
    if (rgba == nullptr) {
        const std::size_t bytes = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4;
        zeroed = mem::alloc(MemRegion::Heap, NNH_MEM_TAG_REF(textures), bytes);
        if (zeroed == nullptr) return Error::make(ErrorCode::Corrupted, "create_texture: no memory for %zu bytes", bytes);
        std::memset(zeroed, 0, bytes);
    }
    platform::TextureInfo info;
    const bool made = platform::texture_create_rgba(rgba != nullptr ? rgba : zeroed, width, height, info);
    mem::free(zeroed);
    if (!made) {
        NNH_LOG_WARN(gfx, "create_texture(%d, %d): %s", width, height, platform::last_error());
        return Error::make(ErrorCode::Corrupted, "create_texture %dx%d: no GPU memory", width, height);
    }
    std::uint32_t generation = 0;
    const int slot = g.textures.add({info.handle, info.width, info.height, info.bytes, true}, generation);
    if (slot < 0) {
        platform::texture_destroy(info.handle);
        NNH_LOG_WARN(gfx, "create_texture(%d, %d): too many textures (AppConfig::gfx.max_textures)", width, height);
        return Error::make(ErrorCode::LimitReached, "create_texture: too many textures (AppConfig::gfx.max_textures)");
    }
    detail::mem_account(MemRegion::Linear, NNH_MEM_TAG_REF(textures), info.bytes, true);
    return TextureAccess::make(slot, generation, info.width, info.height);
}

void update_texture(Texture& texture, Rect rect, const void* rgba, int pitch) {
    const detail::GfxState& g = detail::gfx_state();
    const detail::TextureData* data =
        g.ready ? g.textures.get(TextureAccess::slot(texture), TextureAccess::generation(texture)) : nullptr;
    if (data == nullptr) return misuse("an empty or stale texture");
    if (!data->made_in_code) return misuse("a texture not made by create_texture() (only those change)");
    if (rgba == nullptr) return misuse("null pixels");
    if (!whole(rect.x) || !whole(rect.y) || !whole(rect.w) || !whole(rect.h)) return misuse("a rectangle not in whole pixels");
    const int x = static_cast<int>(rect.x), y = static_cast<int>(rect.y);
    const int w = static_cast<int>(rect.w), h = static_cast<int>(rect.h);
    if (w <= 0 || h <= 0 || x < 0 || y < 0 || x > data->width - w || y > data->height - h) {
        return misuse("a rectangle not inside the texture");
    }
    if (pitch == 0) pitch = w * 4;
    if (pitch < w * 4) return misuse("a pitch below the rectangle's width × 4");
    if (detail::gpu_wait_if_between_frames()) ++g_stats.gpu_waits;
    platform::texture_update(data->platform, x, y, w, h, rgba, pitch);
    ++g_stats.updates;
    g_stats.pixels += static_cast<std::uint64_t>(w) * static_cast<std::uint64_t>(h);
}

TexturePixelStats texture_pixel_stats() { return g_stats; }

} // namespace nnh
