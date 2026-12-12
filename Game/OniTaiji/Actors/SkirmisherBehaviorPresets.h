#pragma once

#include "KitBehavior/ChaseBehaviorDesc.h"
#include "KitBehavior/FleeBehaviorDesc.h"

namespace onitaiji {

// Ninja と Bunny のモデルは Idle が 3、Run が 9。
inline toy::kit::FleeBehaviorDesc MakeSkirmisherFleeDesc()
{
    toy::kit::FleeBehaviorDesc desc;
    desc.loseDistance = 30.0f;
    desc.moveSpeed    = 6.0f;
    desc.stopRange    = 4.0f;
    desc.idleAnim     = 3;
    desc.fleeDurationMax = 2.5f;
    desc.fleeAnim     = 9;
    return desc;
}

inline toy::kit::ChaseBehaviorDesc MakeSkirmisherChaseDesc()
{
    toy::kit::ChaseBehaviorDesc desc;
    desc.loseDistance = 25.0f;
    desc.moveSpeed    = 8.0f;
    desc.stopRange    = 4.0f;
    desc.idleAnim     = 3;
    desc.chaseAnim    = 9;
    return desc;
}

} // namespace onitaiji
