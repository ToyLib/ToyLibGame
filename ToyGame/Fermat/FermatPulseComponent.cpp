#include "FermatPulseComponent.h"
#include "FermatPalette.h"

#include "Asset/AssetManager.h"
#include "Asset/Geometry/VertexArray.h"
#include "Asset/Material/Texture.h"
#include "Engine/Core/Actor.h"
#include "Engine/Core/Application.h"
#include "Render/IRenderer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace fermat {
namespace {

constexpr std::size_t MaxPulses = 16;

std::shared_ptr<toy::Texture> MakeHaloTexture()
{
    constexpr int size = 64;
    std::array<std::uint8_t, size * size * 4> pixels{};
    for (int y = 0; y < size; ++y)
    {
        for (int x = 0; x < size; ++x)
        {
            const float u = (2.0f * x + 1.0f) / size - 1.0f;
            const float v = (2.0f * y + 1.0f) / size - 1.0f;
            const float falloff = std::max(0.0f, 1.0f - u * u - v * v);
            const auto offset = (y * size + x) * 4;
            const auto intensity = static_cast<std::uint8_t>(std::lround(255.0f * falloff * falloff * falloff));
            // 加算合成（ONE + ONE）はRGBを直接足すため、光の縁ではRGBを黒に近づける。
            pixels[offset] = intensity;
            pixels[offset + 1] = intensity;
            pixels[offset + 2] = intensity;
            pixels[offset + 3] = intensity;
        }
    }

    auto texture = std::make_shared<toy::Texture>();
    return texture->CreateFromPixels(pixels.data(), size, size, true) ? texture : nullptr;
}

std::shared_ptr<toy::VertexArray> MakePulseRing()
{
    constexpr unsigned segments = 40;
    std::vector<float> vertices;
    std::vector<unsigned int> indices;
    vertices.reserve(segments * 2 * 8);
    indices.reserve(segments * 6);
    for (unsigned i = 0; i < segments; ++i)
    {
        const float angle = 2.0f * std::numbers::pi_v<float> * i / segments;
        const float x = std::cos(angle);
        const float z = std::sin(angle);
        vertices.insert(vertices.end(), {x, 0.0f, z, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f,
                                        x * 0.84f, 0.0f, z * 0.84f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f});
        const unsigned outer = i * 2;
        const unsigned next = ((i + 1) % segments) * 2;
        indices.insert(indices.end(), {outer, next, outer + 1, next, next + 1, outer + 1});
    }
    return std::make_shared<toy::VertexArray>(vertices.data(), segments * 2, indices.data(),
                                              static_cast<unsigned int>(indices.size()));
}

} // namespace

FermatPulseComponent::FermatPulseComponent(toy::Actor* owner)
    : toy::VisualComponent(owner, 104, toy::VisualLayer::Object3D)
{
    mVertexArray = MakePulseRing();
    SetTexture(owner->GetApp()->GetAssetManager()->GetWhite1x1Texture());
    mHaloTexture = MakeHaloTexture();
    mPulses.reserve(MaxPulses);
}

void FermatPulseComponent::AddDiscovery(const FermatPoint& point)
{
    if (mPulses.size() == MaxPulses)
    {
        // 発見が集中して表示上限に達した場合は、完全一致点の波紋を優先して残す。
        const auto near = std::find_if(mPulses.begin(), mPulses.end(), [](const Pulse& pulse)
        {
            return !pulse.exact;
        });
        if (near == mPulses.end() && !point.exact)
        {
            return;
        }
        mPulses.erase(near == mPulses.end() ? mPulses.begin() : near);
    }

    const auto& color = point.exact ? ExactColor :
        (point.sign == ResidualSign::Positive ? PositiveColor : NegativeColor);
    mPulses.push_back({
        Vector3{static_cast<float>(point.a), static_cast<float>(point.c) + 0.06f, static_cast<float>(point.b)},
        color, 0.0f, point.exact ? 1.35f : 0.55f, point.exact ? 2.8f : 1.35f, point.exact
    });
}

void FermatPulseComponent::Clear()
{
    mPulses.clear();
}

void FermatPulseComponent::Update(float deltaTime)
{
    for (auto& pulse : mPulses)
    {
        pulse.age += deltaTime;
    }
    std::erase_if(mPulses, [](const Pulse& pulse) { return pulse.age >= pulse.duration; });
}

void FermatPulseComponent::GatherRenderItems(toy::RenderQueue& queue)
{
    if (!IsVisible() || mPulses.empty() || mPresentationOpacity <= 0.0f)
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
    draw.viewProj = renderer->GetViewProjMatrix();
    draw.blend = toy::BlendMode::Alpha;
    draw.cull = toy::CullMode::None;
    draw.depthWrite = false;
    draw.geometry.ptr = mVertexArray.get();
    draw.indexCount = static_cast<int>(mVertexArray->GetNumIndices());

    auto halo = draw;
    halo.geometry = renderer->GetSurfaceQuadHandle();
    halo.texture = renderer->ToHandle(mHaloTexture);
    halo.indexCount = 6;
    halo.blend = toy::BlendMode::Additive;
    const auto& invView = renderer->GetInvViewMatrix();
    const auto forward = invView.GetZAxis();
    // 光はカメラを向く板に描き、波紋のリングは水平面のまま広げる。
    const auto facing = Matrix4::CreateFromAxes(invView.GetXAxis(), invView.GetYAxis(), forward);

    for (const auto& pulse : mPulses)
    {
        const float remaining = 1.0f - pulse.age / pulse.duration;
        const float radius = 0.36f + pulse.reach * (1.0f - remaining * remaining);

        if (mHaloTexture)
        {
            const float extent = (pulse.exact ? 2.8f : 1.65f) * (1.0f + 0.55f * (1.0f - remaining));
            const float opacity = (pulse.exact ? 0.76f : 0.62f) * remaining * mPresentationOpacity;
            const auto center = pulse.position - forward * 0.12f;
            halo.world = Matrix4::CreateScale(extent) * facing * Matrix4::CreateTranslation(center);
            halo.payloadIndex = queue.PushUnlitQuad({true, pulse.color * opacity, opacity, true});
            queue.Push(halo);
        }

        const auto position = Matrix4::CreateTranslation(pulse.position);
        // 完全一致点には少し前の半径でもう1本描き、遅れて広がる波紋を作る。
        constexpr float trailDelay = 0.14f;
        if (pulse.exact && pulse.age > trailDelay)
        {
            const float past = remaining + trailDelay / pulse.duration;
            const float trailRadius = 0.36f + pulse.reach * (1.0f - past * past);
            draw.world = Matrix4::CreateScale(trailRadius) * position;
            draw.payloadIndex = queue.PushUnlitQuad(
                {true, pulse.color, 0.18f * remaining * remaining * mPresentationOpacity, true});
            queue.Push(draw);
        }

        draw.world = Matrix4::CreateScale(radius) * position;
        draw.payloadIndex = queue.PushUnlitQuad(
            {true, pulse.color, 0.92f * remaining * remaining * mPresentationOpacity, true});
        queue.Push(draw);
    }
}

} // namespace fermat
