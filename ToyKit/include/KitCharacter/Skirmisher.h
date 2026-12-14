#pragma once

#include "KitBehavior/Agent.h"
#include "KitBehavior/FleeBehaviorDesc.h"
#include "KitPrefab/Humanoid.h"
#include "CombatBehaviorDesc.h"
#include <memory>
#include <optional>

namespace toy::kit::character {

using Skirmisher = toy::kit::Agent<toy::kit::Humanoid>;
class CombatBehavior;

struct SkirmisherBehaviorDesc
{
    // 逃走型を指定しない場合、正の半径で出現地点の周囲を歩く。0 なら待機。
    float wanderRadius = 0.0f;
    // 指定時は逃走・観察を含む徘徊パターンを優先する。
    std::optional<toy::kit::FleeBehaviorDesc> roaming;
    CombatBehaviorDesc combat;
};

// 設定から状態機械だけを組み立てる。対象の指定と本体の生成は MakeSkirmisher が行う。
std::unique_ptr<CombatBehavior> BuildSkirmisherBehavior(const SkirmisherBehaviorDesc& behaviorDesc);

std::unique_ptr<Skirmisher> MakeSkirmisher(toy::Application* app, const Vector3& position, toy::kit::Prefab* target,
                                            const toy::kit::HumanoidDesc& bodyDesc,
                                            const SkirmisherBehaviorDesc& behaviorDesc);

} // namespace toy::kit::character
