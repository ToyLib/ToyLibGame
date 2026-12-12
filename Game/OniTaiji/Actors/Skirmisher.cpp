#include "Skirmisher.h"
#include "ChaseAttackBehavior.h"

namespace onitaiji {

namespace {

// Ninja と Bunny は同じ HitReact / Death クリップを使う。
std::unique_ptr<Skirmisher> CreateSkirmisher(toy::Application* app, const Vector3& position,
                                            const toy::kit::HumanoidDesc& bodyDesc,
                                            std::unique_ptr<toy::kit::IBehavior> behavior)
{
    auto agent = toy::kit::MakeAgent(app, bodyDesc, std::move(behavior), position);
    auto& body = agent->GetBody();
    body.OnDamaged().Connect([&body](const toy::kit::DamageEvent& event)
    {
        constexpr int deathClip = 0;
        constexpr int hitReactClip = 2;
        body.SetAttackColliderActive(false);
        if (event.remainingHp == 0)
        {
            body.PlayAnimationOnce(deathClip, -1); // 遷移先なしで最後のポーズを保持する。
        }
        else
        {
            body.PlayAnimationOnce(hitReactClip);
        }
        body.StartHitStop(0.08f);
        body.StartKnockback(event.hitDirection, 1.2f, 0.15f);
    });
    return agent;
}

using FleePattern = toy::kit::CompositeBehavior<SkirmisherState>;

std::unique_ptr<FleePattern> MakeFleePattern(const toy::kit::FleeBehaviorDesc& desc,
                                                     toy::kit::Prefab* target)
{
    using namespace toy::kit;
    using State = SkirmisherState;
    auto ai = std::make_unique<FleePattern>(State::Idle);
    ai->SetTarget(target);
    constexpr int walkAnim = 10; // Bunny / Ninja の Walk
    constexpr float wanderRadius = 3.0f;
    constexpr float returnSpeed = 3.0f;
    constexpr float immediateFleeChance = 0.70f;
    constexpr float injuredFleeChance = 0.95f;
    constexpr float safeDistance = 15.0f;
    ai->AddAction(State::Idle, std::make_unique<IdleAction>(desc.idleAnim, desc.animBlendSec), 1.0f, 2.0f);
    ai->AddAction(State::Wander, std::make_unique<WanderAction>(
        walkAnim, desc.animBlendSec, wanderRadius), 2.0f, 3.0f);
    ai->AddAction(State::Alert, std::make_unique<ObserveAction>(
        desc.idleAnim, desc.animBlendSec, desc.loseDistance), 0.5f, 1.0f);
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
    // 発見時だけ判断し、警戒中は再抽選しない。近距離では即座に逃げる。
    const auto fleeChance = [range = desc.resumeFleeDistance](const ActionContext& ctx)
    {
        if (ctx.TargetDistance() <= range) return 1.0f;
        const auto& body = static_cast<const Humanoid&>(ctx.body);
        return body.GetHp() < body.GetMaxHp() ? injuredFleeChance : immediateFleeChance;
    };
    for (State state : {State::Idle, State::Wander})
    {
        ai->AddChoice(state, State::Flee, State::Alert, detected, fleeChance);
    }
    ai->AddTransition(State::Alert, State::Return, lost);
    ai->AddTransition(State::Alert, State::Idle, tooClose);
    ai->AddTransition(State::Alert, State::Flee, [elapsed, range = desc.resumeFleeDistance](const ActionContext& ctx)
    {
        return ctx.TargetDistance() <= range || (elapsed(ctx) && ctx.body.HasSensorHit());
    });
    ai->AddTransition(State::Alert, State::Observe, elapsed);

    ai->AddTransition(State::Idle, State::Wander, [elapsed, tooClose](const ActionContext& ctx)
    {
        return elapsed(ctx) && !tooClose(ctx);
    });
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
                                            const toy::kit::FleeBehaviorDesc& behaviorDesc,
                                            const ChaseAttackBehaviorDesc* retaliation)
{
    auto behavior = MakeFleePattern(behaviorDesc, target);
    if (retaliation) AddCombatPattern(*behavior, *retaliation, SkirmisherState::Return);

    auto* pattern = behavior.get();
    auto agent = CreateSkirmisher(app, position, bodyDesc, std::move(behavior));
    if (retaliation)
    {
        agent->GetBody().OnDamaged().Connect([pattern](const toy::kit::DamageEvent& event)
        {
            // 被弾モーションとノックバックが終わると、次のAI更新で追跡を始める。
            if (event.remainingHp > 0) pattern->RequestState(SkirmisherState::Chase);
        });
    }
    return agent;
}

//-----------------------------------------------------------------------------
std::unique_ptr<Skirmisher> MakeSkirmisher(toy::Application* app, const Vector3& position, toy::kit::Prefab* target,
                                            const toy::kit::HumanoidDesc& bodyDesc,
                                            const toy::kit::ChaseBehaviorDesc& behaviorDesc)
{
    auto behavior = std::make_unique<toy::kit::ChaseBehavior>(behaviorDesc);
    behavior->SetTarget(target);
    return CreateSkirmisher(app, position, bodyDesc, std::move(behavior));
}

//-----------------------------------------------------------------------------
std::unique_ptr<Skirmisher> MakeSkirmisher(toy::Application* app, const Vector3& position, toy::kit::Prefab* target,
                                            const toy::kit::HumanoidDesc& bodyDesc,
                                            const ChaseAttackBehaviorDesc& behaviorDesc)
{
    auto behavior = std::make_unique<ChaseAttackBehavior>(behaviorDesc);
    behavior->SetTarget(target);
    return CreateSkirmisher(app, position, bodyDesc, std::move(behavior));
}

} // namespace onitaiji
