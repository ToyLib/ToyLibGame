#include "OnitaijiPlayer.h"
#include "Audio/SoundMixer.h"

#include <iostream>

namespace onitaiji {

namespace {

toy::kit::HumanoidDesc MakeOnitaijiPlayerDesc()
{
    toy::kit::HumanoidDesc desc;

    desc.model         = "Hero/hero_f.gltf";
    desc.scale          = 0.1f;
    desc.yawOffsetDeg    = 180.0f;
    desc.toonRender      = true;
    desc.contourFactor   = 1.01f;
    desc.contourColor    = Vector3(0.2f, 0.2f, 0.2f);

    desc.colliderOffset = Vector3(0.0f, 0.0f, 0.0f);
    desc.colliderScale  = Vector3(0.5f, 1.0f, 0.4f);
    desc.colliderFlags  = toy::C_FOOT | toy::C_BODY | toy::C_PLAYER_TEAM;

    desc.displayName = "Toby";
    desc.fontPath    = "Font/rounded-mplus-1c-bold.ttf";
    desc.nameYOffset = 3.5f; // モデル実寸(scale 0.1fで頭頂高さ約2.7m)+他NPCと同程度の余白を見た仮値、要調整

    // 近接攻撃用コライダー（本体の少し前方。値は検知確認用の仮値、要調整）
    desc.enableAttackCollider = true;
    desc.attackColliderOffset = Vector3(0.0f, 0.0f, 1.2f);
    desc.attackColliderScale  = Vector3(0.6f, 1.0f, 0.9f);
    desc.attackDamage         = 10;

    desc.enableGroundPose = false; // アニメは自前で制御

    desc.enableLockOnCombat = true; // プレイヤー操作: Free/Locked切換え・カメラ・索敵を有効化
    desc.preferNearestLockOnTarget = true;
    desc.autoRetargetOnDefeat = true;

    desc.sensorFovDeg           = 60.0f;
    desc.sensorMaxDist          = 40.0f;
    desc.sensorNearOverrideDist = 20.0f;

    desc.lockBreakDist    = 35.0f;
    desc.lockLostGraceSec = 0.7f;

    desc.footstepSound = "Hero/Walk.wav";

    desc.freezeCameraYInAir = true;

    return desc;
}

//=============================================================================
// PlayerControlBehavior
//  プレイヤーの入力（IBehavior::OnInput）を受けて、どのアニメーションを
//  再生するか（ゲーム固有の意味づけ）だけを担当する。
//  移動/ロックオンの選択・解除ロジックそのものは Humanoid が持つ
//  （Humanoid::OnUpdate 経由で自動的に処理される）ため、OnUpdate は不要。
//
//  カメラの実際の切換え（CameraManager::SetActiveCamera）だけは、
//  Humanoid が OnitaijiPlayer/NPC 共通の Prefab であるため Humanoid 自身では行わず、
//  OnPlayModeChanged() Signal（ターゲットをロックしたかどうかの事実のみ）を
//  受けて「どちらのカメラを有効化するか」を判断した上でここで実行する
//  （設計方針 7/9）。
//
//  Humanoid 固有のメソッド（SelectNextTarget 等）を使うため、Prefab& を
//  Humanoid& へ static_cast する。ChaseBehavior のような「どの Prefab でも
//  動く」汎用性は無いが、そもそも OnitaijiPlayer 用の振る舞いは Humanoid 専用でよい。
//=============================================================================
class PlayerControlBehavior : public toy::kit::IBehavior
{
public:
    explicit PlayerControlBehavior(toy::Application* app) : mApp(app) {}

    void OnStart(toy::kit::Prefab& body) override
    {
        mBody = static_cast<toy::kit::Humanoid*>(&body);

        mBody->OnAttackHit().Connect([this](const toy::kit::AttackHitEvent& hit)
        {
            HandleAttackHit(hit);
        });
        mBody->OnAttackReceived().Connect(HandleAttackReceived);

        mBody->OnPlayModeChanged().Connect(
            [this](const toy::kit::PlayModeEvent& e)
            {
                if (e.locked)
                {
                    mApp->GetCameraManager()->SetActiveCamera(mBody->GetFollowCamera());
                }
                else
                {
                    mApp->GetCameraManager()->SetActiveCamera(mBody->GetOrbitCamera());
                }
            });
    }

    void OnInput(toy::kit::Prefab& /*body*/, const toy::InputState& state) override
    {
        const bool release = state.IsButtonPressed(toy::GameButton::B) && !state.IsButtonDown(toy::GameButton::L2);
        if (mBody->IsHitStopping())
        {
            if (release) mBody->ReleaseTarget();
            return;
        }

        const int moveMotion = mBody->IsTargetLocked() ? H_WalkSS : H_Run;
        UpdateMovementAnimation(state, moveMotion);

        SelectTarget(state);

        if (state.IsButtonDown(toy::GameButton::L2))
        {
            InputAttack(state);
        }

        // Bでロック解除（L2と競合しないようガード）
        if (release)
        {
            mBody->ReleaseTarget();
        }
    }

private:
    void HandleAttackHit([[maybe_unused]] const toy::kit::AttackHitEvent& hit)
    {
        mBody->StartHitStop(0.08f);
        mApp->GetSoundMixer()->PlaySoundEffect("Hero/Attack.wav");
#ifndef NDEBUG
        std::cout << "[OnitaijiPlayer] Hit: " << hit.damage
                  << " damage, remaining HP: " << hit.remainingHp << '\n';
#endif
    }

    static void HandleAttackReceived([[maybe_unused]] const toy::kit::AttackReceivedEvent& hit)
    {
#ifndef NDEBUG
        std::cout << "[OnitaijiPlayer] Received attack: " << hit.attackDamage << '\n';
#endif
    }

    // アニメーションID（Hero/hero_f.gltf に対応）
    enum PlayerMotion
    {
        H_Dead     = 0,
        H_Guard    = 1,
        H_Hit1     = 2,
        H_Hit2     = 3,
        H_Jump     = 4,
        H_JumpSS   = 5,
        H_Kick     = 6,
        H_KickSS   = 7,
        H_Pump     = 9,
        H_PumpSS   = 10,
        H_Run      = 11,
        H_RunSS    = 12,
        H_Slash    = 13,
        H_Spin     = 14,
        H_Stab     = 15,
        H_Standing = 16,
        H_Stand    = 17,
        H_Walk     = 18,
        H_WalkSS   = 19
    };

    void SelectTarget(const toy::InputState& state)
    {
        if (state.IsButtonPressed(toy::GameButton::L1)) mBody->SelectPrevTarget();
        if (state.IsButtonPressed(toy::GameButton::R1)) mBody->SelectNextTarget();
    }

    void InputAttack(const toy::InputState& state)
    {
        if (!mBody->IsTargetLocked()) return;
        if (!mBody->IsMovable())  return;

        mBody->SetAnimPlayRate(1.5f);

        if (state.IsButtonPressed(toy::GameButton::B))
        {
            mBody->PlayAttack(H_Slash, H_Stand, { 0.30f, 0.55f, 3.0f, 2.5f });
        }
        else if (state.IsButtonPressed(toy::GameButton::X))
        {
            mBody->PlayAttack(H_Spin, H_Stand, { 0.20f, 0.75f, 3.0f, 1.0f });
        }
        else if (state.IsButtonPressed(toy::GameButton::Y))
        {
            mBody->PlayAttack(H_Stab, H_Stand, { 0.35f, 0.55f, 3.0f, 4.0f });
        }
        else
        {
            return;
        }

        mApp->GetSoundMixer()->PlaySoundEffect("Hero/Shake.wav", 0.5f);
    }

    // UpdateMovementAnimation（旧 ApplyGroundMoveAndAnim 相当）
    //  移動入力自体は Humanoid 内の MoveComponent が自前で処理済み。
    //  ここでは現在の移動/接地状態からアニメーションだけを選ぶ。
    void UpdateMovementAnimation(const toy::InputState& state, int moveMotion)
    {
        mBody->SetAnimPlayRate(1.5f);

        if (!mBody->IsMovable())
        {
            // 攻撃中ロックからの復帰は Humanoid 側が自動で行う
            return;
        }

        if (state.IsButtonPressed(toy::GameButton::A))
        {
            mBody->Jump();
            mBody->PlayAnimationOnce(H_Jump, H_Stand);
        }

        if (mBody->GetVerticalVelocity() != 0.0f)
        {
            mBody->PlayAnimation(H_Jump);
        }
        else if (!mBody->IsMoving())
        {
            mBody->PlayAnimation(H_Stand);
        }
        else
        {
            mBody->PlayAnimation(moveMotion);
        }
    }

    toy::kit::Humanoid* mBody = nullptr;
    toy::Application*   mApp  = nullptr;
};

} // namespace

//-----------------------------------------------------------------------------
std::unique_ptr<OnitaijiPlayer> MakeOnitaijiPlayer(toy::Application* app)
{
    auto player = std::make_unique<OnitaijiPlayer>(app, std::make_unique<PlayerControlBehavior>(app), MakeOnitaijiPlayerDesc());
    player->GetBody().SetPosition(Vector3(0.0f, 30.0f, 0.0f));
    player->GetBody().SetRotation(Quaternion(Vector3::UnitY, Math::ToRadians(180.0f)));
    return player;
}

} // namespace onitaiji
