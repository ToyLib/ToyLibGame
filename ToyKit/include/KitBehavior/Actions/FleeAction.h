#pragma once

#include "KitBehavior/IAction.h"

namespace toy::kit {

// 対象から離れる方向へ移動する。停止距離が正の場合はその内側で止まる。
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
