#pragma once

#include "KitBehavior/IAction.h"

namespace toy::kit {

// 待機に入った時点の向きを指定する。
class IdleAction : public IAction
{
public:
    enum class Facing { Keep, TowardTarget, TowardTargetEvenIfClose };

    IdleAction(int clip, float blendSec, Facing facing = Facing::TowardTarget)
        : mClip(clip), mBlendSec(blendSec), mFacing(facing) {}

    void OnEnter(const ActionContext& ctx) override
    {
        ctx.body.PlayAnimationBlend(mClip, mBlendSec);
        if (!ctx.target || mFacing == Facing::Keep) return;
        const auto& position = ctx.target->GetPosition();
        if (mFacing == Facing::TowardTargetEvenIfClose)
            FaceDirectionXZ(ctx.body, DirectionTowardPointXZ(ctx.body, position));
        else
            FaceTowardPointXZ(ctx.body, position);
    }

private:
    int mClip;
    float mBlendSec;
    Facing mFacing;
};

} // namespace toy::kit
