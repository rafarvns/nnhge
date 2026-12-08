// The course in play (see track.hpp).

#include "track.hpp"

#include <nnh/log.hpp>

#include "course_types.hpp"

NNH_LOG_CHANNEL_EXTERN(example);

bool Track::load(const char* path) {
    Course course;
    if (const nnh::Result<void> r = nnh::data::load(path, course); !r) {
        NNH_LOG_ERROR(example, "rail: %s: %s", path, r.error().message);
        return false;
    }
    nnh::Result<nnh::Curve3> made = nnh::Curve3::create(
        {.points = course.points.begin(), .count = course.points.size(), .closed = course.closed});
    if (!made) {
        NNH_LOG_ERROR(example, "rail: %s: %s", path, made.error().message);
        return false;
    }
    curve = std::move(made.value());
    stretch_count = 0;
    for (const CourseStretch& s : course.stretches) stretches[stretch_count++] = {s.from, s.speed, s.accel};
    markers = 0;
    for (const CourseMarker& m : course.markers) {
        spheres[markers] = {m.at, m.radius};
        // On the rail when the curve passes within the marker's radius.
        const float d = curve.nearest(m.at);
        layers[markers] = nnh::length(curve.position_at(d) - m.at) <= m.radius ? kOnRail : kBesideRail;
        models[markers] = m.model;
        ++markers;
    }
    NNH_LOG_INFO(example, "rail: %s: %d points, length %.3f, %d stretches, %d markers", path, curve.point_count(),
                 static_cast<double>(curve.length()), stretch_count, markers);
    return true;
}
