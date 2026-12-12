#pragma once

#include "ToyKit.h"
#include "ChaseAttackBehaviorDesc.h"

namespace onitaiji {

enum class SkirmisherState
{
    Idle, Wander, Alert, Flee, Observe, Return,
    Chase, Attack, Retreat, CombatObserve, Strafe
};

void AddCombatPattern(toy::kit::CompositeBehavior<SkirmisherState>& ai,
                      const ChaseAttackBehaviorDesc& desc, SkirmisherState disengage);

// 攻撃後に距離を取ってから、再び相手の出方をうかがう。
class ChaseAttackBehavior : public toy::kit::CompositeBehavior<SkirmisherState>
{
public:
    explicit ChaseAttackBehavior(const ChaseAttackBehaviorDesc& desc);
};

} // namespace onitaiji
