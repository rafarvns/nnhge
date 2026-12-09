// Fake platform: assets from the in-memory table filled by tests (contract nnh/platform/assets.hpp).

#include <cstring>

#include "fake_internal.hpp"
#include "nnh/platform/assets.hpp"

namespace nnh::platform {
namespace {

const platform_fake::detail::FakeAsset* find(const char* path) {
    platform_fake::detail::Controls& c = platform_fake::detail::controls();
    for (int i = 0; i < c.asset_count; ++i) {
        if (std::strcmp(c.assets[i].path, path) == 0) return &c.assets[i];
    }
    return nullptr;
}

} // namespace

bool assets_mount() { return platform_fake::detail::controls().asset_count > 0; }

void assets_unmount() {}

} // namespace nnh::platform

namespace nnh::platform_fake {

void fail_next_asset_reads(int count) { detail::controls().failing_asset_reads = count; }

} // namespace nnh::platform_fake

namespace nnh::platform {

bool asset_size(const char* path, std::size_t& out) {
    ++platform_fake::detail::mutable_state().asset_reads;
    const auto* asset = find(path);
    if (asset == nullptr) return false;
    out = asset->size;
    return true;
}

bool asset_read(const char* path, void* buffer, std::size_t capacity, std::size_t& read) {
    ++platform_fake::detail::mutable_state().asset_reads;
    read = 0;
    const auto* asset = find(path);
    if (asset == nullptr || capacity < asset->size) return false;
    if (asset->size > 0) std::memcpy(buffer, asset->data, asset->size);
    read = asset->size;
    return true;
}

bool asset_open(const char* path, AssetStream& out) {
    ++platform_fake::detail::mutable_state().asset_reads;
    out = 0;
    const auto* asset = find(path);
    if (asset == nullptr) return false;
    out = reinterpret_cast<AssetStream>(asset);
    ++platform_fake::detail::mutable_state().open_asset_streams;
    return true;
}

bool asset_read_at(AssetStream stream, std::uint64_t offset, void* buffer, std::size_t size, std::size_t& read) {
    read = 0;
    int& failing = platform_fake::detail::controls().failing_asset_reads;
    if (failing > 0) {
        --failing;
        return false;
    }
    const auto* asset = reinterpret_cast<const platform_fake::detail::FakeAsset*>(stream);
    if (asset == nullptr || offset > asset->size) return false;
    if (platform_fake::detail::read_ahead_read(asset, offset, buffer, size, read)) return true; // D75
    const std::size_t left = asset->size - static_cast<std::size_t>(offset);
    read = size < left ? size : left;
    if (read > 0) std::memcpy(buffer, static_cast<const char*>(asset->data) + offset, read);
    return true;
}

void asset_close(AssetStream stream) {
    if (stream == 0) return;
    --platform_fake::detail::mutable_state().open_asset_streams;
    platform_fake::detail::read_ahead_closed(reinterpret_cast<const platform_fake::detail::FakeAsset*>(stream));
    platform_fake::detail::reload_stream_closed(reinterpret_cast<const platform_fake::detail::FakeAsset*>(stream));
}

} // namespace nnh::platform
