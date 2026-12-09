#pragma once
// Mutable state shared by the fake platform files. Internal to engine/platforms/fake/.

#include <cstddef>
#include <cstdint>

#include "nnh/memory.hpp"
#include "nnh/system.hpp"

#include "nnh/platform/input.hpp"
#include "nnh/platform/video.hpp"
#include "nnh/platform_fake.hpp"

namespace nnh::platform_fake::detail {

struct FakeAsset {
    const char* path = nullptr; // points into the caller's string literal or storage
    const void* data = nullptr;
    std::size_t size = 0;
};
inline constexpr int kMaxFakeAssets = 64;

struct Controls {
    platform::InputSample input; // what read_input() reports
    bool quit_requested = false;
    bool init_fails = false;
    std::int64_t time_ns = 0; // manual clock read by ticks_ns()
    std::size_t region_capacity[kMemRegionCount] = {64u << 20, 32u << 20, 6u << 20};
    std::size_t region_used[kMemRegionCount] = {};
    int alloc_fill = -1; // set_alloc_fill(): the byte new Heap/Linear blocks get, or −1
    std::uint32_t capabilities = 1u << static_cast<unsigned>(Capability::SecondScreen);
    std::uint32_t dev_requests = 0;
    std::uint32_t dev_queue[64] = {}; // queue_dev_requests(): one mask per poll_dev_requests() (spec 030)
    int dev_queue_count = 0;
    int dev_queue_next = 0;
    int quit_after_polls = -1; // quit_after_polls(): poll_events() calls left before it returns false
    float stereo_slider = 0; // set_stereo_slider()
    FakeAsset assets[kMaxFakeAssets];
    int asset_count = 0;
    bool audio_unavailable = false;
    bool sample_create_fails = false; ///< set_sample_create_fails (spec 031: a reload without linear memory)
    // Measuring a frame (spec 038)
    bool frame_times_judged = false;         ///< set_frame_times_judged(): false, the "simulator"
    std::int64_t gpu_frame_ns = -1;          ///< set_gpu_frame_time(): -1 = unknown
    std::size_t region_reserved[kMemRegionCount] = {};
    std::int64_t time_step_per_read = 0;     ///< set_time_step_per_read(): ticks_ns() moves the clock after each read
    std::int64_t begin_frame_wait = 0;       ///< set_begin_frame_wait(): begin_frame() moves the clock
    int failing_asset_reads = 0;             ///< fail_next_asset_reads(): asset_read_at() calls left to fail
    bool read_ahead_declines = false;        ///< set_read_ahead_declines()
    int read_ahead_fill_fails = 0;           ///< fail_next_read_ahead_fills()
    int read_ahead_fill_corrupts = 0;        ///< corrupt_next_read_ahead_fills()
    std::size_t read_ahead_bytes = 0;        ///< set_asset_read_ahead_bytes(): what asset_read_ahead_bytes() reports (D75)
};

State& mutable_state();
Controls& controls();
void fs_reset(); // fs_fake.cpp
void remote_reset(); // remote_fake.cpp
void video3d_reset(); // video3d_fake.cpp
void video3d_frame_begun(); // video3d_fake.cpp: begin_frame() starts a new 3D log
void video3d_frame_ended(); // video3d_fake.cpp
/// video3d_fake.cpp: a texture was created (rgba null: the "FAKE" format, filled with a gradient) or destroyed, for the
/// 3D pixel tests.
void texture_recorded(platform::TextureHandle handle, int width, int height, const void* rgba);
void texture_forgotten(platform::TextureHandle handle);
/// video3d_fake.cpp (spec 039): the RGBA copy of a texture (width × height × 4), or nullptr for an unknown handle.
std::uint8_t* texture_rgba(platform::TextureHandle handle, int& width, int& height);
/// texture_alpha_fake.cpp (spec 039): the coverage copy of a coverage texture, writable, or nullptr.
std::uint8_t* alpha_coverage(platform::TextureHandle handle, int& width, int& height);
void language_reset();                                       // language_fake.cpp
void alpha_reset();                                          // texture_alpha_fake.cpp
void alpha_texture_forgotten(platform::TextureHandle handle); // texture_alpha_fake.cpp
void set_last_error(const char* message); // app_fake.cpp
/// fs_fake.cpp (spec 031): a copy of a stored file's bytes into `out` (capacity `capacity`); its size, or -1 if missing
/// (or longer than `capacity`). With `out` null: only its size.
long long fs_copy(const char* path, unsigned char* out, std::size_t capacity);
/// reload_fake.cpp (spec 031): asset_close() of a stream reload_stream_open() opened frees its slot.
void reload_stream_closed(const FakeAsset* asset);
void reload_reset();
/// read_ahead_fake.cpp (D75): serves asset_read_at() of a stream that reads ahead (then fills its ring). @return false
/// if `asset` doesn't read ahead (the caller reads it).
bool read_ahead_read(const FakeAsset* asset, std::uint64_t offset, void* out, std::size_t size, std::size_t& read);
void read_ahead_closed(const FakeAsset* asset);         ///< asset_close(): the stream stops reading ahead
void read_ahead_asset_replaced(const FakeAsset* asset); ///< replace_asset(): the ring's bytes are old
void read_ahead_reset();
void float_env_reset();       // float_env_fake.cpp (spec 037)
void float_env_frame_begun(); // float_env_fake.cpp: begin_frame() adds set_float_flags_per_begin_frame()'s flags

} // namespace nnh::platform_fake::detail
