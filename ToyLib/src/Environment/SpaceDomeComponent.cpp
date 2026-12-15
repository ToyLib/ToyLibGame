#include "Environment/SpaceDomeComponent.h"
#include "Render/RenderItemPayloads.h"
#include <cmath>

namespace toy {

SpaceDomeComponent::SpaceDomeComponent(Actor* owner, int drawOrder)
    : SkyDomeComponent(owner, drawOrder) {}

void SpaceDomeComponent::Update(float deltaTime)
{
    mAngle = std::fmod(mAngle + deltaTime * mSettings.rotationSpeed, Math::TwoPi);
}

void SpaceDomeComponent::FillSkyPayload(SkyDomePayload& sky) const
{
    sky.space = true;
    sky.spaceAngle = mAngle;
    sky.spaceParams = Vector3(mSettings.starDensity, mSettings.starBrightness, mSettings.nebulaStrength);
}

} // namespace toy
