#include "KitCharacter/CharacterFactory.h"
#include "KitBehavior/MakeAgent.h"
#include "Camera/CameraManager.h"
#include "Camera/FollowCameraComponent.h"
#include "Camera/OrbitCameraComponent.h"

namespace toy::kit::character {

CharacterDesc MakePlayerDesc(const CharacterData& c)
{
    auto desc = MakeCharacterDesc(c);
    desc.idleClip = c.player.motions.idle;
    desc.colliderFlags = toy::C_FOOT | toy::C_BODY | toy::C_PLAYER_TEAM;
    desc.enablePlayerControl = true;
    desc.enableLockOnCombat = c.player.lockOn;
    desc.preferNearestLockOnTarget = true;
    desc.autoRetargetOnDefeat = true;
    desc.visionFilter = EnemyBodyFilter();
    desc.lockBreakDist = c.player.breakDistance;
    desc.lockLostGraceSec = c.player.lostGraceSec;
    desc.freezeCameraYInAir = true;
    desc.orbitWallCollision = c.player.orbitWallCollision;
    desc.followWallCollision = c.player.followWallCollision;
    return desc;
}

namespace {
//=============================================================================
// StandardPlayerBehavior
//  ゲーム側で操作を指定しない場合に使う。被弾時は攻撃判定を止め、残り HP で演出を切り替える。
//=============================================================================
class StandardPlayerBehavior final : public IBehavior
{
public:
    StandardPlayerBehavior(const PlayerMotions& motions, bool canAttack)
        : mMotions(motions), mCanAttack(canAttack) {}

    void OnStart(Prefab& prefab) override
    {
        auto& body = static_cast<Character&>(prefab);
        body.PlayAnimation(mMotions.idle);
        body.OnDamaged().Connect([&body, motions = mMotions](const DamageEvent& e)
        {
            body.SetAttackColliderActive(false);
            if (e.remainingHp == 0)
            {
                body.ReleaseTarget();
                body.PlayAnimationOnce(motions.death, -1);
            }
            else
            {
                body.PlayAnimationOnce(motions.hitReact, motions.idle);
            }
        });
    }

    void OnInput(Prefab& prefab, const InputState& input) override
    {
        auto& body = static_cast<Character&>(prefab);
        if (body.IsDefeated())
        {
            return;
        }
        // 移動制限中や単発アニメーションの再生中もロック解除は受け付ける。
        if (input.IsButtonPressed(GameButton::B))
        {
            body.ReleaseTarget();
        }
        if (!body.IsMovable() || body.IsPlayingAnimationOnce())
        {
            return;
        }

        if (input.IsButtonPressed(GameButton::L2))
        {
            body.TryLockOnTarget();
        }
        if (input.IsButtonPressed(GameButton::L1))
        {
            body.SelectPrevTarget();
        }
        if (input.IsButtonPressed(GameButton::R1))
        {
            body.SelectNextTarget();
        }

        if (input.IsButtonPressed(GameButton::A) && body.GetVerticalVelocity() == 0.0f)
        {
            body.Jump();
        }
        if (body.GetVerticalVelocity() != 0.0f)
        {
            body.PlayAnimation(mMotions.jump);
        }
        else if (mCanAttack && input.IsButtonPressed(GameButton::X))
        {
            body.PlayAttack(mMotions.attack, mMotions.idle, {0.30f, 0.55f});
        }
        else if (body.IsMoving())
        {
            body.PlayAnimation(body.IsTargetLocked() ? mMotions.lockOnMove : mMotions.run);
        }
        else
        {
            body.PlayAnimation(mMotions.idle);
        }
    }

private:
    PlayerMotions mMotions;
    bool mCanAttack;
};
} // namespace

std::unique_ptr<Agent<Character>> CreatePlayer(const CharacterData& c, Application* app, const Vector3& pos,
                                     const PlayerBehaviorFactory& factory)
{
    auto desc = MakePlayerDesc(c);
    auto behavior = factory ? factory(c.player, desc)
                            : std::make_unique<StandardPlayerBehavior>(c.player.motions, c.hasCombat);
    auto player = MakeAgent(app, desc, std::move(behavior), pos);
    auto& body = player->GetBody();
    // 操作を差し替えた場合も、ロック状態に連動してカメラを切り替える。
    body.OnPlayModeChanged().Connect([app, &body](const PlayModeEvent& e)
    {
        auto* cameras = app->GetCameraManager();
        if (e.locked)
        {
            cameras->SetActiveCamera(body.GetFollowCamera());
        }
        else
        {
            cameras->SetActiveCamera(body.GetOrbitCamera());
        }
    });
    return player;
}

} // namespace toy::kit::character
