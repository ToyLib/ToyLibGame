#include "FermatFieldComponent.h"
#include "FermatPalette.h"
#include "Math/LatticePoints.h"

#include "Asset/AssetManager.h"
#include "Asset/Geometry/VertexArray.h"
#include "Engine/Core/Actor.h"
#include "Engine/Core/Application.h"
#include "Render/IRenderer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace fermat {
namespace {

constexpr int IntensityLevels = 5;

struct Geometry
{
    std::vector<float> vertices;
    std::vector<unsigned int> indices;
    unsigned int vertexCount = 0;

    void AddVertex(float x, float y, float z)
    {
        vertices.insert(vertices.end(), {x, y, z, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f});
        ++vertexCount;
    }

    std::shared_ptr<toy::VertexArray> Upload() const
    {
        return std::make_shared<toy::VertexArray>(
            vertices.data(), vertexCount, indices.data(), static_cast<unsigned int>(indices.size()));
    }
};

void AddMarker(Geometry& geometry, const FermatPoint& point, float radius)
{
    const auto a = static_cast<float>(point.a);
    const auto b = static_cast<float>(point.b);
    const auto c = static_cast<float>(point.c);
    const auto base = geometry.vertexCount;
    geometry.AddVertex(a + radius, c - radius, b - radius);
    geometry.AddVertex(a - radius, c - radius, b - radius);
    geometry.AddVertex(a, c - radius, b + radius);
    geometry.AddVertex(a, c + radius, b);
    geometry.indices.insert(geometry.indices.end(), {
        base, base + 1, base + 2, base, base + 2, base + 3,
        base + 2, base + 1, base + 3, base + 1, base, base + 3});
}

std::shared_ptr<toy::VertexArray> MakeGrid()
{
    Geometry geometry;
    constexpr float floor = 0.95f;
    constexpr float limit = static_cast<float>(DisplayRange);
    for (std::uint64_t i = 1; i <= DisplayRange; ++i)
    {
        const float coordinate = static_cast<float>(i);
        const auto vertex = geometry.vertexCount;
        geometry.AddVertex(1.0f, floor, coordinate);
        geometry.AddVertex(limit, floor, coordinate);
        geometry.AddVertex(coordinate, floor, 1.0f);
        geometry.AddVertex(coordinate, floor, limit);
        geometry.indices.insert(geometry.indices.end(), {vertex, vertex + 1, vertex + 2, vertex + 3});
    }
    return geometry.Upload();
}

} // namespace

FermatFieldComponent::FermatFieldComponent(toy::Actor* owner)
    : toy::VisualComponent(owner, 100, toy::VisualLayer::Object3D)
    , mGrid(MakeGrid())
{
    SetTexture(owner->GetApp()->GetAssetManager()->GetWhite1x1Texture());
    mSurface = BuildSurface(mExponent, 48);
    BuildLattice(false);
}

void FermatFieldComponent::SetExponent(unsigned exponent)
{
    if (exponent == mExponent || exponent < math::MinExponent || exponent > math::MaxExponent)
    {
        return;
    }

    // The previous frame can still reference these vertex buffers on Vulkan.
    GetOwner()->GetApp()->GetRenderer()->WaitIdle();
    mExponent = exponent;
    mNearBatches.clear();
    mAllBatches.clear();
    mExact.reset();
    mSurface = BuildSurface(mExponent, 48);
    BuildLattice(false);
    if (mMode == LatticeMode::All)
    {
        BuildLattice(true);
    }
}

void FermatFieldComponent::SetPresentation(float morph, float latticeOpacity, float exactOpacity)
{
    mLatticeOpacity = latticeOpacity;
    mExactOpacity = exactOpacity;
    mMorphStep = static_cast<unsigned>(std::lround(std::clamp(morph, 0.0f, 1.0f) * MorphSteps));
    if (mShowSurface && mMorphStep != 0 && !mMorphSurfaces[mMorphStep].fill)
    {
        const double exponent = 2.0 + static_cast<double>(mMorphStep) / MorphSteps;
        mMorphSurfaces[mMorphStep] = BuildSurface(exponent, 24);
    }
}

FermatFieldComponent::SurfaceMeshes FermatFieldComponent::BuildSurface(double exponent, unsigned subdivisions)
{
    Geometry geometry;
    std::vector<unsigned int> wireIndices;
    const unsigned stride = subdivisions + 1;
    const unsigned wireSpacing = subdivisions / 8;
    const float step = static_cast<float>(DisplayRange - 1) / subdivisions;
    geometry.vertices.reserve(stride * stride * 8);
    geometry.indices.reserve(subdivisions * subdivisions * 6);
    wireIndices.reserve(4 * (subdivisions / wireSpacing + 1) * subdivisions);
    for (unsigned i = 0; i <= subdivisions; ++i)
    {
        for (unsigned j = 0; j <= subdivisions; ++j)
        {
            const float a = 1.0f + i * step;
            const float b = 1.0f + j * step;
            const auto vertex = geometry.vertexCount;
            geometry.AddVertex(a, static_cast<float>(math::CalculateIdealC(a, b, exponent)), b);
            if (i % wireSpacing == 0 && j < subdivisions)
            {
                wireIndices.insert(wireIndices.end(), {vertex, vertex + 1});
            }
            if (j % wireSpacing == 0 && i < subdivisions)
            {
                wireIndices.insert(wireIndices.end(), {vertex, vertex + stride});
            }
        }
    }

    for (unsigned int i = 0; i < subdivisions; ++i)
    {
        for (unsigned int j = 0; j < subdivisions; ++j)
        {
            const auto v = i * stride + j;
            geometry.indices.insert(geometry.indices.end(), {
                v, v + 1, v + stride, v + 1, v + stride + 1, v + stride});
        }
    }
    auto wire = std::make_shared<toy::VertexArray>(
        geometry.vertices.data(), geometry.vertexCount, wireIndices.data(),
        static_cast<unsigned int>(wireIndices.size()));
    return {geometry.Upload(), std::move(wire)};
}

void FermatFieldComponent::CycleLatticeMode()
{
    switch (mMode)
    {
        case LatticeMode::NearSurface:
            SetLatticeMode(LatticeMode::Exact);
            break;
        case LatticeMode::Exact:
            SetLatticeMode(LatticeMode::All);
            break;
        case LatticeMode::All:
            SetLatticeMode(LatticeMode::NearSurface);
            break;
    }
}

void FermatFieldComponent::SetLatticeMode(LatticeMode mode)
{
    if (mode == LatticeMode::All && mAllBatches.empty())
    {
        BuildLattice(true);
    }
    mMode = mode;
}

std::string_view FermatFieldComponent::GetLatticeModeName() const
{
    switch (mMode)
    {
        case LatticeMode::NearSurface: return "NEAR SURFACE";
        case LatticeMode::Exact: return "EXACT";
        case LatticeMode::All: return "ALL";
    }
    return {};
}

void FermatFieldComponent::BuildLattice(bool allPoints)
{
    const auto points = allPoints ? CollectAllLatticePoints(mExponent) : CollectNearSurfacePoints(mExponent);
    std::array<std::array<Geometry, IntensityLevels>, 2> bins;
    Geometry exact;
    std::size_t exactCount = 0;
    for (const auto& point : points)
    {
        if (point.exact)
        {
            if (!allPoints)
            {
                AddMarker(exact, point, 0.26f);
                ++exactCount;
            }
            continue;
        }
        const float intensity = static_cast<float>(math::CalculateIntensity(point.distance));
        const int level = static_cast<int>(std::lround(intensity * (IntensityLevels - 1)));
        const int sign = point.sign == ResidualSign::Positive ? 0 : 1;
        AddMarker(bins[sign][level], point, 0.09f + 0.10f * intensity);
    }

    const std::array colors{PositiveColor, NegativeColor};
    auto& batches = allPoints ? mAllBatches : mNearBatches;
    for (std::size_t sign = 0; sign < bins.size(); ++sign)
    {
        for (int level = 0; level < IntensityLevels; ++level)
        {
            const auto& geometry = bins[sign][level];
            if (geometry.vertexCount > 0)
            {
                const float opacity = 0.20f + 0.75f * level / (IntensityLevels - 1);
                batches.push_back({geometry.Upload(), colors[sign], opacity});
            }
        }
    }
    if (!allPoints)
    {
        mExactCount = exactCount;
        mExact = exactCount > 0 ? exact.Upload() : nullptr;
    }
}

void FermatFieldComponent::GatherRenderItems(toy::RenderQueue& queue)
{
    if (!IsVisible())
    {
        return;
    }

    auto* renderer = GetOwner()->GetApp()->GetRenderer();
    toy::RenderItem draw{};
    draw.type = toy::RenderItemType::UnlitQuad;
    draw.dispatch = toy::GetDispatch(draw.type);
    draw.pipeline = renderer->GetPipelineHandle("UnlitQuad");
    draw.texture = renderer->ToHandle(GetTexture());
    draw.layer = GetLayer();
    draw.drawOrder = GetDrawOrder();
    draw.world = GetOwner()->GetWorldTransform();
    draw.viewProj = renderer->GetViewProjMatrix();
    draw.cull = toy::CullMode::None;
    draw.blend = toy::BlendMode::Alpha;

    const auto submit = [&](toy::VertexArray& geometry, const Vector3& color, float opacity)
    {
        draw.geometry.ptr = &geometry;
        draw.indexCount = static_cast<int>(geometry.GetNumIndices());
        draw.payloadIndex = queue.PushUnlitQuad({true, color, opacity, true});
        queue.Push(draw);
    };

    const auto submitWire = [&](toy::VertexArray& geometry, const Vector3& color, int drawOrder)
    {
        auto wire = draw;
        wire.drawOrder = drawOrder;
        wire.type = toy::RenderItemType::Debug;
        wire.dispatch = toy::GetDispatch(wire.type);
        wire.pipeline = renderer->GetPipelineHandle("UnlitWire");
        wire.texture = {};
        wire.topology = toy::PrimitiveTopology::Lines;
        wire.geometry.ptr = &geometry;
        wire.indexCount = static_cast<int>(geometry.GetNumIndices());
        wire.depthWrite = false;
        wire.payloadIndex = queue.PushDebugPayload({color, 1.0f});
        queue.Push(wire);
    };

    if (mShowGrid)
    {
        submitWire(*mGrid, Vector3{0.12f, 0.17f, 0.24f}, GetDrawOrder() - 1);
    }

    if (mMode != LatticeMode::Exact && mLatticeOpacity > 0.0f)
    {
        const auto& batches = mMode == LatticeMode::All ? mAllBatches : mNearBatches;
        for (const auto& batch : batches)
        {
            submit(*batch.geometry, batch.color, batch.opacity * mLatticeOpacity);
        }
    }

    if (mShowSurface)
    {
        const auto& surface = mMorphStep != 0 && mMorphSurfaces[mMorphStep].fill
            ? mMorphSurfaces[mMorphStep] : mSurface;
        draw.drawOrder = GetDrawOrder() + 1;
        draw.depthWrite = false;
        submit(*surface.fill, Vector3{0.62f, 0.73f, 0.87f}, 0.20f);
        submitWire(*surface.wire, Vector3{0.27f, 0.36f, 0.48f}, GetDrawOrder() + 2);
    }

    if (mExact && mExactOpacity > 0.0f)
    {
        draw.drawOrder = GetDrawOrder() + 3;
        draw.depthWrite = mExactOpacity >= 1.0f;
        submit(*mExact, ExactColor, mExactOpacity);
    }
}

} // namespace fermat
