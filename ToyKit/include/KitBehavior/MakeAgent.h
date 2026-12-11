#pragma once

#include "KitBehavior/Agent.h"
#include "KitPrefab/Creature.h"
#include "KitPrefab/Humanoid.h"

#include <memory>
#include <utility>

namespace toy::kit {

// 初期位置と向きを本体に適用してから Behavior の OnStart を呼ぶ。
inline std::unique_ptr<Agent<Creature>> MakeAgent(
    toy::Application* app, const CreatureDesc& bodyDesc,
    std::unique_ptr<IBehavior> behavior, const Vector3& position,
    const Quaternion& rotation = Quaternion::Identity)
{
    return std::make_unique<Agent<Creature>>(
        app, AgentPlacement{position, rotation}, std::move(behavior), bodyDesc);
}

inline std::unique_ptr<Agent<Humanoid>> MakeAgent(
    toy::Application* app, const HumanoidDesc& bodyDesc,
    std::unique_ptr<IBehavior> behavior, const Vector3& position,
    const Quaternion& rotation = Quaternion::Identity)
{
    return std::make_unique<Agent<Humanoid>>(
        app, AgentPlacement{position, rotation}, std::move(behavior), bodyDesc);
}

} // namespace toy::kit
