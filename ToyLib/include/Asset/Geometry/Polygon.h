#pragma once

#include "Utils/MathUtil.h"

namespace toy {

//==============================
// Polygon（三角形）
//==============================
// ・ローカル座標 a/b/c を保持
// ・ComputeWorldTransform() でワールド座標 offsetA/B/C を計算
struct Polygon
{
    Vector3 a { Vector3::Zero };   // ローカル頂点
    Vector3 b { Vector3::Zero };
    Vector3 c { Vector3::Zero };

    Vector3 offsetA { Vector3::Zero };  // ワールド変換後の頂点（衝突判定用）
    Vector3 offsetB { Vector3::Zero };
    Vector3 offsetC { Vector3::Zero };

    // モデル行列（ワールド行列）を適用 → offset に入れる
    void ComputeWorldTransform(const Matrix4& transform);
};

//==============================
// AABB（Axis-Aligned Bounding Box）
//==============================
// 各軸の最小値と最大値で表す軸平行境界箱。各辺の長さは独立している。
struct Cube
{
    Vector3 min { Vector3::Zero };
    Vector3 max { Vector3::Zero };
};

} // namespace toy
