#pragma once

#include "FermatMath.h"

#include <vector>

namespace fermat {

// 描画する整数座標の上限と、曲面に近いとみなす高さ方向の距離。
constexpr std::uint64_t DisplayRange = 32;
constexpr double NearSurfaceDistance = 0.25;

std::vector<FermatPoint> CollectNearSurfacePoints(unsigned exponent);
std::vector<FermatPoint> CollectAllLatticePoints(unsigned exponent);

} // namespace fermat
