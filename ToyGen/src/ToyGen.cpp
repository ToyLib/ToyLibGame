#include "ToyGen/ToyGen.h"

#include "Asset/AssetManager.h"
#include "Asset/Geometry/Mesh.h"
#include "Asset/Geometry/VertexArray.h"
#include "Asset/Material/Material.h"
#include "Engine/Core/Actor.h"
#include "Engine/Core/Application.h"
#include "Graphics/Mesh/MeshComponent.h"
#include "Graphics/Mesh/UnlitMeshComponent.h"
#include "Render/IRenderer.h"

#include <cmath>
#include <iostream>
#include <numbers>
#include <vector>

namespace toygen {
namespace {

constexpr unsigned Segments = 64;
constexpr float Tau = 2.0f * std::numbers::pi_v<float>;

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

class LitGeometry final : public toy::VisualComponent
{
public:
    LitGeometry(toy::Actor* actor, std::shared_ptr<toy::VertexArray> geometry,
                std::shared_ptr<toy::Material> material)
        : VisualComponent(actor, 100, toy::VisualLayer::Object3D),
          mGeometry(std::move(geometry)), mMaterial(std::move(material))
    {
    }

    void GatherRenderItems(toy::RenderQueue& queue) override
    {
        if (!IsVisible())
        {
            return;
        }
        auto* renderer = GetOwner()->GetApp()->GetRenderer();
        toy::RenderItem item{};
        item.type = toy::RenderItemType::Mesh;
        item.dispatch = toy::GetDispatch(item.type);
        item.pipeline = renderer->GetPipelineHandle("Mesh");
        item.geometry.ptr = mGeometry.get();
        item.indexCount = static_cast<int>(mGeometry->GetNumIndices());
        item.material = renderer->ToHandle(mMaterial);
        item.texture = renderer->ToHandle(mMaterial->GetDiffuseMap());
        item.world = GetOwner()->GetRenderWorldTransform();
        item.viewProj = renderer->GetViewProjMatrix();
        item.layer = GetLayer();
        item.drawOrder = GetDrawOrder();
        item.cull = toy::CullMode::Back;
        item.payloadIndex = queue.PushMeshPayload({});
        queue.Push(item);
    }

private:
    std::shared_ptr<toy::VertexArray> mGeometry;
    std::shared_ptr<toy::Material> mMaterial;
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

VisualSource AttachVisual(toy::Actor& actor, std::shared_ptr<toy::VertexArray> geometry,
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
            return VisualSource::Model;
        }
        std::cerr << "[ToyGen] Cannot load model '" << appearance.modelPath
                  << "'; using procedural geometry.\n";
    }
    if (!geometry)
    {
        return VisualSource::None;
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
        actor.CreateComponent<LitGeometry>(std::move(geometry), std::move(material));
    }
    else
    {
        auto* visual = actor.CreateComponent<toy::UnlitMeshComponent>();
        visual->SetVertexArray(std::move(geometry));
        visual->SetTexture(std::move(texture));
        visual->SetStyle({.color = color});
    }
    return source;
}

} // namespace toygen
