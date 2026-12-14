#pragma once

#include "KitBehavior/Agent.h"
#include "KitBehavior/FleeBehaviorDesc.h"
#include "KitPrefab/Humanoid.h"
#include "CombatBehaviorDesc.h"
#include <memory>
#include <optional>

namespace toy::kit::character {

using Enemy = toy::kit::Agent<toy::kit::Humanoid>;
using Skirmisher = Enemy;
class CombatBehavior;

struct SkirmisherBehaviorDesc
{
    // 逃走型を指定しない場合、正の半径で出現地点の周囲を歩く。0 なら待機。
    float wanderRadius = 0.0f;
    // 指定時は逃走・観察を含む徘徊パターンを優先する。
    std::optional<toy::kit::FleeBehaviorDesc> roaming;
    CombatBehaviorDesc combat;
};

// 敵の視界からプレイヤー陣営の本体を選ぶ。行動中のターゲットは変更しない。
TargetHandle SelectPlayerTeamTarget(const Prefab& observer, TargetHandle current = {},
                                    TargetPolicy policy = TargetPolicy::Nearest);

// 標準・独自AIに共通の初期姿勢と被弾処理を設定する。
std::unique_ptr<Enemy> MakeEnemy(toy::Application* app, const Vector3& position,
                                 const toy::kit::HumanoidDesc& bodyDesc, const CharacterMotions& motions,
                                 std::unique_ptr<toy::kit::IBehavior> behavior);

// 設定から状態機械だけを組み立てる。対象の指定と本体の生成は MakeSkirmisher が行う。
std::unique_ptr<CombatBehavior> BuildSkirmisherBehavior(const SkirmisherBehaviorDesc& behaviorDesc);

std::unique_ptr<Skirmisher> MakeSkirmisher(toy::Application* app, const Vector3& position, toy::kit::Prefab* target,
                                            const toy::kit::HumanoidDesc& bodyDesc,
                                            const SkirmisherBehaviorDesc& behaviorDesc);

} // namespace toy::kit::character
