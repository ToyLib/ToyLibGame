#pragma once

#include "Utils/MathUtil.h"

#include <optional>

namespace toy::physics {

// Tangency counts as contact. A zero radius represents a point.
bool SpheresOverlap(const Vector3& a, float radiusA, const Vector3& b, float radiusB);

// First contact for linearly moving spheres, as a fraction in [0, 1].
// Initial contact returns 0. A miss or invalid input returns std::nullopt.
std::optional<double> SweepSpheres(const Vector3& aStart, const Vector3& aEnd, float radiusA,
                                   const Vector3& bStart, const Vector3& bEnd, float radiusB);

} // namespace toy::physics
