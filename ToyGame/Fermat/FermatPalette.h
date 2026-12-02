#pragma once

#include "Utils/MathUtil.h"

namespace fermat {

// a^n + b^n - c^n の符号に応じた色。格子点と発見時の波紋で共有する。
inline const Vector3 PositiveColor{1.0f, 172.0f / 255.0f, 101.0f / 255.0f};
inline const Vector3 NegativeColor{91.0f / 255.0f, 165.0f / 255.0f, 1.0f};
inline const Vector3 ExactColor{1.0f, 1.0f, 1.0f};

} // namespace fermat
