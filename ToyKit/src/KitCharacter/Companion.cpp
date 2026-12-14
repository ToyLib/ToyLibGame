#include "KitCharacter/Companion.h"
#include "KitCharacter/CharacterFactory.h"
#include "KitCharacter/CombatBehavior.h"

namespace toy::kit::character {
namespace {

class FollowLeader final : public IAction
{
public:
    FollowLeader(TargetHandle leader, const CombatBehaviorDesc& desc, CompanionDesc distances)
        : mLeader(leader), mDistances(distances), mIdle(desc.motions.idle),
          mRun(desc.motions.chase), mSpeed(desc.personality.moveSpeed) {}

    void OnEnter(const ActionContext&) override { mClip = -1; mFollowing = false; }

    void OnUpdate(const ActionContext& ctx, float dt) override
    {
        const auto* leader = mLeader.Resolve();
        mFollowing = leader && leader->IsActive() && !leader->IsDefeated() &&
            GetDistanceXZ(ctx.body, leader->GetPosition()) > (mFollowing ? mDistances.stopDistance : mDistances.followDistance);
        if (mFollowing)
        {
            FaceTowardPointXZ(ctx.body, leader->GetPosition());
            MoveTowardPointXZ(ctx.body, leader->GetPosition(), mSpeed, dt, mDistances.stopDistance);
        }
        const int clip = mFollowing ? mRun : mIdle;
        if (clip != mClip) ctx.body.PlayAnimationBlend(clip, 0.2f);
        mClip = clip;
    }

private:
    TargetHandle mLeader;
    CompanionDesc mDistances;
    int mIdle, mRun;
    float mSpeed;
    bool mFollowing = false;
    int mClip = -1;
};

class CompanionBehavior final : public CombatBehavior
{
public:
    CompanionBehavior(Prefab& leader, const CombatBehaviorDesc& desc, CompanionDesc distances)
        : CombatBehavior(desc, SkirmisherState::Idle), mLeader(leader.GetTargetHandle()), mDistances(distances)
    {
        EnableEnemyTeamTargeting();
        AddAction(SkirmisherState::Idle, std::make_unique<FollowLeader>(mLeader, desc, distances));
        AddSightTrigger(*this, {SkirmisherState::Idle}, desc.disengageDistance);
    }

    void OnUpdate(Prefab& body, float dt) override
    {
        const auto* leader = mLeader.Resolve();
        // 離れすぎたら合流するまで索敵を止める。
        mReturning = !leader || !leader->IsActive() || leader->IsDefeated() ||
            GetDistanceXZ(body, leader->GetPosition()) > (mReturning ? mDistances.returnDistance : mDistances.maxLeaderDistance);
        UpdateCombat(body, dt, !mReturning);
    }

private:
    TargetHandle mLeader;
    CompanionDesc mDistances;
    bool mReturning = false;
};
} // namespace

std::unique_ptr<Companion> CreateCompanion(const Character& c, toy::Application* app,
                                           const Vector3& pos, Prefab& leader)
{
    if (!c.hasCombat || !c.companion.IsValid()) return nullptr;
    auto body = MakeHumanoidDesc(c);
    body.colliderFlags = toy::C_PLAYER_TEAM | toy::C_BODY | toy::C_FOOT | toy::C_GROUND | toy::C_WALL;
    body.enableVision = true;
    body.visionTargetMask = toy::C_ENEMY_TEAM | toy::C_HURTBOX;

    CombatBehaviorDesc ai;
    ai.trigger = CombatTrigger::OnSight;
    ai.motions = c.motions;
    ai.personality = c.behavior.personality;
    ai.targeting = c.behavior.targeting;
    ai.disengageDistance = c.behavior.disengage;
    return MakeEnemy(app, pos, body, c.motions, std::make_unique<CompanionBehavior>(leader, ai, c.companion));
}

} // namespace toy::kit::character
