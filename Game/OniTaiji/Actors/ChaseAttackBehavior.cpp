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
    : CompositeBehavior(ChaseAttackState::Idle)
{
    using State = ChaseAttackState;
    const float loseRange = desc.loseDistance * desc.loseRangeMultiplier;

    AddAction(State::Idle, std::make_unique<IdleAction>(desc.idleAnim, desc.animBlendSec));
    AddAction(State::Chase, std::make_unique<ChaseAction>(
        desc.chaseAnim, desc.idleAnim, desc.animBlendSec, desc.moveSpeed, desc.attackRange));
    auto attack = std::make_unique<AttackAction>(desc.attackAnim, desc.idleAnim, desc.attackRange);
    const auto* attackAction = attack.get();
    AddAction(State::Attack, std::move(attack));
    AddAction(State::Retreat, std::make_unique<FleeAction>(
        desc.chaseAnim, desc.animBlendSec, desc.retreatSpeed, 0.0f));
    AddAction(State::Observe, std::make_unique<ObserveAction>(
        desc.idleAnim, desc.animBlendSec, loseRange));

    AddAction(State::Strafe, std::make_unique<StrafeAction>(
        desc.strafeAnim, desc.animBlendSec, desc.strafeSpeed));

    const auto lost = [loseRange](const ActionContext& ctx)
    {
        return !ctx.target || ctx.target->IsDefeated() || ctx.TargetDistance() > loseRange;
    };
    AddTransition(State::Idle, State::Chase, [lost](const ActionContext& ctx)
    {
        return !lost(ctx) && ctx.body.HasSensorHit();
    });
    for (State state : {State::Chase, State::Attack, State::Retreat, State::Observe, State::Strafe})
    {
        AddTransition(state, State::Idle, lost);
    }
    AddTransition(State::Chase, State::Attack, [desc](const ActionContext& ctx)
    {
        return ctx.elapsedTime >= desc.attackCooldownSec && ctx.TargetDistance() <= desc.attackRange;
    });
    AddTransition(State::Attack, State::Chase, [attackAction](const ActionContext&)
    {
        return !attackAction->Started();
    });
    AddTransition(State::Attack, State::Retreat, [](const ActionContext& ctx)
    {
        return static_cast<const Humanoid&>(ctx.body).IsMovable();
    });
    AddTransition(State::Retreat, State::Observe, [seconds = desc.retreatSec](const ActionContext& ctx)
    {
        return ctx.elapsedTime >= seconds;
    });
    AddTransition(State::Observe, State::Strafe, [seconds = desc.observeSec](const ActionContext& ctx)
    {
        return ctx.elapsedTime >= seconds;
    });
    AddTransition(State::Strafe, State::Chase, [seconds = desc.strafeSec](const ActionContext& ctx)
    {
        return ctx.elapsedTime >= seconds;
    });
}

} // namespace onitaiji
