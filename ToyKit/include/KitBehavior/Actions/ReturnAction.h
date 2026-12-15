#pragma once

#include <algorithm>

#include "KitBehavior/IAction.h"

namespace toy::kit {

// 出現位置へ戻る。最終歩は残りの距離に合わせ、目的地を通り過ぎない。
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
