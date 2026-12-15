#pragma once

#include "KitBehavior/IAction.h"

namespace toy::kit {

// 待機に入った時点で対象の方を向く。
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

} // namespace toy::kit
