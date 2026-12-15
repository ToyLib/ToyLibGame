#include "KitBehavior/ChaseBehavior.h"
#include "KitBehavior/Actions/ChaseAction.h"
#include "KitBehavior/Actions/IdleAction.h"

namespace toy::kit {

ChaseBehavior::ChaseBehavior(const ChaseBehaviorDesc& desc)
    : CompositeBehavior(State::Idle)
{
    AddAction(State::Idle, std::make_unique<IdleAction>(
        desc.idleAnim, desc.animBlendSec, IdleAction::Facing::Keep));
    AddAction(State::Chase, std::make_unique<ChaseAction>(
        desc.chaseAnim, std::nullopt, desc.animBlendSec, desc.moveSpeed, desc.stopRange));

    // 対象が視界に残っていても、停止距離を超えるまでは追跡を再開しない。
    AddTransition(State::Idle, State::Chase, [stop = desc.stopRange](const ActionContext& ctx)
    {
        return ctx.target && ctx.body.CanSee(*ctx.target) && ctx.TargetDistance() > stop;
    }, "sight");

    AddTransition(State::Chase, State::Idle,
        [stop = desc.stopRange, lost = desc.loseDistance * desc.loseRangeMultiplier](const ActionContext& ctx)
    {
        const float distance = ctx.TargetDistance();
        return !ctx.target || distance <= stop || distance > lost;
    }, "stopped or lost");
}

} // namespace toy::kit
