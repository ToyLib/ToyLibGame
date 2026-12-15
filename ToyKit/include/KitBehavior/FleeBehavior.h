#pragma once

#include "KitBehavior/FleeBehaviorDesc.h"
#include "KitBehavior/CompositeBehavior.h"

namespace toy::kit {

enum class FleeState { Idle, Flee, Observe };

// 視界に入った対象から逃げる。逃走時間を指定すると振り返って距離を確認する。
class FleeBehavior : public CompositeBehavior<FleeState>
{
public:
    using State = FleeState;

    explicit FleeBehavior(const FleeBehaviorDesc& desc);
};

} // namespace toy::kit
