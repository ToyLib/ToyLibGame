#include "Physics/SensorComponent.h"
#include "Physics/PhysWorld.h"
#include "Engine/Core/Application.h"
#include "Engine/Core/Actor.h"

namespace toy {

SensorComponent::SensorComponent(Actor* owner, int order)
    : Component(owner, order)
{
}

SensorComponent::SensorComponent(Actor* owner, const Desc& d, int order)
    : Component(owner, order)
    , mDesc(d)
{
}

void SensorComponent::OnUpdate(float)
{
    auto* phys = GetOwner()->GetApp()->GetPhysWorld();
    if (!phys)
    {
        mHits.clear();
        return;
    }
    // 所有者の現在の姿勢から視界を組み立てる。近距離の遮蔽条件は通常の視野とは別に渡す。
    ViewQueryDesc q;
    q.origin       = GetOwner()->GetPosition();
    q.forward      = GetOwner()->GetForward();
    q.fovRad       = mDesc.fovRad;
    q.maxDist      = mDesc.maxDist;
    q.filter       = mDesc.filter;
    q.losBlockMask = mDesc.losBlock;
    q.requireLOS   = mDesc.requireLOS;
    q.ignoreActor  = GetOwner();
    q.nearOverrideDist = mDesc.nearOverrideDist;
    q.nearOverrideRequireLOS = mDesc.nearOverrideRequireLOS;

    phys->Queries().View(q, mHits);
}

} // namespace toy
