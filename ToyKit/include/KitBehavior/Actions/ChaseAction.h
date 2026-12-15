#pragma once

#include <functional>
#include <utility>

#include "KitBehavior/IAction.h"

namespace toy::kit {

// 間合いに入ったら相手を向いたまま待機する。
class ChaseAction : public IAction
{
public:
    ChaseAction(int runClip, int idleClip, float blendSec, float speed, float stopRange,
                std::function<float(const ActionContext&)> dynamicRange = {})
        : mRunClip(runClip), mIdleClip(idleClip), mBlendSec(blendSec),
          mSpeed(speed), mStopRange(stopRange), mDynamicRange(std::move(dynamicRange)) {}

    void OnEnter(const ActionContext&) override { mCurrentClip = -1; }

    void OnUpdate(const ActionContext& ctx, float dt) override
    {
        if (!ctx.target) return;

        const auto& position = ctx.target->GetPosition();
        const float range = mDynamicRange ? mDynamicRange(ctx) : mStopRange;
        const bool inRange = ctx.TargetDistance() <= range;
        if (!inRange) MoveTowardPointXZ(ctx.body, position, mSpeed, dt, range);
        FaceTowardPointXZ(ctx.body, position);

        const int clip = ctx.TargetDistance() <= range ? mIdleClip : mRunClip;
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
    std::function<float(const ActionContext&)> mDynamicRange;
    int mCurrentClip = -1;
};

} // namespace toy::kit
