#pragma once

#include <algorithm>

#include "KitBehavior/IAction.h"

namespace toy::kit {

// 出現位置の周囲に目的地を選び、指定された時間をかけて歩く。
class WanderAction : public IAction
{
public:
    WanderAction(int clip, float blendSec, float radius)
        : mClip(clip), mBlendSec(blendSec), mRadius(radius) {}

    void OnEnter(const ActionContext& ctx) override
    {
        mDestination = ctx.homePosition + PickRandomDirectionXZ() * mRadius;
        ctx.body.PlayAnimationBlend(mClip, mBlendSec);
    }

    void OnUpdate(const ActionContext& ctx, float dt) override
    {
        if (dt <= 0.0f) return;
        const float remaining = std::max(dt, ctx.duration - ctx.elapsedTime + dt);
        FaceTowardPointXZ(ctx.body, mDestination);
        MoveTowardPointXZ(ctx.body, mDestination, GetDistanceXZ(ctx.body, mDestination) / remaining, dt, 0.0f);
    }

private:
    int mClip;
    float mBlendSec;
    float mRadius;
    Vector3 mDestination = Vector3::Zero;
};

} // namespace toy::kit
