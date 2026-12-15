#pragma once

#include "KitBehavior/IAction.h"

namespace toy::kit {

// 観察中は範囲内の対象に向き続ける。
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

} // namespace toy::kit
