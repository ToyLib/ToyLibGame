#pragma once

#include "Utils/MathUtil.h"
#include <optional>

namespace toy {
class Actor;

namespace camera {

inline constexpr float Radius = 0.35f;
inline constexpr float WallMargin = Radius + 0.05f;

struct WallHit
{
    Vector3 direction;
    float rayLength;
    float distance;
};

// 注視側の始点からカメラまでを調べる。カメラの奥も padding 分だけ壁の検出範囲に含める。
std::optional<WallHit> FindWall(const Actor& owner, const Vector3& origin, const Vector3& cameraPos,
                                float padding = 0.0f);
void ResolveGround(const Actor& owner, Vector3& cameraPos, const Vector3& target, float alpha);

} // namespace camera
} // namespace toy
