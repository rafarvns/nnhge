// Frozen 1.x compatibility check (spec 034 FR-12; README.md): the 3DS extension headers <nnh/3ds/*.hpp>,
// written against docs/api/3ds-extensions.md. Compiled in 3DS presets only (a game includes them only in its
// 3DS sources). Compiled, never run.

#include <nnh/3ds/console.hpp>
#include <nnh/3ds/launch.hpp>
#include <nnh/3ds/network.hpp>

namespace compat_v1 {

float console_only() {
    float depth = nnh::n3ds::is_new_3ds() ? 1.0f : 0.0f;
    depth += nnh::n3ds::slider_3d();
    if (nnh::n3ds::can_launch()) (void)nnh::n3ds::launch_after_exit("sdmc:/3ds/next.3dsx");
    if (nnh::n3ds::network_start()) nnh::n3ds::network_stop();
    return depth;
}

} // namespace compat_v1
