#pragma once

#include "ToyKit.h"
#include "CombatBehaviorDesc.h"

namespace onitaiji {

enum class SkirmisherState
{
    Idle, Wander, Alert, Flee, Observe, Return,
    Chase, Attack, Retreat, CombatObserve, Strafe
};

// 通常行動は生成側で追加する。戦闘終了時は指定された通常状態へ戻る。
class CombatBehavior : public toy::kit::CompositeBehavior<SkirmisherState>
{
public:
    CombatBehavior(const CombatBehaviorDesc& desc, SkirmisherState disengage);
    void OnStart(toy::kit::Prefab& body) override;

private:
    CombatTrigger mTrigger;
};

} // namespace onitaiji
