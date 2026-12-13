#pragma once

#include "KitBehavior/CompositeBehavior.h"
#include "CombatBehaviorDesc.h"

namespace toy::kit::character {

// 通常時と戦闘中で一つの状態機械を共有する。前半の状態は Skirmisher.cpp、
// Chase 以降は CombatBehavior.cpp で登録する。
// Observe は逃走後に再逃走・帰還を判断し、CombatObserve は離脱後に再接近の仕方を選ぶ。
// 同じ ObserveAction を使っても次の行動が異なるため、状態を分けている。
enum class SkirmisherState
{
    Idle, Wander, Alert, Flee, Observe, Return,
    Chase, Attack, Retreat, CombatObserve, Strafe
};

// Humanoid を本体に持つ Skirmisher 用の戦闘 AI。
// MakeSkirmisher が通常行動を追加し、Agent の生成時に OnStart が Idle から開始する。
// 発見による追跡は通常行動からの遷移、被弾による追跡は OnDamaged の購読で実現する。
// どちらも Chase に入った後は同じ戦闘ルールを使う。
class CombatBehavior : public toy::kit::CompositeBehavior<SkirmisherState>
{
public:
    // disengage は戦闘終了時の戻り先。生成側で登録する Idle または Return を渡す。
    CombatBehavior(const CombatBehaviorDesc& desc, SkirmisherState disengage);
    void OnStart(toy::kit::Prefab& body) override;

private:
    CombatTrigger mTrigger;
};

} // namespace toy::kit::character
