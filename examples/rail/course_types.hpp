#pragma once
// The rail example's data type (spec 042): a course written by hand in assets/courses/*.course: the control points
// of the rail (Vec3 values), the speed profile's stretches, and markers placed with a Vec3 and a model reference the
// build checks (`model = "models/pylon"`). The schema is declared in course_types.cpp (DATA_SCHEMA).

#include <nnh/data.hpp>
#include <nnh/math3d.hpp>

struct CourseStretch {
    float from = 0;  ///< distance along the rail where it starts
    float speed = 0; ///< units per second
    float accel = 0; ///< units per second²; 0 = at once
};

struct CourseMarker {
    nnh::Vec3 at{};
    nnh::data::MeshRef model;
    float radius = 2.0f; ///< the sphere shots and touches are tested against
};

struct Course {
    nnh::data::List<nnh::Vec3, 32> points;
    bool closed = false;
    nnh::data::List<CourseStretch, 8> stretches;
    nnh::data::List<CourseMarker, 16> markers;
};
