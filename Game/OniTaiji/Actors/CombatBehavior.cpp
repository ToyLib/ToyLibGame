#include "CombatBehavior.h"

namespace onitaiji {

using namespace toy::kit;

namespace {

class AttackAction : public IAction
{
public:
    AttackAction(int clip, int idleClip, float range)
        : mClip(clip), mIdleClip(idleClip), mRange(range) {}

    void OnEnter(const ActionContext& ctx) override
    {
        mStarted = false;
        // 遷移予約後に被弾して間合いが変わった場合は、追跡に戻す。
        if (!ctx.target || ctx.target->IsDefeated() || ctx.TargetDistance() > mRange) return;

        auto& body = static_cast<Humanoid&>(ctx.body);
        FaceTowardPointXZ(body, ctx.target->GetPosition());
        body.PlayAnimationOnce(mClip, mIdleClip);
        body.SetMovable(false);
        body.SetAttackColliderActive(true);
        mStarted = true;
    }

    void OnExit(const ActionContext& ctx) override
    {
        static_cast<Humanoid&>(ctx.body).SetAttackColliderActive(false);
    }

    bool Started() const { return mStarted; }

private:
    bool mStarted = false;
    int mClip;
    int mIdleClip;
    float mRange;
};

} // namespace

void CombatBehavior::OnStart(Prefab& body)
{
    CompositeBehavior::OnStart(body);
    if (mTrigger == CombatTrigger::OnDamage)
    {
        static_cast<Humanoid&>(body).OnDamaged().Connect([this](const DamageEvent& event)
        {
            // 被弾モーション終了後の最初のAI更新で追跡する。
            if (event.remainingHp > 0) RequestState(SkirmisherState::Chase);
        });
    }
}

CombatBehavior::CombatBehavior(const CombatBehaviorDesc& desc, SkirmisherState disengage)
    : CompositeBehavior(SkirmisherState::Idle), mTrigger(desc.trigger)
{
    using State = SkirmisherState;
    if (mTrigger == CombatTrigger::None) return;

    const float loseRange = desc.disengageDistance;
    const auto& style = desc.personality;
    AddAction(State::Chase, std::make_unique<ChaseAction>(
        desc.chaseAnim, desc.idleAnim, desc.animBlendSec, style.moveSpeed, style.attackRange));
    auto attack = std::make_unique<AttackAction>(desc.attackAnim, desc.idleAnim, style.attackRange);
    const auto* attackAction = attack.get();
    AddAction(State::Attack, std::move(attack));
    AddAction(State::Retreat, std::make_unique<FleeAction>(
        desc.chaseAnim, desc.animBlendSec, style.retreatSpeed, 0.0f));
    AddAction(State::CombatObserve, std::make_unique<ObserveAction>(
        desc.idleAnim, desc.animBlendSec, loseRange));

    AddAction(State::Strafe, std::make_unique<StrafeAction>(
        desc.strafeAnim, desc.animBlendSec, style.strafeSpeed));

    const auto lost = [loseRange](const ActionContext& ctx)
    {
        return !ctx.target || ctx.target->IsDefeated() || ctx.TargetDistance() >= loseRange;
    };
    for (State state : {State::Chase, State::Attack, State::Retreat, State::CombatObserve, State::Strafe})
    {
        AddTransition(state, disengage, lost);
    }
    AddTransition(State::Chase, State::Attack, [style](const ActionContext& ctx)
    {
        return ctx.elapsedTime >= style.attackCooldownSec && ctx.TargetDistance() <= style.attackRange;
    });
    AddTransition(State::Attack, State::Chase, [attackAction](const ActionContext&)
    {
        return !attackAction->Started();
    });
    // 相手がすでに離れていれば、さらに間合いを広げずに追い直す。
    const auto recovered = [](const ActionContext& ctx)
    {
        return static_cast<const Humanoid&>(ctx.body).IsMovable();
    };
    AddTransition(State::Attack, State::Chase, [recovered, range = style.attackRange](const ActionContext& ctx)
    {
        return recovered(ctx) && ctx.TargetDistance() > range * 2.0f;
    });
    AddChoice(State::Attack, State::Retreat, State::Strafe, recovered, [style](const ActionContext& ctx)
    {
        const auto& body = static_cast<const Humanoid&>(ctx.body);
        const bool lowHp = body.GetMaxHp() > 0 && body.GetHp() <= body.GetMaxHp() * style.lowHpRatio;
        return lowHp ? style.lowHpRetreatChance : style.retreatChance;
    });
    AddTransition(State::Retreat, State::CombatObserve, [seconds = style.retreatSec](const ActionContext& ctx)
    {
        return ctx.elapsedTime >= seconds;
    });
    AddChoice(State::CombatObserve, State::Strafe, State::Chase,
        [seconds = style.observeSec](const ActionContext& ctx) { return ctx.elapsedTime >= seconds; },
        [chance = style.strafeAfterObserveChance](const ActionContext&) { return chance; });
    AddTransition(State::Strafe, State::Chase, [seconds = style.strafeSec](const ActionContext& ctx)
    {
        return ctx.elapsedTime >= seconds;
    });
}

} // namespace onitaiji
