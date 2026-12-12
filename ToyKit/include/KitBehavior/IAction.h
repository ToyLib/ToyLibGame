#pragma once

#include "KitBehavior/MovementUtil.h"
#include "KitPrefab/Prefab.h"

namespace toy::kit {

// 各コールバック内でのみ使う。移動後の遷移判定には最新の距離を返す。
struct ActionContext
{
    Prefab& body;
    Prefab* target;
    float elapsedTime;
    float duration;
    Vector3 homePosition;

    float TargetDistance() const
    {
        return target ? GetDistanceXZ(body, target->GetPosition()) : Math::Infinity;
    }
};

class IAction
{
public:
    virtual ~IAction() = default;
    virtual void OnEnter(const ActionContext& ctx) {}
    virtual void OnUpdate(const ActionContext& ctx, float deltaTime) {}
    virtual void OnExit(const ActionContext& ctx) {}
};

} // namespace toy::kit
