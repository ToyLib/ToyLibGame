#pragma once

#include "KitBehavior/IAction.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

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

// 出現位置の周囲に目的地を選び、指定された時間をかけて歩く。
class WanderAction : public IAction
{
public:
    WanderAction(int clip, float blendSec, float radius)
        : mClip(clip), mBlendSec(blendSec), mRadius(radius) {}

    void OnEnter(const ActionContext& ctx) override
    {
        mDestination = ctx.homePosition + PickRandomDirectionXZ() * mRadius;
        ctx.body.PlayAnimationBlend(mClip, mBlendSec);
    }

    void OnUpdate(const ActionContext& ctx, float dt) override
    {
        if (dt <= 0.0f) return;
        const float remaining = std::max(dt, ctx.duration - ctx.elapsedTime + dt);
        FaceTowardPointXZ(ctx.body, mDestination);
        MoveTowardPointXZ(ctx.body, mDestination, GetDistanceXZ(ctx.body, mDestination) / remaining, dt, 0.0f);
    }

private:
    int mClip;
    float mBlendSec;
    float mRadius;
    Vector3 mDestination = Vector3::Zero;
};

} // namespace toy::kit
