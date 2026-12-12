#pragma once

#include "KitBehavior/IAction.h"

namespace toy::kit {

class IdleAction : public IAction
{
public:
    IdleAction(int clip, float blendSec) : mClip(clip), mBlendSec(blendSec) {}

    void OnEnter(const ActionContext& ctx) override
    {
        ctx.body.PlayAnimationBlend(mClip, mBlendSec);
        if (ctx.target) FaceTowardPointXZ(ctx.body, ctx.target->GetPosition());
    }

private:
    int mClip;
    float mBlendSec;
};

class ObserveAction : public IAction
{
public:
    ObserveAction(int clip, float blendSec, float range)
        : mClip(clip), mBlendSec(blendSec), mRange(range) {}

    void OnEnter(const ActionContext& ctx) override
    {
        ctx.body.PlayAnimationBlend(mClip, mBlendSec);
    }

    void OnUpdate(const ActionContext& ctx, float) override
    {
        if (ctx.target && ctx.TargetDistance() <= mRange)
        {
            FaceTowardPointXZ(ctx.body, ctx.target->GetPosition());
        }
    }

private:
    int mClip;
    float mBlendSec;
    float mRange;
};

class FleeAction : public IAction
{
public:
    FleeAction(int clip, float blendSec, float speed, float stopRange)
        : mClip(clip), mBlendSec(blendSec), mSpeed(speed), mStopRange(stopRange) {}

    void OnEnter(const ActionContext& ctx) override
    {
        ctx.body.PlayAnimationBlend(mClip, mBlendSec);
    }

    void OnUpdate(const ActionContext& ctx, float dt) override
    {
        if (!ctx.target || (mStopRange > 0.0f && ctx.TargetDistance() <= mStopRange)) return;

        const Vector3 dir = DirectionAwayFromPointXZ(ctx.body, ctx.target->GetPosition());
        FaceDirectionXZ(ctx.body, dir);
        MoveInDirectionXZ(ctx.body, dir, mSpeed, dt);
    }

private:
    int mClip;
    float mBlendSec;
    float mSpeed;
    float mStopRange;
};

} // namespace toy::kit
