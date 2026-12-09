// blend() for Color and Transform2D (nnh/step_clock.hpp, spec 037 FR-11): here so that the header needs neither
// <nnh/gfx.hpp> nor <nnh/transform.hpp>. Compiled with -ffp-contract=off like the engine's other float code.

#include "nnh/gfx.hpp"
#include "nnh/smooth.hpp"
#include "nnh/step_clock.hpp"
#include "nnh/transform.hpp"

namespace nnh {
namespace {

std::uint8_t blend_channel(std::uint8_t previous, std::uint8_t current, float alpha) {
    const float p = static_cast<float>(previous);
    const float value = p + (static_cast<float>(current) - p) * alpha + 0.5f; // round to nearest
    if (!(value > 0.0f)) return 0; // an alpha outside 0..1 (or NaN) never wraps a channel
    if (value >= 255.0f) return 255;
    return static_cast<std::uint8_t>(static_cast<int>(value));
}

} // namespace

Color blend(Color previous, Color current, float alpha) {
    return Color{blend_channel(previous.r, current.r, alpha), blend_channel(previous.g, current.g, alpha),
                 blend_channel(previous.b, current.b, alpha), blend_channel(previous.a, current.a, alpha)};
}

Transform2D blend(const Transform2D& previous, const Transform2D& current, float alpha) {
    Transform2D out;
    out.position = blend(previous.position, current.position, alpha);
    // The short way round: from 3.0 to -3.0 goes on through pi (the result may leave (-pi, pi]; sin_cos takes any
    // angle).
    out.rotation = previous.rotation + angle_difference(previous.rotation, current.rotation) * alpha;
    out.scale = blend(previous.scale, current.scale, alpha);
    return out;
}

} // namespace nnh
