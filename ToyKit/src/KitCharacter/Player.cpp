#include "KitCharacter/CharacterFactory.h"
#include "KitBehavior/MakeAgent.h"
#include "Camera/CameraManager.h"
#include "Camera/FollowCameraComponent.h"
#include "Camera/OrbitCameraComponent.h"

namespace toy::kit::character {

HumanoidDesc MakePlayerDesc(const Character& c)
{
    auto desc = MakeHumanoidDesc(c);
    desc.colliderFlags = toy::C_FOOT | toy::C_BODY | toy::C_PLAYER_TEAM;
    desc.enableGroundPose = false;
    desc.enablePlayerControl = true;
    desc.enableLockOnCombat = c.player.lockOn;
    desc.preferNearestLockOnTarget = true;
    desc.autoRetargetOnDefeat = true;
    desc.visionTargetMask = toy::C_ENEMY_TEAM | toy::C_HURTBOX;
    desc.lockBreakDist = c.player.breakDistance;
    desc.lockLostGraceSec = c.player.lostGraceSec;
    desc.freezeCameraYInAir = true;
    return desc;
}

namespace {
class StandardPlayerBehavior final : public IBehavior
{
public:
    StandardPlayerBehavior(const PlayerMotions& motions, bool canAttack)
        : mMotions(motions), mCanAttack(canAttack) {}

    void OnStart(Prefab& prefab) override
    {
        auto& body = static_cast<Humanoid&>(prefab);
        body.PlayAnimation(mMotions.idle);
        body.OnDamaged().Connect([&body, motions = mMotions](const DamageEvent& e)
        {
            body.SetAttackColliderActive(false);
            if (e.remainingHp == 0)
            {
                body.ReleaseTarget();
                body.PlayAnimationOnce(motions.death, -1);
            }
            else body.PlayAnimationOnce(motions.hitReact, motions.idle);
        });
    }

    void OnInput(Prefab& prefab, const InputState& input) override
    {
        auto& body = static_cast<Humanoid&>(prefab);
        if (body.IsDefeated()) return;
        if (input.IsButtonPressed(GameButton::B)) body.ReleaseTarget();
        if (!body.IsMovable() || body.IsPlayingAnimationOnce()) return;

        if (input.IsButtonPressed(GameButton::L2)) body.TryLockOnTarget();
        if (input.IsButtonPressed(GameButton::L1)) body.SelectPrevTarget();
        if (input.IsButtonPressed(GameButton::R1)) body.SelectNextTarget();

        if (input.IsButtonPressed(GameButton::A) && body.GetVerticalVelocity() == 0.0f)
            body.Jump();
        if (body.GetVerticalVelocity() != 0.0f)
            body.PlayAnimation(mMotions.jump);
        else if (mCanAttack && input.IsButtonPressed(GameButton::X))
            body.PlayAttack(mMotions.attack, mMotions.idle, {0.30f, 0.55f});
        else if (body.IsMoving())
            body.PlayAnimation(body.IsTargetLocked() ? mMotions.lockOnMove : mMotions.run);
        else
            body.PlayAnimation(mMotions.idle);
    }

private:
    PlayerMotions mMotions;
    bool mCanAttack;
};
} // namespace

std::unique_ptr<Player> CreatePlayer(const Character& c, Application* app, const Vector3& pos,
                                     const PlayerBehaviorFactory& factory)
{
    auto desc = MakePlayerDesc(c);
    auto behavior = factory ? factory(c.player, desc)
                            : std::make_unique<StandardPlayerBehavior>(c.player.motions, c.hasCombat);
    auto player = MakeAgent(app, desc, std::move(behavior), pos);
    auto& body = player->GetBody();
    body.OnPlayModeChanged().Connect([app, &body](const PlayModeEvent& e)
    {
        auto* cameras = app->GetCameraManager();
        if (e.locked) cameras->SetActiveCamera(body.GetFollowCamera());
        else cameras->SetActiveCamera(body.GetOrbitCamera());
    });
    return player;
}

} // namespace toy::kit::character
