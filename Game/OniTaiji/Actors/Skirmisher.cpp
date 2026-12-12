#include "Skirmisher.h"
#include "ChaseAttackBehavior.h"

namespace onitaiji {

namespace {

enum class FleeState { Idle, Wander, Flee, Observe, Return };

std::unique_ptr<toy::kit::IBehavior> MakeFleePattern(const toy::kit::FleeBehaviorDesc& desc,
                                                     toy::kit::Prefab* target)
{
    using namespace toy::kit;
    using State = FleeState;
    auto ai = std::make_unique<CompositeBehavior<State>>(State::Idle);
    ai->SetTarget(target);
    constexpr int walkAnim = 10; // Bunny / Ninja の Walk
    constexpr float wanderRadius = 3.0f;
    constexpr float returnSpeed = 3.0f;
    constexpr float safeDistance = 15.0f;
    ai->AddAction(State::Idle, std::make_unique<IdleAction>(desc.idleAnim, desc.animBlendSec), 1.0f, 2.0f);
    ai->AddAction(State::Wander, std::make_unique<WanderAction>(
        walkAnim, desc.animBlendSec, wanderRadius), 2.0f, 3.0f);
    ai->AddAction(State::Return, std::make_unique<ReturnAction>(walkAnim, desc.animBlendSec, returnSpeed));
    ai->AddAction(State::Flee, std::make_unique<FleeAction>(
        desc.fleeAnim, desc.animBlendSec, desc.moveSpeed, desc.stopRange),
        desc.fleeDurationMin, desc.fleeDurationMax);
    ai->AddAction(State::Observe, std::make_unique<ObserveAction>(desc.idleAnim, desc.animBlendSec, desc.loseDistance),
                  desc.observeDurationMin, desc.observeDurationMax);

    const auto tooClose = [range = desc.stopRange](const ActionContext& ctx)
    {
        return range > 0.0f && ctx.TargetDistance() <= range;
    };
    const auto lost = [range = desc.loseDistance](const ActionContext& ctx)
    {
        return !ctx.target || ctx.TargetDistance() > range;
    };

    const auto elapsed = [](const ActionContext& ctx) { return ctx.elapsedTime >= ctx.duration; };
    const auto detected = [tooClose](const ActionContext& ctx)
    {
        return ctx.target && ctx.body.HasSensorHit() && !tooClose(ctx);
    };
    ai->AddTransition(State::Idle, State::Flee, detected);
    ai->AddTransition(State::Idle, State::Wander, [elapsed, tooClose](const ActionContext& ctx)
    {
        return elapsed(ctx) && !tooClose(ctx);
    });
    ai->AddTransition(State::Wander, State::Flee, detected);
    ai->AddTransition(State::Wander, State::Idle, [elapsed, tooClose](const ActionContext& ctx)
    {
        return elapsed(ctx) || tooClose(ctx);
    });

    ai->AddTransition(State::Flee, State::Return, lost);
    ai->AddTransition(State::Flee, State::Idle, tooClose);
    ai->AddTransition(State::Flee, State::Observe, [elapsed](const ActionContext& ctx)
    {
        return ctx.duration > 0.0f && elapsed(ctx);
    });
    ai->AddTransition(State::Observe, State::Return, lost);
    ai->AddTransition(State::Observe, State::Flee,
        [tooClose, elapsed, range = desc.resumeFleeDistance](const ActionContext& ctx)
        {
            return elapsed(ctx) && ctx.TargetDistance() <= range && !tooClose(ctx);
        });
    ai->AddTransition(State::Observe, State::Return, [elapsed](const ActionContext& ctx)
    {
        return elapsed(ctx) && ctx.TargetDistance() > safeDistance;
    });

    // 帰路でプレイヤーに近づいたら、安全な距離で立ち止まって様子を見る。
    ai->AddTransition(State::Return, State::Observe, [](const ActionContext& ctx)
    {
        return ctx.TargetDistance() <= safeDistance;
    });
    ai->AddTransition(State::Return, State::Idle, [](const ActionContext& ctx)
    {
        return GetDistanceXZ(ctx.body, ctx.homePosition) < 0.1f;
    });
    return ai;
}

} // namespace

//-----------------------------------------------------------------------------
std::unique_ptr<Skirmisher> MakeSkirmisher(toy::Application* app, const Vector3& position, toy::kit::Prefab* target,
                                            const toy::kit::HumanoidDesc& bodyDesc,
                                            const toy::kit::FleeBehaviorDesc& behaviorDesc)
{
    auto behavior = MakeFleePattern(behaviorDesc, target);
    return toy::kit::MakeAgent(app, bodyDesc, std::move(behavior), position);
}

//-----------------------------------------------------------------------------
std::unique_ptr<Skirmisher> MakeSkirmisher(toy::Application* app, const Vector3& position, toy::kit::Prefab* target,
                                            const toy::kit::HumanoidDesc& bodyDesc,
                                            const toy::kit::ChaseBehaviorDesc& behaviorDesc)
{
    auto behavior = std::make_unique<toy::kit::ChaseBehavior>(behaviorDesc);
    behavior->SetTarget(target);
    return toy::kit::MakeAgent(app, bodyDesc, std::move(behavior), position);
}

//-----------------------------------------------------------------------------
std::unique_ptr<Skirmisher> MakeSkirmisher(toy::Application* app, const Vector3& position, toy::kit::Prefab* target,
                                            const toy::kit::HumanoidDesc& bodyDesc,
                                            const ChaseAttackBehaviorDesc& behaviorDesc)
{
    auto behavior = std::make_unique<ChaseAttackBehavior>(behaviorDesc);
    behavior->SetTarget(target);
    return toy::kit::MakeAgent(app, bodyDesc, std::move(behavior), position);
}

} // namespace onitaiji
