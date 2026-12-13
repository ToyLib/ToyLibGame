#include "KitBehavior/MakeAgent.h"
#include "KitCharacter/Skirmisher.h"
#include "KitCharacter/CombatBehavior.h"
#include "KitBehavior/Actions/FleeActions.h"
#include "KitBehavior/Actions/MovementActions.h"

namespace toy::kit::character {

namespace {

// 生成時の設定は一時オブジェクトの場合があるため、被弾通知にはクリップ番号を値で渡す。
std::unique_ptr<Skirmisher> CreateSkirmisher(toy::Application* app, const Vector3& position,
                                            const toy::kit::HumanoidDesc& bodyDesc, const CharacterMotions& motions,
                                            std::unique_ptr<toy::kit::IBehavior> behavior)
{
    auto agent = toy::kit::MakeAgent(app, bodyDesc, std::move(behavior), position);
    auto& body = agent->GetBody();
    // 初回の待機は既定のクリップ0（死亡）からブレンドせず、指定した姿勢で出現させる。
    body.PlayAnimation(motions.idle);
    body.OnDamaged().Connect([&body, deathClip = motions.death, hitReactClip = motions.hitReact]
                             (const toy::kit::DamageEvent& event)
    {
        body.SetAttackColliderActive(false);
        if (event.remainingHp == 0)
        {
            body.PlayAnimationOnce(deathClip, -1); // 遷移先なしで最後のポーズを保持する。
            body.BeginDying();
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

// 徘徊と帰還の共通動作。どこで歩行を中断するかは各パターンで決める。
void AddWanderActions(CombatBehavior& ai, const CharacterMotions& motions, float blend, float radius)
{
    using State = SkirmisherState;
    ai.AddAction(State::Idle, std::make_unique<IdleAction>(motions.idle, blend), 1.0f, 2.0f);
    ai.AddAction(State::Wander, std::make_unique<WanderAction>(motions.wander, blend, radius), 2.0f, 3.0f);
    ai.AddAction(State::Return, std::make_unique<ReturnAction>(motions.returnHome, blend, 3.0f));
}

void AddRoamingPattern(CombatBehavior& ai, const toy::kit::FleeBehaviorDesc& desc,
                       const CharacterMotions& motions, float radius)
{
    using State = SkirmisherState;
    constexpr float immediateFleeChance = 0.70f;
    constexpr float injuredFleeChance = 0.95f;
    constexpr float safeDistance = 15.0f;
    AddWanderActions(ai, motions, desc.animBlendSec, radius > 0 ? radius : 3.0f);
    ai.AddAction(State::Alert, std::make_unique<ObserveAction>(
        motions.alert, desc.animBlendSec, desc.loseDistance), 0.5f, 1.0f);
    ai.AddAction(State::Flee, std::make_unique<FleeAction>(
        motions.flee, desc.animBlendSec, desc.moveSpeed, desc.stopRange),
        desc.fleeDurationMin, desc.fleeDurationMax);
    ai.AddAction(State::Observe, std::make_unique<ObserveAction>(motions.observe, desc.animBlendSec, desc.loseDistance),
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
        ai.AddChoice(state, State::Flee, State::Alert, detected, fleeChance);
    }
    ai.AddTransition(State::Alert, State::Return, lost);
    ai.AddTransition(State::Alert, State::Idle, tooClose);
    ai.AddTransition(State::Alert, State::Flee, [elapsed, range = desc.resumeFleeDistance](const ActionContext& ctx)
    {
        return ctx.TargetDistance() <= range || (elapsed(ctx) && ctx.body.HasSensorHit());
    });
    ai.AddTransition(State::Alert, State::Observe, elapsed);

    ai.AddTransition(State::Idle, State::Wander, [elapsed, tooClose](const ActionContext& ctx)
    {
        return elapsed(ctx) && !tooClose(ctx);
    });
    ai.AddTransition(State::Wander, State::Idle, [elapsed, tooClose](const ActionContext& ctx)
    {
        return elapsed(ctx) || tooClose(ctx);
    });

    ai.AddTransition(State::Flee, State::Return, lost);
    ai.AddTransition(State::Flee, State::Idle, tooClose);
    ai.AddTransition(State::Flee, State::Observe, [elapsed](const ActionContext& ctx)
    {
        return ctx.duration > 0.0f && elapsed(ctx);
    });
    ai.AddTransition(State::Observe, State::Return, lost);
    ai.AddTransition(State::Observe, State::Flee,
        [tooClose, elapsed, range = desc.resumeFleeDistance](const ActionContext& ctx)
        {
            return elapsed(ctx) && ctx.TargetDistance() <= range && !tooClose(ctx);
        });
    ai.AddTransition(State::Observe, State::Return, [elapsed](const ActionContext& ctx)
    {
        return elapsed(ctx) && ctx.TargetDistance() > safeDistance;
    });

    // 帰路でプレイヤーに近づいたら、安全な距離で立ち止まって様子を見る。
    ai.AddTransition(State::Return, State::Observe, [](const ActionContext& ctx)
    {
        return ctx.TargetDistance() <= safeDistance;
    });
    ai.AddTransition(State::Return, State::Idle, [](const ActionContext& ctx)
    {
        return GetDistanceXZ(ctx.body, ctx.homePosition) < 0.1f;
    });
}

} // namespace

//-----------------------------------------------------------------------------
std::unique_ptr<Skirmisher> MakeSkirmisher(toy::Application* app, const Vector3& position, toy::kit::Prefab* target,
                                            const toy::kit::HumanoidDesc& bodyDesc,
                                            const SkirmisherBehaviorDesc& behaviorDesc)
{
    using State = SkirmisherState;
    const auto& combat = behaviorDesc.combat;
    // 戦闘終了時の戻り先は通常行動に合わせる。Return は徘徊型だけが持つ状態。
    const bool wanders = behaviorDesc.roaming || behaviorDesc.wanderRadius > 0.0f;
    const State disengage = wanders ? State::Return : State::Idle;
    auto behavior = std::make_unique<CombatBehavior>(combat, disengage);
    behavior->SetTarget(target);

    // OnSight は、通常行動のどこからでも戦闘に入れるよう、各状態に Chase への遷移を登録する。
    // 複数の条件が同時に成立すると先に登録したものが選ばれるため、AddRoamingPattern より先に行う。
    // OnDamage の場合は CombatBehavior::OnStart で被弾通知を購読する。
    if (combat.trigger == CombatTrigger::OnSight)
    {
        const auto detected = [range = combat.disengageDistance](const toy::kit::ActionContext& ctx)
        {
            // 戦闘終了距離の境界で、発見と同時に戦闘終了になるのを避ける（開始は <、終了は >=）。
            return ctx.target && !ctx.target->IsDefeated() && ctx.TargetDistance() < range
                && ctx.body.HasSensorHit();
        };
        behavior->AddTransition(State::Idle, State::Chase, detected);
        if (wanders)
        {
            behavior->AddTransition(State::Wander, State::Chase, detected);
            behavior->AddTransition(State::Return, State::Chase, detected);
        }
        if (behaviorDesc.roaming)
        {
            for (State state : {State::Alert, State::Flee, State::Observe})
            {
                behavior->AddTransition(state, State::Chase, detected);
            }
        }
    }

    if (behaviorDesc.roaming)
    {
        AddRoamingPattern(*behavior, *behaviorDesc.roaming, combat.motions, behaviorDesc.wanderRadius);
    }
    else if (wanders)
    {
        AddWanderActions(*behavior, combat.motions, combat.animBlendSec, behaviorDesc.wanderRadius);
        const auto elapsed = [](const toy::kit::ActionContext& ctx) { return ctx.elapsedTime >= ctx.duration; };
        behavior->AddTransition(State::Idle, State::Wander, elapsed);
        behavior->AddTransition(State::Wander, State::Idle, elapsed);
        // 戦闘で遠くまで追いかけた後は、一定速度で出現地点へ戻ってから徘徊を再開する。
        behavior->AddTransition(State::Return, State::Idle, [](const toy::kit::ActionContext& ctx)
        {
            return toy::kit::GetDistanceXZ(ctx.body, ctx.homePosition) < 0.1f;
        });
    }
    else
    {
        behavior->AddAction(State::Idle, std::make_unique<toy::kit::IdleAction>(combat.motions.idle, combat.animBlendSec));
    }
    return CreateSkirmisher(app, position, bodyDesc, combat.motions, std::move(behavior));
}

} // namespace toy::kit::character
