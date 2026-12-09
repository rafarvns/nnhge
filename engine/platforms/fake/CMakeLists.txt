# nnh::platform_fake — a scriptable, recording platform for tests. See README.md.

add_library(nnh_platform_fake STATIC
    src/app_fake.cpp
    src/assets_fake.cpp
    src/audio_fake.cpp
    src/audio_stream_fake.cpp
    src/control_fake.cpp
    src/crash_fake.cpp
    src/float_env_fake.cpp
    src/fs_fake.cpp
    src/input_fake.cpp
    src/language_fake.cpp
    src/log_fake.cpp
    src/measure_fake.cpp
    src/memory_fake.cpp
    src/read_ahead_fake.cpp
    src/reload_fake.cpp
    src/remote_fake.cpp
    src/system_fake.cpp
    src/texture_alpha_fake.cpp
    src/texture_update_fake.cpp
    src/time_fake.cpp
    src/video_fake.cpp
    src/video3d_fake.cpp
    ../shared/float_env_host.cpp # the host CPU's float mode (spec 037), shared with the PC platform
    ../shared/read_ahead_ring.cpp # the read-ahead ring (D75), shared with the 3DS platform
)
add_library(nnh::platform_fake ALIAS nnh_platform_fake)
target_include_directories(nnh_platform_fake PUBLIC include PRIVATE src ../shared)
target_link_libraries(nnh_platform_fake PUBLIC nnh::core_contract PRIVATE nnh::raster3d)
nnh_engine_options(nnh_platform_fake)
