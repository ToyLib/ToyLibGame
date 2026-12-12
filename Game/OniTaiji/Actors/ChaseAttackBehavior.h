#pragma once

#include "ToyKit.h"
#include "ChaseAttackBehaviorDesc.h"

namespace onitaiji {

enum class ChaseAttackState { Idle, Chase, Attack, Retreat, Observe, Strafe };

// 攻撃後に距離を取ってから、再び相手の出方をうかがう。
class ChaseAttackBehavior : public toy::kit::CompositeBehavior<ChaseAttackState>
{
public:
    explicit ChaseAttackBehavior(const ChaseAttackBehaviorDesc& desc);
};

} // namespace onitaiji
