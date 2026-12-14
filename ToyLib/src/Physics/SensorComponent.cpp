#include "Physics/SensorComponent.h"
#include "Physics/PhysWorld.h"
#include "Engine/Core/Application.h"
#include "Engine/Core/Actor.h"
#include "Physics/ColliderComponent.h"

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

void SensorComponent::Update(float)
{
    auto* phys = GetOwner()->GetApp()->GetPhysWorld();
    if (!phys)
    {
        return;
    }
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


    phys->QueryView(q, mHits);
    if (!mDesc.updateTargetState) return;

    mPrev.swap(mCurr);
    mCurr.clear();
    for (auto& h : mHits)
    {
        mCurr.push_back(h.collider);
    }

    // Enter
    for (auto* c : mCurr)
    {
        if (std::find(mPrev.begin(), mPrev.end(), c) == mPrev.end())
        {
            c->SetTargetState(TargetState::Candidate);
        }
    }

    // Leave
    for (auto* c : mPrev)
    {
        if (std::find(mCurr.begin(), mCurr.end(), c) == mCurr.end() && phys->HasCollider(c))
        {
            c->SetTargetState(TargetState::None);
        }
    }
}

} // namespace toy
