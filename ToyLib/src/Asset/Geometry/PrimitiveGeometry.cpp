#include "Asset/Geometry/PrimitiveGeometry.h"

#include <array>
#include <cmath>
#include <numbers>

namespace toy::geometry {

// 半径が正の有限値で、円周を三角形以上に分割できる場合に円盤を生成する。
DiskGeometry MakeDisk(float radius, unsigned segments)
{
    DiskGeometry disk;
    if (!std::isfinite(radius) || radius <= 0.0f || segments < 3)
    {
        return disk;
    }

    disk.outline.reserve(segments);
    disk.triangles.reserve(static_cast<std::size_t>(segments) * 3);
    const double step = 2.0 * std::numbers::pi / segments;
    for (unsigned i = 0; i < segments; ++i)
    {
        const double angle = i * step;
        disk.outline.emplace_back(static_cast<float>(radius * std::cos(angle)), 0.0f,
                                  static_cast<float>(-radius * std::sin(angle)));
    }

    // 中心から外周へ三角形を張り、最後の面で外周の先頭へ戻る。
    for (unsigned i = 0; i < segments; ++i)
    {
        disk.triangles.insert(disk.triangles.end(),
            {Vector3{0.0f, 0.0f, 0.0f}, disk.outline[i], disk.outline[(i + 1) % segments]});
    }
    return disk;
}

std::vector<Vector3> MakeGridXZ(const Vector2& min, const Vector2& max,
                               unsigned xDivisions, unsigned zDivisions, float y)
{
    std::vector<Vector3> lines;
    if (!std::isfinite(min.x) || !std::isfinite(min.y) ||
        !std::isfinite(max.x) || !std::isfinite(max.y) || !std::isfinite(y) ||
        min.x >= max.x || min.y >= max.y || xDivisions == 0 || zDivisions == 0)
    {
        return lines;
    }

    const std::size_t xLineCount = static_cast<std::size_t>(xDivisions) + 1;
    const std::size_t zLineCount = static_cast<std::size_t>(zDivisions) + 1;
    lines.reserve((xLineCount + zLineCount) * 2);
    for (std::size_t i = 0; i < zLineCount; ++i)
    {
        const float z = static_cast<float>(std::lerp(static_cast<double>(min.y),
            static_cast<double>(max.y), static_cast<double>(i) / zDivisions));
        lines.emplace_back(min.x, y, z);
        lines.emplace_back(max.x, y, z);
    }
    for (std::size_t i = 0; i < xLineCount; ++i)
    {
        const float x = static_cast<float>(std::lerp(static_cast<double>(min.x),
            static_cast<double>(max.x), static_cast<double>(i) / xDivisions));
        lines.emplace_back(x, y, min.y);
        lines.emplace_back(x, y, max.y);
    }
    return lines;
}

TetrahedronGeometry MakeTetrahedron(float radius)
{
    if (!std::isfinite(radius) || radius <= 0.0f)
    {
        return {};
    }

    // 立方体の互い違いの頂点を選ぶと、6辺の長さが等しくなる。
    const float s = radius / std::sqrt(3.0f);
    const Vector3 a{ s,  s,  s};
    const Vector3 b{-s, -s,  s};
    const Vector3 c{-s,  s, -s};
    const Vector3 d{ s, -s, -s};
    return {
        {a, b, a, c, a, d, b, c, b, d, c, d},
        {a, c, b, a, b, d, a, d, c, b, c, d},
    };
}

std::vector<Vector3> MakeBox(const Vector3& size)
{
    if (!std::isfinite(size.x) || !std::isfinite(size.y) || !std::isfinite(size.z) ||
        size.x <= 0.0f || size.y <= 0.0f || size.z <= 0.0f)
    {
        return {};
    }

    const auto [x, y, z] = size * 0.5f;
    const std::array<Vector3, 8> corners{
        Vector3{-x, y, -z}, Vector3{-x, y, z}, Vector3{x, y, z}, Vector3{x, y, -z},
        Vector3{-x, -y, -z}, Vector3{-x, -y, z}, Vector3{x, -y, z}, Vector3{x, -y, -z},
    };
    constexpr unsigned faces[][4] = {
        {0, 1, 2, 3}, {1, 0, 4, 5}, {2, 1, 5, 6},
        {3, 2, 6, 7}, {0, 3, 7, 4}, {7, 6, 5, 4},
    };
    std::vector<Vector3> triangles;
    triangles.reserve(36);
    for (const auto& [a, b, c, d] : faces)
    {
        triangles.insert(triangles.end(), {corners[a], corners[b], corners[c],
                                           corners[a], corners[c], corners[d]});
    }
    return triangles;
}

} // namespace toy::geometry
