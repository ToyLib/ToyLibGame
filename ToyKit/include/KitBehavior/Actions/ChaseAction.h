#pragma once

#include "KitBehavior/IAction.h"

namespace toy::kit {

// 間合いに入ったら相手を向いたまま待機する。
class ChaseAction : public IAction
{
public:
    ChaseAction(int runClip, int idleClip, float blendSec, float speed, float stopRange)
        : mRunClip(runClip), mIdleClip(idleClip), mBlendSec(blendSec),
          mSpeed(speed), mStopRange(stopRange) {}

    void OnEnter(const ActionContext&) override { mCurrentClip = -1; }

    void OnUpdate(const ActionContext& ctx, float dt) override
    {
        if (!ctx.target) return;

        const auto& position = ctx.target->GetPosition();
        MoveTowardPointXZ(ctx.body, position, mSpeed, dt, mStopRange);
        FaceTowardPointXZ(ctx.body, position);

        const int clip = ctx.TargetDistance() <= mStopRange ? mIdleClip : mRunClip;
        if (clip != mCurrentClip)
        {
            ctx.body.PlayAnimationBlend(clip, mBlendSec);
            mCurrentClip = clip;
        }
    }

private:
    int mRunClip;
    int mIdleClip;
    float mBlendSec;
    float mSpeed;
    float mStopRange;
    int mCurrentClip = -1;
};

} // namespace toy::kit
