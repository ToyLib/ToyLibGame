#pragma once

#include "Utils/MathUtil.h"

#include <optional>

namespace toy::physics {

// 球の表面が接する場合も重なりに含める。半径 0 は点として扱う。
bool SpheresOverlap(const Vector3& a, float radiusA, const Vector3& b, float radiusB);

// 直線移動する 2 球が最初に接触する時点を、移動区間に対する割合（0～1）で返す。
// 開始時に接触していれば 0、接触しない場合や入力が無効な場合は std::nullopt を返す。
std::optional<double> SweepSpheres(const Vector3& aStart, const Vector3& aEnd, float radiusA,
                                   const Vector3& bStart, const Vector3& bEnd, float radiusB);

} // namespace toy::physics
