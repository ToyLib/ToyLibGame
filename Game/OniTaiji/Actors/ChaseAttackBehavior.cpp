#include "ChaseAttackBehavior.h"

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

ChaseAttackBehavior::ChaseAttackBehavior(const ChaseAttackBehaviorDesc& desc)
    : CompositeBehavior(SkirmisherState::Idle)
{
    using State = SkirmisherState;
    AddAction(State::Idle, std::make_unique<IdleAction>(desc.idleAnim, desc.animBlendSec));
    const float loseRange = desc.loseDistance * desc.loseRangeMultiplier;
    AddTransition(State::Idle, State::Chase, [loseRange](const ActionContext& ctx)
    {
        return ctx.target && !ctx.target->IsDefeated() && ctx.TargetDistance() <= loseRange
            && ctx.body.HasSensorHit();
    });
    AddCombatPattern(*this, desc, State::Idle);
}

void AddCombatPattern(CompositeBehavior<SkirmisherState>& ai, const ChaseAttackBehaviorDesc& desc,
                      SkirmisherState disengage)
{
    using State = SkirmisherState;
    const float loseRange = desc.loseDistance * desc.loseRangeMultiplier;
    ai.AddAction(State::Chase, std::make_unique<ChaseAction>(
        desc.chaseAnim, desc.idleAnim, desc.animBlendSec, desc.moveSpeed, desc.attackRange));
    auto attack = std::make_unique<AttackAction>(desc.attackAnim, desc.idleAnim, desc.attackRange);
    const auto* attackAction = attack.get();
    ai.AddAction(State::Attack, std::move(attack));
    ai.AddAction(State::Retreat, std::make_unique<FleeAction>(
        desc.chaseAnim, desc.animBlendSec, desc.retreatSpeed, 0.0f));
    ai.AddAction(State::CombatObserve, std::make_unique<ObserveAction>(
        desc.idleAnim, desc.animBlendSec, loseRange));

    ai.AddAction(State::Strafe, std::make_unique<StrafeAction>(
        desc.strafeAnim, desc.animBlendSec, desc.strafeSpeed));

    const auto lost = [loseRange](const ActionContext& ctx)
    {
        return !ctx.target || ctx.target->IsDefeated() || ctx.TargetDistance() >= loseRange;
    };
    for (State state : {State::Chase, State::Attack, State::Retreat, State::CombatObserve, State::Strafe})
    {
        ai.AddTransition(state, disengage, lost);
    }
    ai.AddTransition(State::Chase, State::Attack, [desc](const ActionContext& ctx)
    {
        return ctx.elapsedTime >= desc.attackCooldownSec && ctx.TargetDistance() <= desc.attackRange;
    });
    ai.AddTransition(State::Attack, State::Chase, [attackAction](const ActionContext&)
    {
        return !attackAction->Started();
    });
    // 相手がすでに離れていれば、さらに間合いを広げずに追い直す。
    const auto recovered = [](const ActionContext& ctx)
    {
        return static_cast<const Humanoid&>(ctx.body).IsMovable();
    };
    ai.AddTransition(State::Attack, State::Chase, [recovered, range = desc.attackRange](const ActionContext& ctx)
    {
        return recovered(ctx) && ctx.TargetDistance() > range * 2.0f;
    });
    ai.AddChoice(State::Attack, State::Retreat, State::Strafe, recovered, [desc](const ActionContext& ctx)
    {
        const auto& body = static_cast<const Humanoid&>(ctx.body);
        const bool lowHp = body.GetMaxHp() > 0 && body.GetHp() <= body.GetMaxHp() * desc.lowHpRatio;
        return lowHp ? desc.lowHpRetreatChance : desc.retreatChance;
    });
    ai.AddTransition(State::Retreat, State::CombatObserve, [seconds = desc.retreatSec](const ActionContext& ctx)
    {
        return ctx.elapsedTime >= seconds;
    });
    ai.AddChoice(State::CombatObserve, State::Strafe, State::Chase,
        [seconds = desc.observeSec](const ActionContext& ctx) { return ctx.elapsedTime >= seconds; },
        [chance = desc.strafeAfterObserveChance](const ActionContext&) { return chance; });
    ai.AddTransition(State::Strafe, State::Chase, [seconds = desc.strafeSec](const ActionContext& ctx)
    {
        return ctx.elapsedTime >= seconds;
    });
}

} // namespace onitaiji
