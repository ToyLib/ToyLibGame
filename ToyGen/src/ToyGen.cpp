#include "ToyGen/ToyGen.h"

#include "Asset/AssetManager.h"
#include "Asset/Geometry/Mesh.h"
#include "Asset/Geometry/VertexArray.h"
#include "Asset/Material/Material.h"
#include "Engine/Core/Actor.h"
#include "Engine/Core/Application.h"
#include "Graphics/Mesh/MeshComponent.h"
#include "Graphics/Mesh/UnlitMeshComponent.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <numbers>
#include <vector>

namespace toygen {
namespace {

constexpr unsigned Segments = 64;
constexpr float Tau = 2.0f * std::numbers::pi_v<float>;

bool ValidRadius(float radius)
{
    return std::isfinite(radius) && radius >= 0;
}

struct Geometry
{
    std::vector<float> vertices;
    std::vector<unsigned> indices;

    void Add(const Vector3& p, const Vector3& n, float u, float v)
    {
        vertices.insert(vertices.end(), {p.x, p.y, p.z, n.x, n.y, n.z, u, v});
    }

    std::shared_ptr<toy::VertexArray> Upload() const
    {
        return std::make_shared<toy::VertexArray>(vertices.data(),
            static_cast<unsigned>(vertices.size() / 8), indices.data(),
            static_cast<unsigned>(indices.size()));
    }
};

} // namespace

void Clock::Advance(double seconds)
{
    if (!mPaused && seconds > 0.0 && std::isfinite(seconds))
    {
        const double next = mTime + seconds * mRate;
        if (std::isfinite(next))
        {
            mTime = next;
        }
    }
}

void Clock::SetRate(double rate)
{
    if (rate > 0.0 && std::isfinite(rate))
    {
        mRate = rate;
    }
}

Substeps PlanSubsteps(float seconds, float maxStepSeconds, unsigned maxSteps)
{
    if (!std::isfinite(seconds) || seconds <= 0 || !std::isfinite(maxStepSeconds) ||
        maxStepSeconds <= 0 || maxSteps == 0)
    {
        return {};
    }

    const double stepLimit = maxStepSeconds;
    const double simulated = std::min<double>(seconds, stepLimit * maxSteps);
    const auto count = static_cast<unsigned>(
        std::min<double>(maxSteps, std::ceil(simulated / stepLimit)));
    return {count, static_cast<float>(simulated / count)};
}

bool PlatformTop::ContainsXZ(const Vector3& point) const
{
    return std::abs(point.x - center.x) <= halfWidth &&
           std::abs(point.z - center.z) <= halfDepth;
}

std::optional<Landing> FindLanding(const Vector3& from, const Vector3& to,
                                   std::span<const PlatformTop> platforms)
{
    if (!(from.y > to.y) || !std::isfinite(from.x) || !std::isfinite(from.y) ||
        !std::isfinite(from.z) || !std::isfinite(to.x) || !std::isfinite(to.y) ||
        !std::isfinite(to.z))
    {
        return std::nullopt;
    }

    std::optional<Landing> first;
    for (std::size_t i = 0; i < platforms.size(); ++i)
    {
        const auto& platform = platforms[i];
        const float height = platform.center.y;
        if (!(to.y <= height && height <= from.y) || (first && height <= first->position.y))
        {
            continue;
        }
        const double startHeight = from.y;
        const float fraction = static_cast<float>((startHeight - height) / (startHeight - to.y));
        const Vector3 hit{std::lerp(from.x, to.x, fraction), height,
                          std::lerp(from.z, to.z, fraction)};
        if (platform.ContainsXZ(hit))
        {
            first = Landing{i, hit};
        }
    }
    return first;
}

bool SpheresOverlap(const Vector3& a, float radiusA, const Vector3& b, float radiusB)
{
    if (!ValidRadius(radiusA) || !ValidRadius(radiusB))
    {
        return false;
    }

    const double dx = static_cast<double>(a.x) - b.x;
    const double dy = static_cast<double>(a.y) - b.y;
    const double dz = static_cast<double>(a.z) - b.z;
    const double reach = static_cast<double>(radiusA) + radiusB;
    return dx * dx + dy * dy + dz * dz <= reach * reach;
}

std::optional<double> SweepSpheres(const Vector3& aStart, const Vector3& aEnd, float radiusA,
                                   const Vector3& bStart, const Vector3& bEnd, float radiusB)
{
    if (!ValidRadius(radiusA) || !ValidRadius(radiusB))
    {
        return std::nullopt;
    }

    const double x = static_cast<double>(aStart.x) - bStart.x;
    const double y = static_cast<double>(aStart.y) - bStart.y;
    const double z = static_cast<double>(aStart.z) - bStart.z;
    const double dx = (static_cast<double>(aEnd.x) - bEnd.x) - x;
    const double dy = (static_cast<double>(aEnd.y) - bEnd.y) - y;
    const double dz = (static_cast<double>(aEnd.z) - bEnd.z) - z;
    const double reach = static_cast<double>(radiusA) + radiusB;
    const double speedSq = dx * dx + dy * dy + dz * dz;
    const double distanceSq = x * x + y * y + z * z;
    if (!std::isfinite(distanceSq) || !std::isfinite(speedSq))
    {
        return std::nullopt;
    }
    if (distanceSq <= reach * reach)
    {
        return 0.0;
    }

    const double toward = -(x * dx + y * dy + z * dz);
    if (toward <= 0.0)
    {
        return std::nullopt;
    }

    // The cross product avoids subtracting two large along-path distances.
    const double crossX = y * dz - z * dy;
    const double crossY = z * dx - x * dz;
    const double crossZ = x * dy - y * dx;
    const double discriminant = speedSq * (reach * reach) -
        (crossX * crossX + crossY * crossY + crossZ * crossZ);
    if (discriminant < 0.0)
    {
        return std::nullopt;
    }

    const double contact = (distanceSq - reach * reach) / (toward + std::sqrt(discriminant));
    return contact <= 1.0 ? std::optional{contact} : std::nullopt;
}

std::shared_ptr<toy::VertexArray> MakeSphere()
{
    Geometry mesh;
    constexpr unsigned Stacks = 32;
    for (unsigned row = 0; row <= Stacks; ++row)
    {
        const float v = static_cast<float>(row) / Stacks;
        const float latitude = v * std::numbers::pi_v<float>;
        for (unsigned column = 0; column <= Segments; ++column)
        {
            const float u = static_cast<float>(column) / Segments;
            const float longitude = u * Tau;
            const Vector3 point{std::sin(latitude) * std::cos(longitude),
                                std::cos(latitude),
                                std::sin(latitude) * std::sin(longitude)};
            mesh.Add(point, point, u, v);
            if (row < Stacks && column < Segments)
            {
                const unsigned a = row * (Segments + 1) + column;
                const unsigned b = a + Segments + 1;
                mesh.indices.insert(mesh.indices.end(), {a, a + 1, b, a + 1, b + 1, b});
            }
        }
    }
    return mesh.Upload();
}

std::shared_ptr<toy::VertexArray> MakeRing(float innerRadius, float outerRadius)
{
    if (!std::isfinite(innerRadius) || !std::isfinite(outerRadius) ||
        innerRadius < 0.0f || outerRadius <= innerRadius)
    {
        return {};
    }
    Geometry mesh;
    for (unsigned i = 0; i <= Segments; ++i)
    {
        const float u = static_cast<float>(i) / Segments;
        const Vector3 direction{std::cos(u * Tau), 0.0f, std::sin(u * Tau)};
        mesh.Add(direction * innerRadius, Vector3::UnitY, u, 0.0f);
        mesh.Add(direction * outerRadius, Vector3::UnitY, u, 1.0f);
        if (i < Segments)
        {
            const unsigned a = i * 2;
            mesh.indices.insert(mesh.indices.end(), {a, a + 2, a + 1, a + 1, a + 2, a + 3});
        }
    }
    return mesh.Upload();
}

std::shared_ptr<toy::VertexArray> MakeFlatMesh(std::span<const Vector3> triangles)
{
    if (triangles.empty() || triangles.size() % 3 != 0 ||
        triangles.size() > std::numeric_limits<unsigned>::max())
    {
        return {};
    }

    Geometry mesh;
    mesh.vertices.reserve(triangles.size() * 8);
    mesh.indices.reserve(triangles.size());
    for (std::size_t i = 0; i < triangles.size(); i += 3)
    {
        const auto normal = Vector3::Cross(triangles[i + 1] - triangles[i],
                                          triangles[i + 2] - triangles[i]);
        const float lengthSq = normal.LengthSq();
        if (!std::isfinite(lengthSq) || lengthSq <= 1.0e-12f)
        {
            continue;
        }

        const auto direction = Vector3::Normalize(normal);
        const auto first = static_cast<unsigned>(mesh.indices.size());
        for (std::size_t j = 0; j < 3; ++j)
        {
            mesh.Add(triangles[i + j], direction, 0.0f, 0.0f);
        }
        // ToyLib's +Z view space needs reversed indices for the outward faces.
        mesh.indices.insert(mesh.indices.end(), {first, first + 2, first + 1});
    }
    return mesh.indices.empty() ? nullptr : mesh.Upload();
}

std::shared_ptr<toy::VertexArray> MakeBox(const Vector3& size)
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
    return MakeFlatMesh(triangles);
}

void ObjectVisual::SetPosition(const Vector3& position) const
{
    if (mVisual)
    {
        mVisual->GetOwner()->SetPosition(position);
    }
}

void ObjectVisual::SetRotation(const Quaternion& rotation) const
{
    if (mVisual)
    {
        mVisual->GetOwner()->SetRotation(rotation);
    }
}

void ObjectVisual::SetVisible(bool visible) const
{
    if (mVisual)
    {
        mVisual->SetVisible(visible);
    }
}

ObjectVisual AttachObjectVisual(toy::Actor& actor, std::shared_ptr<toy::VertexArray> geometry,
                                const Appearance& appearance)
{
    auto* assets = actor.GetApp()->GetAssetManager();
    if (!appearance.modelPath.empty())
    {
        auto model = assets->GetMesh(appearance.modelPath);
        if (model && !model->GetVertexArray().empty())
        {
            auto* visual = actor.CreateComponent<toy::MeshComponent>();
            visual->SetMesh(std::move(model));
            return ObjectVisual(*visual, VisualSource::Model);
        }
        std::cerr << "[ToyGen] Cannot load model '" << appearance.modelPath
                  << "'; using procedural geometry.\n";
    }
    if (!geometry)
    {
        return {};
    }

    std::shared_ptr<toy::Texture> texture;
    if (!appearance.texturePath.empty())
    {
        texture = assets->GetTexture(appearance.texturePath);
        if (!texture)
        {
            std::cerr << "[ToyGen] Cannot load texture '" << appearance.texturePath
                      << "'; using procedural color.\n";
        }
    }
    const auto source = texture ? VisualSource::Texture : VisualSource::Procedural;
    const auto color = texture ? Vector3{1.0f, 1.0f, 1.0f} : appearance.color;
    if (appearance.lit)
    {
        auto material = std::make_shared<toy::Material>();
        material->SetDiffuseColor(color);
        material->SetDiffuseMap(std::move(texture));
        material->SetSpecPower(24.0f);
        auto* visual = actor.CreateComponent<toy::MeshComponent>();
        if (!visual->SetGeometry(std::move(geometry), std::move(material)))
        {
            actor.RemoveComponent(visual);
            return {};
        }
        visual->SetEnableShadow(false);
        return ObjectVisual(*visual, source);
    }

    auto* visual = actor.CreateComponent<toy::UnlitMeshComponent>();
    visual->SetVertexArray(std::move(geometry));
    visual->SetTexture(std::move(texture));
    visual->SetStyle({.color = color});
    return ObjectVisual(*visual, source);
}

VisualSource AttachVisual(toy::Actor& actor, std::shared_ptr<toy::VertexArray> geometry,
                          const Appearance& appearance)
{
    return AttachObjectVisual(actor, std::move(geometry), appearance).Source();
}

} // namespace toygen
