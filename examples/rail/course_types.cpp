// The schema source of the rail example (listed in DATA_SCHEMA): declarations only. The build checks every
// assets/courses/*.course against it: a point outside ±1000, a misspelt model ("no model 'models/pylonn' ... did you
// mean 'models/pylon'?") or a stretch without its distance fail the build with file and line.

#include "course_types.hpp"

NNH_DATA_STRUCT(CourseStretch, NNH_DATA_FIELD(from, .min = 0, .required = true), NNH_DATA_FIELD(speed, .min = -200,
                .max = 200), NNH_DATA_FIELD(accel, .min = 0, .max = 1000));

NNH_DATA_STRUCT(CourseMarker, NNH_DATA_FIELD(at, .min = -1000, .max = 1000, .required = true),
                NNH_DATA_FIELD(model, .required = true), NNH_DATA_FIELD(radius, .min = 0.1, .max = 50));

NNH_DATA_TYPE(Course, "course", NNH_DATA_FIELD(points, .min = -1000, .max = 1000, .required = true),
              NNH_DATA_FIELD(closed), NNH_DATA_FIELD(stretches), NNH_DATA_FIELD(markers));
