#pragma once

#include <cmath>
#include <cstdlib>

#include "KitBehavior/IAction.h"

namespace toy::kit {

// 入場時に左右を決め、移動中は相手との距離を維持する。
class StrafeAction : public IAction
{
public:
    StrafeAction(int clip, float blendSec, float speed)
        : mClip(clip), mBlendSec(blendSec), mSpeed(speed) {}

    void OnEnter(const ActionContext& ctx) override
    {
        mSide = std::rand() % 2 == 0 ? -1.0f : 1.0f;
        ctx.body.PlayAnimationBlend(mClip, mBlendSec);
    }

    void OnUpdate(const ActionContext& ctx, float dt) override
    {
        if (!ctx.target) return;
        const float radius = ctx.TargetDistance();
        if (radius < 0.1f) return;

        const Vector3& center = ctx.target->GetPosition();
        const Vector3 offset = ctx.body.GetPosition() - center;
        const float angle = mSide * mSpeed * dt / radius;
        const float c = std::cos(angle);
        const float s = std::sin(angle);
        ctx.body.SetPosition(Vector3(center.x + offset.x * c - offset.z * s,
                                     ctx.body.GetPosition().y,
                                     center.z + offset.x * s + offset.z * c));
        FaceTowardPointXZ(ctx.body, center);
    }

private:
    int mClip;
    float mBlendSec;
    float mSpeed;
    float mSide = 1.0f;
};

} // namespace toy::kit
