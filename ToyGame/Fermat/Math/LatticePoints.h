#pragma once

#include "FermatMath.h"

#include <vector>

namespace fermat {

constexpr std::uint64_t DisplayRange = 32;
constexpr double NearSurfaceDistance = 0.25;

std::vector<FermatPoint> CollectNearSurfacePoints(unsigned exponent);
std::vector<FermatPoint> CollectAllLatticePoints(unsigned exponent);

} // namespace fermat
