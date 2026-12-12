#pragma once

#include "ToyKit.h"
#include "CombatBehaviorDesc.h"
#include <memory>
#include <optional>

namespace onitaiji {

using Skirmisher = toy::kit::Agent<toy::kit::Humanoid>;

struct SkirmisherBehaviorDesc
{
    // 未指定なら待機。指定すると出現位置の周囲を歩き、逃走・観察・帰還を行う。
    std::optional<toy::kit::FleeBehaviorDesc> roaming;
    CombatBehaviorDesc combat;
};

std::unique_ptr<Skirmisher> MakeSkirmisher(toy::Application* app, const Vector3& position, toy::kit::Prefab* target,
                                            const toy::kit::HumanoidDesc& bodyDesc,
                                            const SkirmisherBehaviorDesc& behaviorDesc);

std::unique_ptr<Skirmisher> MakeSkirmisher(toy::Application* app, const Vector3& position, toy::kit::Prefab* target,
                                            const toy::kit::HumanoidDesc& bodyDesc,
                                            const toy::kit::ChaseBehaviorDesc& behaviorDesc);

} // namespace onitaiji
