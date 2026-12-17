#include "Environment/OceanComponent.h"
#include "Engine/Core/Actor.h"
#include "Engine/Core/Application.h"
#include "Render/IRenderer.h"
#include "Render/RenderQueue.h"

namespace toy {

OceanComponent::OceanComponent(Actor* owner, int drawOrder)
    : GroundPlaneComponent(owner, drawOrder)
{
    SetDeepColor(mSurface.deepColor);
}

void OceanComponent::SetWindDirection(const Vector2& direction)
{
    if (direction.LengthSq() > Math::NearZeroEpsilon)
        mSurface.wind = Vector2::Normalize(direction);
}

void OceanComponent::Update(float deltaTime)
{
    mSurface.time += deltaTime * mWaveSpeed;
}

void OceanComponent::PreviewSurface(const OceanPayload& surface, float elapsed)
{
    const float time = mPreview ? mPreview->time : mSurface.time;
    mPreview = surface;
    mPreview->time = time + elapsed;
}

void OceanComponent::PrepareSurface(RenderItem& item, RenderQueue& queue)
{
    auto surface = mPreview.value_or(mSurface);
    if (!mPreview) surface.deepColor = SurfaceColor();
    surface.fog = FogEnabled() ? 1.f : 0.f;
    item.type = RenderItemType::Ocean;
    item.payloadIndex = queue.PushOceanPayload(surface);
    item.pipeline = GetOwner()->GetApp()->GetRenderer()->GetPipelineHandle("Ocean");
}

} // namespace toy
