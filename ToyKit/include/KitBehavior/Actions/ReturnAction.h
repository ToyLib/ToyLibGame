#pragma once

#include <algorithm>

#include "KitBehavior/IAction.h"

namespace toy::kit {

// 行動開始の基準位置（homePosition）へ水平移動する。最後の一歩は残りの距離に収める。
class ReturnAction : public IAction
{
public:
    ReturnAction(int clip, float blendSec, float speed)
        : mClip(clip), mBlendSec(blendSec), mSpeed(speed) {}

    void OnEnter(const ActionContext& ctx) override
    {
        ctx.body.PlayAnimationBlend(mClip, mBlendSec);
    }

    void OnUpdate(const ActionContext& ctx, float dt) override
    {
        const float distance = GetDistanceXZ(ctx.body, ctx.homePosition);
        FaceTowardPointXZ(ctx.body, ctx.homePosition);
        const auto direction = DirectionTowardPointXZ(ctx.body, ctx.homePosition);
        ctx.body.SetPosition(ctx.body.GetPosition() + direction * std::min(distance, mSpeed * dt));
    }

private:
    int mClip;
    float mBlendSec;
    float mSpeed;
};

} // namespace toy::kit
