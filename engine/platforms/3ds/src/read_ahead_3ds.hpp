#pragma once
// Nintendo 3DS: read-ahead of asset streams (D75; contract nnh/platform/assets.hpp asset_read_ahead()). Internal to the
// 3DS platform: assets_3ds.cpp routes a stream's reads and its close through here.

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace nnh::platform::ctr {

/// Serves asset_read_at() of `file` if it reads ahead (`handled` true; the return value is asset_read_at()'s), else
/// leaves it to the caller (`handled` false).
bool read_ahead_read(std::FILE* file, std::uint64_t offset, void* out, std::size_t size, std::size_t& read,
                     bool& handled);
/// Before fclose(file): the thread stops working on it (a read in flight ends first). Nothing for other files.
void read_ahead_close(std::FILE* file);
/// Stops the thread and waits for it (assets_unmount(), shutdown(); safe when it never started).
void read_ahead_shutdown();

} // namespace nnh::platform::ctr
