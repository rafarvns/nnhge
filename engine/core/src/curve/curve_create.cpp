// Making a curve (spec 042 FR-1, FR-5, D72): validation that names the offending point, the centripetal knots, the
// arc-length table (Simpson's rule per sample, summed in order), one block (tag "curve") or the game's storage.
// -ffp-contract=off.

#include <cstdint>
#include <new>

#include "curve/curve_block.hpp"
#include "math3d/math3d_internal.hpp"
#include "nnh/memory.hpp"

NNH_MEM_TAG(curve);

namespace nnh {
namespace {

bool finite3(Vec3 v) { return detail::finite(v.x) && detail::finite(v.y) && detail::finite(v.z); }

Error check(const CurveDesc& d) {
    if (d.count < kMinCurvePoints)
        return Error::make(ErrorCode::InvalidArgument, "a curve needs %d points or more, got %d", kMinCurvePoints, d.count);
    if (d.count > kMaxCurvePoints)
        return Error::make(ErrorCode::InvalidArgument, "a curve takes %d points at most, got %d", kMaxCurvePoints, d.count);
    if (d.points == nullptr) return Error::make(ErrorCode::InvalidArgument, "curve: no points");
    if (d.samples_per_segment < kMinCurveSamples || d.samples_per_segment > kMaxCurveSamples)
        return Error::make(ErrorCode::InvalidArgument, "curve: samples_per_segment %d is outside %d..%d",
                           d.samples_per_segment, kMinCurveSamples, kMaxCurveSamples);
    if (!finite3(d.up) || !detail::usable(dot(d.up, d.up)))
        return Error::make(ErrorCode::InvalidArgument, "curve: up is zero or not finite");
    const float min_gap2 = kMinCurvePointGap * kMinCurvePointGap;
    for (int i = 0; i < d.count; ++i) {
        if (!finite3(d.points[i])) return Error::make(ErrorCode::InvalidArgument, "curve: point %d is not finite", i);
        if (i > 0 && !(length_squared(d.points[i] - d.points[i - 1]) >= min_gap2))
            return Error::make(ErrorCode::InvalidArgument, "curve: point %d repeats point %d", i, i - 1);
    }
    if (d.closed && !(length_squared(d.points[0] - d.points[d.count - 1]) >= min_gap2))
        return Error::make(ErrorCode::InvalidArgument, "curve: point 0 repeats point %d (closed)", d.count - 1);
    return Error{ErrorCode::None, {}};
}

// Writes the block into `raw` (bytes_for(d) bytes, checked): points, knots, the arc table.
detail::CurveBlock* build_block(const CurveDesc& d, void* raw, bool owned) {
    auto* b = ::new (raw) detail::CurveBlock{};
    b->count = d.count;
    b->closed = d.closed ? 1 : 0;
    b->segments = detail::curve_segments(d.count, d.closed);
    b->samples = d.samples_per_segment;
    b->owned = owned ? 1 : 0;
    b->up = d.up;
    Vec3* p = b->points();
    for (int i = 0; i < d.count; ++i) p[i] = d.points[i];
    // Centripetal knots (alpha = 1/2): the interval ending at point j is |P(j) − P(j − 1)|^(1/2).
    float* k = b->knots();
    for (int j = 0; j <= b->segments + 1; ++j)
        k[j] = detail::sqrt_ieee(length(detail::curve_point(*b, j) - detail::curve_point(*b, j - 1)));
    float* arc = b->arc();
    arc[0] = 0.0f;
    int at = 1;
    for (int s = 0; s < b->segments; ++s) {
        // The segment read once; each sample's end speed is the next sample's start speed (the same value).
        const detail::CurveSegment seg = detail::curve_segment(*b, s);
        float speed_a = detail::curve_speed(seg, 0.0f);
        for (int j = 1; j <= b->samples; ++j, ++at) {
            const float a = detail::curve_sample_u(*b, j - 1), e = detail::curve_sample_u(*b, j);
            const float speed_e = detail::curve_speed(seg, e);
            arc[at] = arc[at - 1] + detail::curve_simpson(seg, a, e, speed_a, speed_e);
            speed_a = speed_e;
        }
    }
    b->length = arc[b->sample_count() - 1];
    return b;
}

// Finite points so far apart that the arithmetic overflows (beyond the documented range): no curve.
Error too_far(const CurveDesc& d) {
    return Error::make(ErrorCode::InvalidArgument, "curve: %d points too far apart (the length overflows)", d.count);
}

} // namespace

std::size_t Curve3::bytes_for(const CurveDesc& desc) {
    if (desc.count < kMinCurvePoints || desc.count > kMaxCurvePoints) return 0;
    if (desc.samples_per_segment < kMinCurveSamples || desc.samples_per_segment > kMaxCurveSamples) return 0;
    return detail::curve_block_bytes(desc.count, desc.closed, desc.samples_per_segment);
}

Result<Curve3> Curve3::create(const CurveDesc& desc) {
    const Error error = check(desc);
    if (error.code != ErrorCode::None) return error;
    const std::size_t bytes = bytes_for(desc);
    void* raw = mem::alloc(MemRegion::Heap, NNH_MEM_TAG_REF(curve), bytes, alignof(detail::CurveBlock));
    if (raw == nullptr)
        return Error::make(ErrorCode::OutOfMemory, "curve of %d points: no memory for %zu bytes", desc.count, bytes);
    detail::CurveBlock* b = build_block(desc, raw, true);
    if (!detail::finite(b->length)) {
        mem::free(raw);
        return too_far(desc);
    }
    return Curve3{b};
}

Result<Curve3> Curve3::create_in(const CurveDesc& desc, void* storage, std::size_t bytes) {
    const Error error = check(desc);
    if (error.code != ErrorCode::None) return error;
    const std::size_t need = bytes_for(desc);
    if (storage == nullptr || bytes < need)
        return Error::make(ErrorCode::InvalidArgument, "curve: storage of %zu bytes, %zu needed", bytes, need);
    if ((reinterpret_cast<std::uintptr_t>(storage) & (alignof(detail::CurveBlock) - 1)) != 0)
        return Error::make(ErrorCode::InvalidArgument, "curve: storage not aligned to %zu",
                           alignof(detail::CurveBlock));
    detail::CurveBlock* b = build_block(desc, storage, false);
    if (!detail::finite(b->length)) return too_far(desc);
    return Curve3{b};
}

Curve3::~Curve3() {
    if (block_ != nullptr && block_->owned != 0) mem::free(block_);
}

Curve3::Curve3(Curve3&& other) noexcept : block_(other.block_) { other.block_ = nullptr; }

Curve3& Curve3::operator=(Curve3&& other) noexcept {
    if (this != &other) {
        if (block_ != nullptr && block_->owned != 0) mem::free(block_);
        block_ = other.block_;
        other.block_ = nullptr;
    }
    return *this;
}

bool Curve3::closed() const { return block_ != nullptr && block_->closed != 0; }
int Curve3::point_count() const { return block_ != nullptr ? block_->count : 0; }
int Curve3::segment_count() const { return block_ != nullptr ? block_->segments : 0; }
int Curve3::samples_per_segment() const { return block_ != nullptr ? block_->samples : 0; }
float Curve3::length() const { return block_ != nullptr ? block_->length : 0.0f; }

Vec3 Curve3::point(int i) const {
    if (block_ == nullptr || i < 0 || i >= block_->count) return {};
    return block_->points()[i];
}

float Curve3::point_distance(int i) const {
    if (block_ == nullptr || i <= 0) return 0.0f;
    if (i >= block_->segments) return block_->length;
    return block_->arc()[i * block_->samples];
}

} // namespace nnh
