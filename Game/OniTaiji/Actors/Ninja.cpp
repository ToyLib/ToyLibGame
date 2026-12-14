#include "Ninja.h"
#include "KitBehavior/TargetSelector.h"
#include "KitCharacter/CharacterFactory.h"
#include "KitCharacter/CombatBehavior.h"

namespace onitaiji {
namespace {
using namespace toy::kit;
using namespace toy::kit::character;

class FollowLeader final : public IAction
{
public:
    FollowLeader(TargetHandle leader, const CombatBehaviorDesc& desc)
        : mLeader(leader), mIdle(desc.motions.idle), mRun(desc.motions.chase), mSpeed(desc.personality.moveSpeed) {}

    void OnEnter(const ActionContext&) override { mClip = -1; }

    void OnUpdate(const ActionContext& ctx, float dt) override
    {
        const auto* leader = mLeader.Resolve();
        const bool follow = leader && GetDistanceXZ(ctx.body, leader->GetPosition()) > (mClip == mRun ? 2.f : 4.f);
        if (follow)
        {
            FaceTowardPointXZ(ctx.body, leader->GetPosition());
            MoveTowardPointXZ(ctx.body, leader->GetPosition(), mSpeed, dt, 2.f);
        }
        const int clip = follow ? mRun : mIdle;
        if (clip != mClip) ctx.body.PlayAnimationBlend(clip, 0.2f);
        mClip = clip;
    }

private:
    TargetHandle mLeader;
    int mIdle, mRun;
    float mSpeed;
    int mClip = -1;
};

class NinjaBehavior final : public CombatBehavior
{
public:
    NinjaBehavior(Prefab& leader, const CombatBehaviorDesc& desc)
        : CombatBehavior(desc, SkirmisherState::Idle), mLeader(leader.GetTargetHandle())
    {
        AddAction(SkirmisherState::Idle, std::make_unique<FollowLeader>(mLeader, desc));
        AddSightTrigger(*this, {SkirmisherState::Idle}, desc.disengageDistance);
    }

    void OnUpdate(Prefab& body, float dt) override
    {
        const auto* leader = mLeader.Resolve();
        // 離れすぎたら合流するまで索敵を止める。
        mReturning = !leader || GetDistanceXZ(body, leader->GetPosition()) > (mReturning ? 4.f : 20.f);
        const auto* target = GetTarget().Resolve();
        if (mReturning || (target && !target->IsActive())) SetTarget(nullptr);
        else if (GetState() == SkirmisherState::Idle) SetTarget(TargetSelector{}.Select(body, GetTarget()));
        CombatBehavior::OnUpdate(body, dt);
    }

private:
    TargetHandle mLeader;
    bool mReturning = false;
};
} // namespace

std::unique_ptr<toy::kit::character::Skirmisher> MakeNinja(
    toy::Application* app, const std::filesystem::path& path, const Vector3& pos, toy::kit::Prefab& leader)
{
    const auto c = LoadCharacter(*app, path);
    if (!c || !c->hasCombat) return nullptr;

    auto body = MakeHumanoidDesc(*c);
    body.colliderFlags = toy::C_PLAYER_TEAM | toy::C_BODY | toy::C_FOOT | toy::C_GROUND | toy::C_WALL;
    body.enableVision = true;
    body.visionTargetMask = toy::C_ENEMY_TEAM | toy::C_HURTBOX;

    CombatBehaviorDesc ai;
    ai.trigger = CombatTrigger::OnSight;
    ai.motions = c->motions;
    ai.personality = c->behavior.personality;
    ai.disengageDistance = c->behavior.disengage;
    return MakeEnemy(app, pos, body, c->motions, std::make_unique<NinjaBehavior>(leader, ai));
}

} // namespace onitaiji
