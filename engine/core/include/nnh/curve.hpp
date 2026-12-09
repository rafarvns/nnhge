#pragma once
/// @file nnh/curve.hpp
/// 3D curves you move along by distance (spec 042, decision D72): `Curve3`, a centripetal Catmull-Rom spline through
/// the game's control points with an arc-length table, and `CurveCursor`, a small value that moves along one at a
/// speed in units per second, with an optional speed profile. See docs/api/curve.md.
///
/// **Experimental in 1.x** (docs/api/stability.md): this header may change in a minor release.
///
/// Not spec 025's `PathFollower` (<nnh/pathfinding.hpp>), which tells a 2D mover which waypoint of a found path to
/// head for and leaves the movement to the game: a `CurveCursor` owns a distance along a curve.
///
/// Determinism (FR-7): only IEEE + − × ÷ and correctly rounded square roots, in a fixed order, compiled without fused
/// multiply-add. The same points and calls give the same bits on every compiler and on the 3DS for coordinates of
/// magnitude 0 or within 2⁻²⁰…2²⁰ and consecutive points at least 10⁻³ apart; inside that range no intermediate is
/// subnormal. Nothing allocates after creation; queries are `const` and stateless (any distance, any order).
///
/// @code
/// const nnh::Vec3 points[] = {{0, 0, 0}, {0, 0, -40}, {10, 5, -60}, {10, 5, -200}};
/// nnh::Result<nnh::Curve3> rail = nnh::Curve3::create({.points = points, .count = 4});
/// nnh::CurveCursor ship{12.0f};                       // 12 units per second
/// ship.advance(rail.value());                         // once per frame
/// const nnh::CurveFrame f = ship.frame(rail.value()); // position, forward, up, right
/// @endcode

#include <cstddef>
#include <cstdint>

#include "nnh/math3d.hpp"
#include "nnh/result.hpp"

namespace nnh {

inline constexpr int kMinCurvePoints = 4;
inline constexpr int kMaxCurvePoints = 1024;
inline constexpr int kMinCurveSamples = 8;  ///< arc-length samples per segment, lowest
inline constexpr int kMaxCurveSamples = 64; ///< and highest
/// Two consecutive control points closer than this are one point twice (refused at creation).
inline constexpr float kMinCurvePointGap = 1e-3f;

/// What Curve3::create() reads (the points are copied).
struct CurveDesc {
    const Vec3* points = nullptr; ///< the control points; the curve passes through every one
    int count = 0;                ///< kMinCurvePoints..kMaxCurvePoints
    bool closed = false;          ///< a loop: the last point joins the first
    Vec3 up{0, 1, 0};             ///< the reference up of frame_at() (FR-3); any non-zero length
    int samples_per_segment = 32; ///< 8..64: the arc-length table's density (memory against accuracy)
};

/// A point on the curve and its basis: `forward` along it, `up` and `right` across it, orthonormal, with look_rotation's
/// rule (cross(right, up) = −forward; `up` is the reference up made perpendicular to `forward`).
struct CurveFrame {
    Vec3 position{};
    Vec3 forward{0, 0, -1};
    Vec3 up{0, 1, 0};
    Vec3 right{1, 0, 0};
};

namespace detail {
struct CurveBlock;
}
class CurveCursor;

/// A 3D curve through control points, moved along by distance. One block made at creation (tag `curve`) or the game's
/// own storage (create_in); move-only. Open curves start at the first point and end at the last; closed curves loop.
/// Distances: open curves clamp to 0..length(), closed curves wrap; a non-finite distance is 0.
class Curve3 {
public:
    /// Validates every point (FR-5): fewer than 4 or more than 1024 points, a non-finite value, two consecutive points
    /// closer than kMinCurvePointGap (closed: the last and the first too), samples outside 8..64 or a zero up fail with
    /// `InvalidArgument` naming the point ("point 3 repeats point 2"); nothing is half-built.
    static Result<Curve3> create(const CurveDesc& desc);
    /// Bytes create_in() needs for `desc` (0 when its counts are out of range).
    static std::size_t bytes_for(const CurveDesc& desc);
    /// The same curve in the game's `storage` (aligned to 4, at least bytes_for(desc) bytes, outliving the curve):
    /// allocates nothing at all and answers the same bits as create().
    static Result<Curve3> create_in(const CurveDesc& desc, void* storage, std::size_t bytes);

    Curve3() = default;
    ~Curve3();
    Curve3(Curve3&& other) noexcept;
    Curve3& operator=(Curve3&& other) noexcept;
    Curve3(const Curve3&) = delete;
    Curve3& operator=(const Curve3&) = delete;

    bool valid() const { return block_ != nullptr; }
    bool closed() const;
    int point_count() const;
    int segment_count() const;            ///< point_count() − 1 open, point_count() closed
    int samples_per_segment() const;
    float length() const;                 ///< the total arc length (0 for an invalid curve)
    Vec3 point(int i) const;              ///< control point i (0..point_count() − 1)
    /// The distance of control point i; closed: i = point_count() gives length().
    float point_distance(int i) const;

    // By distance (FR-2).
    Vec3 position_at(float distance) const;
    Vec3 tangent_at(float distance) const; ///< unit
    CurveFrame frame_at(float distance) const;

    // By raw parameter t in 0..segment_count(): segment floor(t), local parameter its fraction. Open clamps, closed wraps.
    Vec3 position_at_param(float t) const;
    Vec3 tangent_at_param(float t) const;  ///< unit
    float distance_at_param(float t) const;
    float param_at(float distance) const;

    /// The distance of the curve's point nearest `p` (FR-4), within 10⁻³ units or 10⁻⁵ of length(), whichever is larger,
    /// for points on the curve. Scans every sample: O(samples), for load time or rare queries.
    float nearest(Vec3 p) const;
    /// The same, searching only the samples within `window` units of distance either side of `near` (per frame).
    float nearest(Vec3 p, float near, float window) const;

private:
    friend class CurveCursor;
    explicit Curve3(detail::CurveBlock* block) : block_(block) {}
    detail::CurveBlock* block_ = nullptr;
};

/// One stretch of a speed profile: from distance `from` on, the speed moves towards `speed` by `accel`.
struct SpeedStretch {
    float from = 0;  ///< where the stretch starts; strictly ascending in a profile
    float speed = 0; ///< the target speed, units per second (negative: backwards)
    float accel = 0; ///< units per second², ≥ 0; 0 = the target at once
};
/// A list of stretches (borrowed: it must outlive the cursors using it). Before the first stretch, the cursor's own
/// speed holds.
struct SpeedProfile {
    const SpeedStretch* stretches = nullptr;
    int count = 0;
};
/// What a cursor does at either end of the curve (0 or length()).
enum class CurveEnd : std::uint8_t {
    Stop,   ///< stays at the end
    Loop,   ///< goes on from the other end
    Bounce, ///< turns back (forward() flips)
};

/// A distance along a curve and a speed (FR-6). A value of at most 32 bytes, trivially copyable; it keeps the arc
/// table's sample of its last advance, so a frame's lookup walks a few entries instead of a binary search (the same
/// bits as the curve's own queries).
class CurveCursor {
public:
    CurveCursor() = default;
    explicit CurveCursor(float speed, CurveEnd end = CurveEnd::Stop) : speed_(speed), base_speed_(speed), end_(end) {}

    /// Sets the speed profile. A profile with stretches out of order, a non-finite number or a negative acceleration
    /// asserts in Debug/Development and is ignored (the previous one stays). {} removes it.
    void set_profile(SpeedProfile profile);
    void set_distance(float distance);  ///< by hand (a checkpoint); keeps the speed. Non-finite → 0.
    void set_speed(float speed);        ///< the current speed and the speed used without a stretch
    void set_end(CurveEnd end) { end_ = end; }

    /// One 60 Hz frame: the speed moves towards the stretch's (or jumps, with acceleration 0), then the distance moves
    /// by speed / 60, then the end rule. To move at another rate, call it on the frames a StepClock steps.
    void advance(const Curve3& curve);

    float distance() const { return distance_; }
    float speed() const { return speed_; }
    int stretch() const { return stretch_; } ///< the active stretch; −1 without a profile or before its first stretch
    bool forward() const { return (flags_ & kBackward) == 0; } ///< false while a Bounce runs back
    bool reached_end() const { return (flags_ & kReached) != 0; } ///< true on exactly the frame an end was reached
    CurveEnd end() const { return end_; }

    Vec3 position(const Curve3& curve) const;
    CurveFrame frame(const Curve3& curve) const;

private:
    static constexpr std::uint8_t kBackward = 1;
    static constexpr std::uint8_t kReached = 2;
    static constexpr std::uint8_t kAtEnd = 4;

    const SpeedStretch* stretches_ = nullptr;
    float distance_ = 0;
    float speed_ = 0;
    float base_speed_ = 0;
    int hint_ = 0;
    std::int16_t count_ = 0;
    std::int16_t stretch_ = -1;
    CurveEnd end_ = CurveEnd::Stop;
    std::uint8_t flags_ = 0;
};

} // namespace nnh
