#pragma once

#include "KitBehavior/ChaseBehaviorDesc.h"
#include "KitBehavior/CompositeBehavior.h"

namespace toy::kit {

enum class ChaseState { Idle, Chase };

// 視界に入った対象を追跡し、間合いに入るか見失うと待機に戻る。
class ChaseBehavior : public CompositeBehavior<ChaseState>
{
public:
    using State = ChaseState;

    explicit ChaseBehavior(const ChaseBehaviorDesc& desc);
};

} // namespace toy::kit
