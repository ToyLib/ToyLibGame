#pragma once

#include "Utils/MathUtil.h"

#include <vector>

namespace toy::geometry {

// Actor のローカル座標で図形を生成する。描画用バッファは呼び出し側で作る。
// 半径や分割数などの生成条件が不正な場合は、空の頂点列を返す。
struct DiskGeometry
{
    std::vector<Vector3> outline;   // SetPolygonOutline 用。始点は末尾に重ねない。
    std::vector<Vector3> triangles; // SetTriangles 用。3頂点で1面。
};

struct TetrahedronGeometry
{
    std::vector<Vector3> lines;     // SetLines 用。2頂点で1辺。
    std::vector<Vector3> triangles; // SetTriangles 用。面の表は外向き。
};

// 原点を中心とする XZ 平面の円盤。表は +Y 向き。半径は正、分割数は3以上。
DiskGeometry MakeDisk(float radius, unsigned segments);

// XZ 平面の格子線。min/max の各成分は X/Z 座標、分割数は各軸の区画数。
// 端の線も含め、SetLines に渡せるよう2頂点ずつ返す。
std::vector<Vector3> MakeGridXZ(const Vector2& min, const Vector2& max,
                               unsigned xDivisions, unsigned zDivisions, float y = 0.0f);

// 原点を中心とする正四面体。radius は中心から各頂点までの距離。半径は正。
TetrahedronGeometry MakeTetrahedron(float radius);

// 原点を中心とする直方体。size は各軸の全寸法で、各成分は有限の正数。
// 外向きの12三角形を返す。3頂点で1面。
std::vector<Vector3> MakeBox(const Vector3& size);

} // namespace toy::geometry
