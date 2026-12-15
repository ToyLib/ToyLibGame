#include "KitBehavior/MakeAgent.h"
#include "KitBehavior/TargetSelector.h"
#include "KitCharacter/Skirmisher.h"
#include "KitCharacter/CombatBehavior.h"
#include "Routines.h"

namespace toy::kit::character {

TargetHandle SelectPlayerTeamTarget(const Prefab& observer, TargetHandle current, TargetPolicy policy)
{
    // センサーのマスクは OR 判定。候補には同じ Collider 上の両フラグを要求する。
    const TargetSelector selector{.requiredFlags = toy::C_PLAYER_TEAM | toy::C_BODY, .policy = policy};
    return selector.Select(observer, current);
}

// 生成時の設定は一時オブジェクトの場合があるため、被弾通知にはクリップ番号を値で渡す。
std::unique_ptr<Agent<Character>> MakeEnemy(toy::Application* app, const Vector3& position,
                                 const toy::kit::CharacterDesc& bodyDesc, const CharacterMotions& motions,
                                 std::unique_ptr<toy::kit::IBehavior> behavior)
{
    auto agent = toy::kit::MakeAgent(app, bodyDesc, std::move(behavior), position);
    auto& body = agent->GetBody();
    // 初回の待機は既定のクリップ0（死亡）からブレンドせず、指定した姿勢で出現させる。
    body.PlayAnimation(motions.idle);
    body.OnDamaged().Connect([&body, deathClip = motions.death, hitReactClip = motions.hitReact,
                              despawnOnDeath = bodyDesc.despawnOnDeath]
                             (const toy::kit::DamageEvent& event)
    {
        body.SetAttackColliderActive(false);
        if (event.remainingHp == 0)
        {
            body.PlayAnimationOnce(deathClip, -1); // 遷移先なしで最後のポーズを保持する。
            body.BeginDying(despawnOnDeath);
        }
        else
        {
            body.PlayAnimationOnce(hitReactClip);
        }
        body.StartHitStop(0.08f);
    });
    return agent;
}

//-----------------------------------------------------------------------------
std::unique_ptr<CombatBehavior> BuildSkirmisherBehavior(const SkirmisherBehaviorDesc& behaviorDesc)
{
    const auto& combat = behaviorDesc.combat;
    const auto routine = SelectRoutine(behaviorDesc);
    auto behavior = std::make_unique<CombatBehavior>(combat, routine.home);

    // 同じ状態からの遷移は先に登録したものが勝つので、発見は普段の行動より先に登録する。
    // OnDamage の場合は CombatBehavior::OnStart で被弾通知を購読する。
    if (combat.trigger == CombatTrigger::OnSight)
    {
        AddSightTrigger(*behavior, routine.states, combat.disengageDistance);
    }
    routine.add(*behavior);
    return behavior;
}

std::unique_ptr<Agent<Character>> MakeSkirmisher(toy::Application* app, const Vector3& position, toy::kit::Prefab* target,
                                            const toy::kit::CharacterDesc& bodyDesc,
                                            const SkirmisherBehaviorDesc& behaviorDesc)
{
    auto behavior = BuildSkirmisherBehavior(behaviorDesc);
    behavior->SetTarget(target);
    return MakeEnemy(app, position, bodyDesc, behaviorDesc.combat.motions, std::move(behavior));
}

} // namespace toy::kit::character
