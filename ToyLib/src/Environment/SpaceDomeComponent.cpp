#include "Environment/SpaceDomeComponent.h"
#include "Render/RenderItemPayloads.h"
#include <cmath>

namespace toy {

SpaceDomeComponent::SpaceDomeComponent(Actor* owner, int drawOrder)
    : SkyDomeComponent(owner, drawOrder) {}

void SpaceDomeComponent::OnUpdate(float deltaTime)
{
    // 背景の回転だけを進める。長時間の再生で角度が増え続けないよう 1 周ごとに折り返す。
    mAngle = std::fmod(mAngle + deltaTime * mSettings.rotationSpeed, Math::TwoPi);
}

void SpaceDomeComponent::FillSkyPayload(SkyDomePayload& sky) const
{
    sky.space = true;
    sky.spaceAngle = mAngle;
    sky.spaceParams = Vector3(mSettings.starDensity, mSettings.starBrightness, mSettings.nebulaStrength);
}

} // namespace toy
