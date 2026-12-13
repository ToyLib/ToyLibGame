#include "KitBehavior/Actions/ChaseAction.h"
#include "KitPrefab/Humanoid.h"
#include "KitCharacter/CombatBehavior.h"
#include "KitBehavior/Actions/FleeActions.h"
#include "KitBehavior/Actions/MovementActions.h"

namespace toy::kit::character {
namespace {

// 攻撃の開始と後始末を担当する。攻撃後にどの行動を選ぶかは下の遷移規則で決める。
// Humanoid 固有の移動制限と攻撃判定を使うため、Humanoid 用の Action として定義する。
class AttackAction : public IAction
{
public:
    AttackAction(int clip, int idleClip, float range)
        : mClip(clip), mIdleClip(idleClip), mRange(range) {}

    void OnEnter(const ActionContext& ctx) override
    {
        mStarted = false;
        // Chase で攻撃を予約してから OnEnter が呼ばれるまでに、相手の移動や
        // ノックバックで間合いが変わることがある。ここでもう一度、攻撃できるか確かめる。
        // 開始できなければ mStarted は false のままなので、攻撃後の抽選を通らず追跡に戻る。
        if (!ctx.target || ctx.target->IsDefeated() || ctx.TargetDistance() > mRange) return;

        auto& body = static_cast<Humanoid&>(ctx.body);
        FaceTowardPointXZ(body, ctx.target->GetPosition());
        // NPC の攻撃判定はモーション開始時に開く。再生終了時は Humanoid::UpdateMovableRecovery
        // が移動制限を解除し、攻撃判定を閉じる。AI は IsMovable() で復帰を検知する。
        body.PlayAnimationOnce(mClip, mIdleClip);
        body.SetMovable(false);
        body.SetAttackColliderActive(true);
        mStarted = true;
    }

    void OnExit(const ActionContext& ctx) override
    {
        // 通常終了のほか、外部から別の状態を予約された場合にも判定を残さない。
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
    // 生成側で追加された通常行動も含めて状態機械を初期化し、この個体の Signal を一度だけ購読する。
    CompositeBehavior::OnStart(body);
    if (mTrigger == CombatTrigger::OnDamage)
    {
        static_cast<Humanoid&>(body).OnDamaged().Connect([this](const DamageEvent& event)
        {
            // 戦闘中に再び被弾した場合も、次の行動を Chase に予約し直す。
            // FieldScene は被弾モーションやノックバック中の AI 更新を止めているため、
            // 復帰後に追跡が始まる。致死ダメージなら死亡モーションのままにする。
            if (event.remainingHp > 0) RequestState(SkirmisherState::Chase);
        });
    }
}

CombatBehavior::CombatBehavior(const CombatBehaviorDesc& desc, SkirmisherState disengage)
    : CompositeBehavior(SkirmisherState::Idle), mTrigger(desc.trigger)
{
    using State = SkirmisherState;
    // 通常行動だけの個体にも同じクラスを使う。Idle などの登録はこの後 MakeSkirmisher が行う。
    if (mTrigger == CombatTrigger::None) return;

    const float loseRange = desc.disengageDistance;
    const auto& style = desc.personality;
    AddAction(State::Chase, std::make_unique<ChaseAction>(
        desc.motions.chase, desc.motions.idle, desc.animBlendSec, style.moveSpeed, style.attackRange));
    auto attack = std::make_unique<AttackAction>(desc.motions.attack, desc.motions.idle, style.attackRange);
    // AddAction に所有権を渡す前に参照先を保存し、遷移条件からこの個体の開始結果を読む。
    const auto* attackAction = attack.get();
    AddAction(State::Attack, std::move(attack));
    // 通常の逃走と違い、密着状態からも離脱したいので FleeAction の stopRange は 0 にする。
    AddAction(State::Retreat, std::make_unique<FleeAction>(
        desc.motions.retreat, desc.animBlendSec, style.retreatSpeed, 0.0f));
    AddAction(State::CombatObserve, std::make_unique<ObserveAction>(
        desc.motions.combatObserve, desc.animBlendSec, loseRange));

    AddAction(State::Strafe, std::make_unique<StrafeAction>(
        desc.motions.strafe, desc.animBlendSec, style.strafeSpeed));

    // CompositeBehavior は行動更新後に登録順で条件を調べ、最初に成立した遷移を次回適用する。
    // 全戦闘状態で対象の消失・撃破・距離超過を先に判定し、攻撃や抽選より戦闘終了を優先する。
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

    // 攻撃から復帰したとき、相手が間合いの2倍より遠ければ直接追い直す。
    // それより近ければ下の AddChoice で離脱か横移動を選ぶ。
    const auto recovered = [](const ActionContext& ctx)
    {
        return static_cast<const Humanoid&>(ctx.body).IsMovable();
    };
    AddTransition(State::Attack, State::Chase, [recovered, range = style.attackRange](const ActionContext& ctx)
    {
        return recovered(ctx) && ctx.TargetDistance() > range * 2.0f;
    });
    // recovered が成立したときに一度だけ抽選する。HP 未設定の個体は通常の離脱率を使う。
    AddChoice(State::Attack, State::Retreat, State::Strafe, recovered, [style](const ActionContext& ctx)
    {
        const auto& body = static_cast<const Humanoid&>(ctx.body);
        const bool lowHp = body.GetMaxHp() > 0 && body.GetHp() <= body.GetMaxHp() * style.lowHpRatio;
        return lowHp ? style.lowHpRetreatChance : style.retreatChance;
    });

    // 離脱を選んだ場合だけ観察を挟む。観察後の横移動と攻撃直後の横移動は、
    // どちらも同じ Strafe に合流し、指定時間が過ぎたら再び相手との間合いを詰める。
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

} // namespace toy::kit::character
