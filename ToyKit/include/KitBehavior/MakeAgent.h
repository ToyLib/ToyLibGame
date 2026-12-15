#pragma once

#include "KitBehavior/Agent.h"
#include "KitPrefab/Character.h"

#include <memory>
#include <utility>

namespace toy::kit {

// 初期位置と向きを本体に適用してから Behavior の OnStart を呼ぶ。
inline std::unique_ptr<Agent<Character>> MakeAgent(
    toy::Application* app, const CharacterDesc& bodyDesc,
    std::unique_ptr<IBehavior> behavior, const Vector3& position,
    const Quaternion& rotation = Quaternion::Identity)
{
    return std::make_unique<Agent<Character>>(
        app, AgentPlacement{position, rotation}, std::move(behavior), bodyDesc);
}

} // namespace toy::kit
