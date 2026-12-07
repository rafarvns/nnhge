// nnh::audio::sound_info (spec 035 FR-9, FR-16, Q5): a sound's facts by asset path (needs the assets, not audio output
// or a sound slot) or over a file's bytes (pure: also before nnh::init(), for a game's host tests). Both read through
// the bounded facts reader (sound_facts.cpp). Tests: tests/audio/test_sound_facts.cpp.

#include <cstring>

#include "assets/assets_internal.hpp"
#include "audio/audio_internal.hpp"
#include "audio/sound_facts.hpp"
#include "nnh/assets.hpp"
#include "nnh/build.hpp"
#include "nnh/platform/assets.hpp"
#include "nnh/platform/reload.hpp"
#include "reload/reload_assets.hpp"

namespace nnh::audio {

namespace {

struct Bytes {
    const unsigned char* data;
    std::size_t size;
};

std::size_t read_bytes(void* context, std::uint64_t offset, void* out, std::size_t n) {
    const auto* b = static_cast<const Bytes*>(context);
    if (offset >= b->size) return 0;
    const std::size_t count = n < b->size - offset ? n : static_cast<std::size_t>(b->size - offset);
    std::memcpy(out, b->data + offset, count);
    return count;
}

std::size_t read_stream(void* context, std::uint64_t offset, void* out, std::size_t n) {
    std::size_t read = 0;
    return platform::asset_read_at(*static_cast<platform::AssetStream*>(context), offset, out, n, read) ? read : 0;
}

/// Opens an asset as music does: in Debug/Development through the hot-reload overlay (a received file wins).
bool open_asset(const char* asset, platform::AssetStream& stream) {
    if constexpr (build::kDevToolsEnabled) {
        return detail::g_reload_asset_ops != nullptr ? detail::g_reload_asset_ops->open(asset, stream, true)
                                                     : platform::asset_open_shared(asset, stream);
    } else {
        return platform::asset_open(asset, stream);
    }
}

} // namespace

Result<SoundInfo> sound_info(const char* path) {
    if (!detail::audio_state().ready) return Error::make(ErrorCode::Unsupported, "sound_info before nnh::init()");
    if (path == nullptr) return Error::make(ErrorCode::InvalidArgument, "sound_info(nullptr)");
    char asset[detail::kMaxAssetPath + 1];
    auto found = detail::find_audio_asset(path, asset);
    if (!found) return found.error();
    auto size = assets::size(asset);
    platform::AssetStream stream = 0;
    if (!size || !open_asset(asset, stream)) return Error::make(ErrorCode::IoError, "\"%s\": can't open", path);
    const detail::ByteSource source{&stream, size.value(), read_stream};
    auto facts = detail::read_sound_facts(source);
    platform::asset_close(stream);
    if (!facts) return Error::make(facts.error().code, "\"%s\": %s", path, facts.error().message);
    return facts;
}

Result<SoundInfo> sound_info(const void* bytes, std::size_t size) {
    if (bytes == nullptr && size > 0) return Error::make(ErrorCode::InvalidArgument, "sound_info: null bytes");
    Bytes b{static_cast<const unsigned char*>(bytes), size};
    return detail::read_sound_facts(detail::ByteSource{&b, size, read_bytes});
}

} // namespace nnh::audio
