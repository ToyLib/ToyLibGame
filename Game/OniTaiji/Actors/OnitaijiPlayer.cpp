#include "OnitaijiPlayer.h"
#include "KitCharacter/CharacterFactory.h"
#include "FireBall.h"
#include "HealEffect.h"
#include "../UI/PlayerHud.h"
#include "Audio/SoundMixer.h"
#include "KitBehavior/MovementUtil.h"
#include "Physics/ColliderComponent.h"

#include <algorithm>
#include <iostream>
#include <vector>

namespace onitaiji {

namespace {

toy::kit::HumanoidDesc MakeOnitaijiPlayerDesc(const toy::kit::character::Character& character)
{
    auto desc = toy::kit::character::MakeHumanoidDesc(character);
    desc.colliderFlags = toy::C_FOOT | toy::C_BODY | toy::C_PLAYER_TEAM;
    desc.enableGroundPose = false; // アニメは自前で制御

    desc.enableLockOnCombat = true; // プレイヤー操作: Free/Locked切換え・カメラ・索敵を有効化
    desc.preferNearestLockOnTarget = true;
    desc.autoRetargetOnDefeat = true;

    desc.visionTargetMask = toy::C_ENEMY_TEAM | toy::C_HURTBOX;

    desc.lockBreakDist    = 35.0f;
    desc.lockLostGraceSec = 0.7f;

    desc.footstepSound = "SE/Walk.wav";

    desc.freezeCameraYInAir = true;

    return desc;
}

//=============================================================================
// PlayerControlBehavior
//  プレイヤーの入力（IBehavior::OnInput）を受けて、どのアニメーションを
//  再生するか（ゲーム固有の意味づけ）だけを担当する。
//  移動/ロックオンの選択・解除ロジックそのものは Humanoid が持つ
//  （Humanoid::OnUpdate 経由で自動的に処理される）。
//  OnUpdate では魔法（飛び道具の FireBall と回復）の発動と回収、
//  および HP が0になった後の起き上がり、MP の管理と HUD の更新を扱う。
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
        // 最初の入力処理を待つと、モデル先頭の H_Dead が再生されてしまう。
        mBody->PlayAnimation(H_Stand);
        mHud  = std::make_unique<PlayerHud>(mApp);

        mBody->OnAttackHit().Connect([this](const toy::kit::AttackHitEvent& hit)
        {
            HandleAttackHit(hit);
        });
        mBody->OnAttackReceived().Connect(HandleAttackReceived);

        mBody->OnDamaged().Connect([this](const toy::kit::DamageEvent& e)
        {
            if (e.remainingHp == 0) FallDown();
        });

        mBody->OnAttackActive().Connect([this](const toy::kit::AttackActiveEvent& e)
        {
            // 生成は OnUpdate で行う（Actor 更新中の通知なので予約だけする）。
            if (e.clipIndex == H_Stab) mFireRequested = true;
            if (e.clipIndex == H_Spin) mHealRequested = true;
        });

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

    void OnUpdate(toy::kit::Prefab& /*body*/, float deltaTime) override
    {
        mMagicCooldown = std::max(0.0f, mMagicCooldown - deltaTime);

        if (mReviveRemaining > 0.0f)
        {
            mReviveRemaining -= deltaTime;
            if (mReviveRemaining <= 0.0f) Revive();
        }

        if (mHealRequested)
        {
            mHealRequested = false;
            CastHealNow(kHealAmount);
        }
        if (mHealEffect)
        {
            mHealEffect->Update(mBody->GetPosition());
            if (mHealEffect->IsFinished()) mHealEffect.reset();
        }

        if (mFireRequested)
        {
            mFireRequested = false;
            ShootFireBall();
        }

        for (auto& ball : mFireBalls)
        {
            if (ball->Update(deltaTime, mBody->GetLockedTarget()))
            {
                mApp->GetSoundMixer()->PlaySoundEffect("SE/Hit.wav");
            }
        }
        std::erase_if(mFireBalls, [](const auto& ball) { return ball->IsFinished(); });

        // MP は時間で回復する。倒れている間は回復しない。
        if (!mBody->IsDefeated()) mMp = std::min(kMaxMp, mMp + kMpRegenPerSec * deltaTime);
        mHud->SetValues(mBody->GetHp(), mBody->GetMaxHp(), static_cast<int>(mMp), static_cast<int>(kMaxMp));
        mHud->SetMagicProgress(1.0f - mMagicCooldown / mMagicCooldownDuration);
    }

    void OnInput(toy::kit::Prefab& /*body*/, const toy::InputState& state) override
    {
        if (mBody->IsDefeated()) return; // 倒れている間は操作を受け付けない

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
        mApp->GetSoundMixer()->PlaySoundEffect("SE/Attack.wav");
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
        if (!mBody->IsMovable()) return;

        mBody->SetAnimPlayRate(1.5f);

        // 回復魔法はロックしていなくても使える。
        if (state.IsButtonPressed(toy::GameButton::X))
        {
            CastHeal();
            return;
        }
        if (state.IsButtonPressed(toy::GameButton::B))
        {
            if (!mBody->TryLockOnTarget()) return;
            mBody->PlayAttack(H_Slash, H_Stand, { 0.30f, 0.55f, 3.0f, 2.5f }, toy::AnimFlags::Trail);
        }
        else if (state.IsButtonPressed(toy::GameButton::Y))
        {
            if (!mBody->TryLockOnTarget()) return;
            if (!TryUseMagic(kFireMpCost, kFireCooldownSec)) return;

            // 飛び道具: 近接判定は出さず、hitStart の時点で OnAttackActive を受けて撃つ。
            const auto* target = mBody->GetLockedTarget();
            mCastTargetId = toy::kit::Prefab::TargetId(target);
            FaceTowardPointXZ(*mBody, target->GetCenterPosition());
            mBody->PlayAttack(H_Stab, H_Stand, { 0.35f, 0.55f, 0.0f, 0.0f, 1.0f, false }, toy::AnimFlags::Trail);
            mApp->GetSoundMixer()->PlaySoundEffect("SE/FireCast.wav", 0.5f);
            return; // 下の剣の素振り音は鳴らさない
        }
        else
        {
            return;
        }

        mApp->GetSoundMixer()->PlaySoundEffect("SE/Shake.wav", 0.5f);
    }

    void FallDown()
    {
        // 発動前の魔法は取り消し、ロックを外して最後のポーズで倒れたままにする。
        mFireRequested = false;
        mHealRequested = false;
        mBody->SetAttackColliderActive(false);
        mBody->ReleaseTarget();
        mBody->SetAnimPlayRate(1.0f);
        mBody->PlayAnimationOnce(H_Dead, -1);
        mReviveRemaining = kReviveSec;
    }

    void Revive()
    {
        CastHealNow(mBody->GetMaxHp());
        mMp = kMaxMp;
        mMagicCooldown = 0.0f;
        mBody->PlayAnimation(H_Stand);
    }

    void CastHealNow(int amount)
    {
        mBody->Heal(amount);
        mHealEffect = std::make_unique<HealEffect>(mApp, mBody->GetPosition());
    }

    // 待ち時間は全魔法で共通。長さは直前に使った魔法で決まる。
    bool TryUseMagic(float mpCost, float cooldownSec)
    {
        if (mMagicCooldown > 0.0f || mMp < mpCost) return false;
        mMp -= mpCost;
        mMagicCooldown         = cooldownSec;
        mMagicCooldownDuration = cooldownSec;
        return true;
    }

    void CastHeal()
    {
        if (!TryUseMagic(kHealMpCost, kHealCooldownSec)) return;

        // 近接判定は出さず、hitStart の時点で OnAttackActive を受けて回復する。
        mBody->PlayAttack(H_Spin, H_Stand, { 0.35f, 0.55f, 0.0f, 0.0f, 1.0f, false });
        mApp->GetSoundMixer()->PlaySoundEffect("SE/Cast.wav", 0.5f);
    }

    void ShootFireBall()
    {
        const Vector3 position = mBody->GetPosition() + mBody->GetForward() * kFireForwardOffset
                               + Vector3(0.0f, kFireHeight, 0.0f);

        // 撃つ前にロックが外れた・切り替わった場合は正面へ直進する。
        const auto* target = mBody->GetLockedTarget();
        if (!mCastTargetId || toy::kit::Prefab::TargetId(target) != mCastTargetId) target = nullptr;
        Vector3 direction = target ? target->GetCenterPosition() - position : mBody->GetForward();
        if (direction.LengthSq() < Math::NearZeroEpsilon) direction = mBody->GetForward();
        direction.Normalize();

        mFireBalls.push_back(std::make_unique<FireBall>(mApp, position, direction, target));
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

    static constexpr float kFireCooldownSec = 2.0f; // 仮値
    static constexpr float kFireHeight      = 1.6f; // 胸の高さ（仮値）
    static constexpr int   kHealAmount      = 30;   // 仮値
    static constexpr float kHealCooldownSec = 4.0f; // 仮値
    static constexpr float kReviveSec       = 4.0f; // 倒れてから起き上がるまで（仮値）
    static constexpr float kMaxMp           = 100.0f; // MP 関連はすべて仮値
    static constexpr float kMpRegenPerSec   = 4.0f;
    static constexpr float kFireMpCost      = 10.0f;
    static constexpr float kHealMpCost      = 25.0f;
    static constexpr float kFireForwardOffset = 0.4f; // 体の前方への距離（仮値）

    toy::kit::Humanoid* mBody = nullptr;
    toy::Application*   mApp  = nullptr;

    std::vector<std::unique_ptr<FireBall>> mFireBalls;
    uint64_t mCastTargetId = 0;
    bool                                   mFireRequested = false;

    std::unique_ptr<HealEffect> mHealEffect;
    bool                        mHealRequested = false;

    float mReviveRemaining = 0.0f; // 0より大きい間は倒れている

    float mMp = kMaxMp;
    float mMagicCooldown         = 0.0f;
    float mMagicCooldownDuration = kFireCooldownSec;
    std::unique_ptr<PlayerHud> mHud;
};

} // namespace

//-----------------------------------------------------------------------------
std::unique_ptr<OnitaijiPlayer> MakeOnitaijiPlayer(toy::Application* app)
{
    const auto loaded = toy::kit::character::LoadCharacter(*app, "Characters/Toby.json");
    if (!loaded) return nullptr;
    if (!loaded->hasCombat)
    {
        std::cerr << "Characters/Toby.json に combat が必要です。\n";
        return nullptr;
    }
    const auto desc = MakeOnitaijiPlayerDesc(*loaded);

    /* 手動設定の場合は上の読み込みと desc の作成を以下に置き換える。
    toy::kit::character::Character c;
    c.id = "Toby";
    c.name = "Toby";
    c.model = "Hero/hero_f.gltf";
    c.scale = .1f;
    c.yaw = 180;
    c.appearance.toon = true;
    c.appearance.contour = 1.01f;
    c.appearance.font = "Font/rounded-mplus-1c-bold.ttf";
    c.appearance.nameHeight = 3.5f;
    c.appearance.showHpOnNameBoard = false;
    c.body.scale = {.5f, 1, .4f};
    c.hp = 100;
    c.damage = 10;
    c.attack.offset = {0, 0, 1.2f};
    c.attack.scale = {.6f, 1, .9f};
    c.fov = 60;
    c.sight = 40;
    c.nearDistance = 20;
    const auto desc = MakeOnitaijiPlayerDesc(c);
    */

    auto player = std::make_unique<OnitaijiPlayer>(app, std::make_unique<PlayerControlBehavior>(app), desc);
    player->GetBody().SetPosition(Vector3(0.0f, 30.0f, 0.0f));
    player->GetBody().SetRotation(Quaternion(Vector3::UnitY, Math::ToRadians(180.0f)));
    return player;
}

} // namespace onitaiji
