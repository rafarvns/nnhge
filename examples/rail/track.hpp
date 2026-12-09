#pragma once
// The rail example's course in play (spec 042): the curve built from a course data asset, the speed profile handed to
// a CurveCursor, the markers as spheres on layers (spec 019's bits) for shots and touches, and their models.

#include <nnh/collision3d.hpp>
#include <nnh/curve.hpp>
#include <nnh/data.hpp>

enum RailLayers : nnh::collision::Layers {
    kOnRail = nnh::collision::layer(1),  ///< markers the rail passes through
    kBesideRail = nnh::collision::layer(2),
};

struct Track {
    static constexpr int kMaxMarkers = 16;

    nnh::Curve3 curve;
    nnh::SpeedStretch stretches[8];
    int stretch_count = 0;
    nnh::Sphere spheres[kMaxMarkers];
    nnh::collision::Layers layers[kMaxMarkers] = {};
    nnh::data::MeshRef models[kMaxMarkers];
    int markers = 0;

    /// Loads the course `path` ("courses/canyon") and builds the curve; false (logged) on any error.
    bool load(const char* path);
    nnh::SpeedProfile profile() const { return {stretches, stretch_count}; }
    nnh::collision::SphereView view() const { return nnh::collision::sphere_view(spheres, layers, markers); }
};
