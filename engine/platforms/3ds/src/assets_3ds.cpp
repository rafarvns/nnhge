// Nintendo 3DS: the game's assets in the romfs packed into the .3dsx by the build (contract
// nnh/platform/assets.hpp, spec 007). Core has already validated every path and checked it against the
// index, so this file only opens and reads "romfs:/<path>". A stream core hinted reads ahead in read_ahead_3ds.cpp (D75).

#include <3ds.h>

#include <cstdio>

#include "nnh/platform/assets.hpp"
#include "read_ahead_3ds.hpp"

namespace nnh::platform {
namespace {

bool g_mounted = false;

bool full_path(const char* path, char* out, std::size_t size) {
    const int n = std::snprintf(out, size, "romfs:/%s", path);
    return n > 0 && static_cast<std::size_t>(n) < size;
}

} // namespace

bool assets_mount() {
    // A .3dsx without romfs (a game without ASSETS) fails here: it simply has no assets.
    g_mounted = R_SUCCEEDED(romfsInit());
    return g_mounted;
}

void assets_unmount() {
    ctr::read_ahead_shutdown(); // its thread reads romfs files: joined before the romfs goes
    if (g_mounted) romfsExit();
    g_mounted = false;
}

bool asset_size(const char* path, std::size_t& out) {
    char full[300];
    if (!g_mounted || !full_path(path, full, sizeof full)) return false;
    std::FILE* file = std::fopen(full, "rb");
    if (file == nullptr) return false;
    const bool ok = std::fseek(file, 0, SEEK_END) == 0;
    const long size = ok ? std::ftell(file) : -1;
    std::fclose(file);
    if (size < 0) return false;
    out = static_cast<std::size_t>(size);
    return true;
}

bool asset_read(const char* path, void* buffer, std::size_t capacity, std::size_t& read) {
    read = 0;
    std::size_t size = 0;
    char full[300];
    if (!asset_size(path, size) || size > capacity || !full_path(path, full, sizeof full)) return false;
    std::FILE* file = std::fopen(full, "rb");
    if (file == nullptr) return false;
    read = size > 0 ? std::fread(buffer, 1, size, file) : 0;
    std::fclose(file);
    return read == size;
}

bool asset_open(const char* path, AssetStream& out) {
    out = 0;
    char full[300];
    if (!g_mounted || !full_path(path, full, sizeof full)) return false;
    std::FILE* file = std::fopen(full, "rb");
    // Unbuffered: each read_at goes to the romfs in one piece. With newlib's small FILE buffer a streamed 16 KB came
    // in buffer-sized pieces after every fseek (Old 3DS: 16 KB of WAV in ~60 ms against 750 KB in one fread in 78 ms;
    // docs/reviews/2026-12-09-music-streaming-cost.md).
    if (file != nullptr) std::setvbuf(file, nullptr, _IONBF, 0);
    out = reinterpret_cast<AssetStream>(file);
    return file != nullptr;
}

bool asset_read_at(AssetStream stream, std::uint64_t offset, void* buffer, std::size_t size, std::size_t& read) {
    read = 0;
    auto* file = reinterpret_cast<std::FILE*>(stream);
    bool handled = false;
    const bool ahead = ctr::read_ahead_read(file, offset, buffer, size, read, handled);
    if (handled) return ahead;
    if (file == nullptr || std::fseek(file, static_cast<long>(offset), SEEK_SET) != 0) return false;
    read = size > 0 ? std::fread(buffer, 1, size, file) : 0;
    return read == size || std::feof(file) != 0;
}

void asset_close(AssetStream stream) {
    if (stream == 0) return;
    ctr::read_ahead_close(reinterpret_cast<std::FILE*>(stream)); // its thread lets go of the file and core's memory
    std::fclose(reinterpret_cast<std::FILE*>(stream));
}

} // namespace nnh::platform
