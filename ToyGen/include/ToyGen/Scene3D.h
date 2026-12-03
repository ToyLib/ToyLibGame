#pragma once

#include "ToyGen/ToyGen.h"
#include "Asset/Geometry/VertexArray.h"

#include <limits>
#include <vector>

namespace toygen {

// Counterclockwise triangles with flat normals. Each triangle owns its vertices.
inline std::shared_ptr<toy::VertexArray> MakeFlatMesh(std::span<const Vector3> triangles)
{
    if (triangles.empty() || triangles.size() % 3 != 0 ||
        triangles.size() > std::numeric_limits<unsigned>::max())
    {
        return {};
    }
    std::vector<float> vertices;
    std::vector<unsigned> indices;
    vertices.reserve(triangles.size() * 8);
    indices.reserve(triangles.size());
    for (std::size_t i = 0; i < triangles.size(); i += 3)
    {
        const auto normal = Vector3::Cross(triangles[i + 1] - triangles[i],
                                          triangles[i + 2] - triangles[i]);
        if (normal.LengthSq() <= 1.0e-12f)
        {
            continue;
        }
        const auto direction = Vector3::Normalize(normal);
        for (std::size_t j = 0; j < 3; ++j)
        {
            const auto& point = triangles[i + j];
            vertices.insert(vertices.end(), {point.x, point.y, point.z,
                                              direction.x, direction.y, direction.z, 0.0f, 0.0f});
            indices.push_back(static_cast<unsigned>(indices.size()));
        }
    }
    if (indices.empty())
    {
        return {};
    }
    return std::make_shared<toy::VertexArray>(vertices.data(), static_cast<unsigned>(indices.size()),
                                              indices.data(), static_cast<unsigned>(indices.size()));
}

} // namespace toygen
