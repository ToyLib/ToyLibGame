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

//-----------------------------------------------------------------------------
PlayerControlBehavior::PlayerControlBehavior(toy::Application* app, const toy::kit::character::PlayerMotions& motions)
    : mApp(app), mMotions(motions) {}

//-----------------------------------------------------------------------------
PlayerControlBehavior::~PlayerControlBehavior() = default;

//-----------------------------------------------------------------------------
void PlayerControlBehavior::OnStart(toy::kit::Prefab& body)
{
    mBody = static_cast<toy::kit::Character*>(&body);
    // 最初の入力処理を待つと、モデル先頭の死亡クリップが再生されてしまう。
    mBody->PlayAnimation(mMotions.idle);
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
        if (mSpell == Spell::Fire && e.clipIndex == H_Stab) mFireRequested = true;
        if (mSpell == Spell::Heal && e.clipIndex == H_Spin) mHealRequested = true;
        mSpell = Spell::None;
    });
}

//-----------------------------------------------------------------------------
void PlayerControlBehavior::OnUpdate(toy::kit::Prefab& /*body*/, float deltaTime)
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
            mApp->GetSoundMixer()->PlaySoundEffect2D("Studio/SE/Hit.wav");
        }
    }
    std::erase_if(mFireBalls, [](const auto& ball) { return ball->IsFinished(); });

    // MP は時間で回復する。倒れている間は回復しない。
    if (!mBody->IsDefeated()) mMp = std::min(kMaxMp, mMp + kMpRegenPerSec * deltaTime);
    mHud->SetValues(mBody->GetHp(), mBody->GetMaxHp(), static_cast<int>(mMp), static_cast<int>(kMaxMp));
    mHud->SetMagicProgress(1.0f - mMagicCooldown / mMagicCooldownDuration);
}

//-----------------------------------------------------------------------------
void PlayerControlBehavior::OnInput(toy::kit::Prefab& /*body*/, const toy::InputState& state)
{
    if (mBody->IsDefeated()) return; // 倒れている間は操作を受け付けない

    const bool release = state.IsButtonPressed(toy::GameButton::B) && !state.IsButtonDown(toy::GameButton::L2);
    if (mBody->IsHitStopping())
    {
        if (release) mBody->ReleaseTarget();
        return;
    }

    const int moveMotion = mBody->IsTargetLocked() ? mMotions.lockOnMove : mMotions.run;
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

//-----------------------------------------------------------------------------
void PlayerControlBehavior::HandleAttackHit([[maybe_unused]] const toy::kit::AttackHitEvent& hit)
{
    mBody->StartHitStop(0.08f);
    mApp->GetSoundMixer()->PlaySoundEffect2D("Studio/SE/Attack.wav");
#ifndef NDEBUG
    std::cout << "[OnitaijiPlayer] Hit: " << hit.damage
              << " damage, remaining HP: " << hit.remainingHp << '\n';
#endif
}

//-----------------------------------------------------------------------------
void PlayerControlBehavior::HandleAttackReceived([[maybe_unused]] const toy::kit::AttackReceivedEvent& hit)
{
#ifndef NDEBUG
    std::cout << "[OnitaijiPlayer] Received attack: " << hit.attackDamage << '\n';
#endif
}

//-----------------------------------------------------------------------------
void PlayerControlBehavior::SelectTarget(const toy::InputState& state)
{
    if (state.IsButtonPressed(toy::GameButton::L1)) mBody->SelectPrevTarget();
    if (state.IsButtonPressed(toy::GameButton::R1)) mBody->SelectNextTarget();
}

//-----------------------------------------------------------------------------
void PlayerControlBehavior::InputAttack(const toy::InputState& state)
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
        mSpell = Spell::None;
        mBody->PlayAttack(mMotions.attack, mMotions.idle, { 0.30f, 0.55f, 3.0f, 2.5f }, toy::AnimFlags::Trail);
    }
    else if (state.IsButtonPressed(toy::GameButton::Y))
    {
        if (!mBody->TryLockOnTarget()) return;
        if (!TryUseMagic(kFireMpCost, kFireCooldownSec)) return;

        // 飛び道具: 近接判定は出さず、hitStart の時点で OnAttackActive を受けて撃つ。
        const auto* target = mBody->GetLockedTarget();
        mCastTargetId = toy::kit::Prefab::TargetId(target);
        FaceTowardPointXZ(*mBody, target->GetCenterPosition());
        mSpell = Spell::Fire;
        mBody->PlayAttack(H_Stab, mMotions.idle, { 0.35f, 0.55f, 0.0f, 0.0f, 1.0f, false }, toy::AnimFlags::Trail);
        mApp->GetSoundMixer()->PlaySoundEffect2D("Studio/SE/FireCast.wav", 0.5f);
        return; // 下の剣の素振り音は鳴らさない
    }
    else
    {
        return;
    }

    mApp->GetSoundMixer()->PlaySoundEffect2D("Studio/SE/Shake.wav", 0.5f);
}

//-----------------------------------------------------------------------------
void PlayerControlBehavior::FallDown()
{
    // 発動前の魔法は取り消し、ロックを外して最後のポーズで倒れたままにする。
    mSpell = Spell::None;
    mFireRequested = false;
    mHealRequested = false;
    mBody->SetAttackColliderActive(false);
    mBody->ReleaseTarget();
    mBody->SetAnimPlayRate(1.0f);
    mBody->PlayAnimationOnce(mMotions.death, -1);
    mReviveRemaining = kReviveSec;
}

//-----------------------------------------------------------------------------
void PlayerControlBehavior::Revive()
{
    CastHealNow(mBody->GetMaxHp());
    mMp = kMaxMp;
    mMagicCooldown = 0.0f;
    mBody->PlayAnimation(mMotions.idle);
}

//-----------------------------------------------------------------------------
void PlayerControlBehavior::CastHealNow(int amount)
{
    mBody->Heal(amount);
    mHealEffect = std::make_unique<HealEffect>(mApp, mBody->GetPosition());
}

//-----------------------------------------------------------------------------
// 待ち時間は全魔法で共通。長さは直前に使った魔法で決まる。
bool PlayerControlBehavior::TryUseMagic(float mpCost, float cooldownSec)
{
    if (mMagicCooldown > 0.0f || mMp < mpCost) return false;
    mMp -= mpCost;
    mMagicCooldown         = cooldownSec;
    mMagicCooldownDuration = cooldownSec;
    return true;
}

//-----------------------------------------------------------------------------
void PlayerControlBehavior::CastHeal()
{
    if (!TryUseMagic(kHealMpCost, kHealCooldownSec)) return;

    // 近接判定は出さず、hitStart の時点で OnAttackActive を受けて回復する。
    mSpell = Spell::Heal;
    mBody->PlayAttack(H_Spin, mMotions.idle, { 0.35f, 0.55f, 0.0f, 0.0f, 1.0f, false });
    mApp->GetSoundMixer()->PlaySoundEffect2D("Studio/SE/Cast.wav", 0.5f);
}

//-----------------------------------------------------------------------------
void PlayerControlBehavior::ShootFireBall()
{
    const Vector3 position = mBody->GetPosition() + mBody->GetForward() * kFireForwardOffset
                           + Vector3(0.0f, kFireHeight, 0.0f);

    // 撃つ前にロックが外れた・切り替わった場合は正面へ直進する。
    const auto* target = mBody->GetLockedTarget();
    if (!mCastTargetId || toy::kit::Prefab::TargetId(target) != mCastTargetId) target = nullptr;
    Vector3 direction = target ? target->GetCenterPosition() - position : mBody->GetForward();
    if (direction.LengthSq() < Math::NearZeroEpsilon) direction = mBody->GetForward();
    direction.Normalize();

    mFireBalls.push_back(std::make_unique<FireBall>(mApp, position, direction, target, *mBody));
}

//-----------------------------------------------------------------------------
// UpdateMovementAnimation（旧 ApplyGroundMoveAndAnim 相当）
//  移動入力自体は Character 内の MoveComponent が自前で処理済み。
//  ここでは現在の移動/接地状態からアニメーションだけを選ぶ。
void PlayerControlBehavior::UpdateMovementAnimation(const toy::InputState& state, int moveMotion)
{
    mBody->SetAnimPlayRate(1.5f);

    if (!mBody->IsMovable())
    {
        // 攻撃中ロックからの復帰は Character 側が自動で行う
        return;
    }

    if (state.IsButtonPressed(toy::GameButton::A))
    {
        mBody->Jump();
        mBody->PlayAnimationOnce(mMotions.jump, mMotions.idle);
    }

    if (mBody->GetVerticalVelocity() != 0.0f)
    {
        mBody->PlayAnimation(mMotions.jump);
    }
    else if (!mBody->IsMoving())
    {
        mBody->PlayAnimation(mMotions.idle);
    }
    else
    {
        mBody->PlayAnimation(moveMotion);
    }
}

//-----------------------------------------------------------------------------
std::unique_ptr<toy::kit::Agent<toy::kit::Character>> MakeOnitaijiPlayer(toy::Application* app)
{
    const auto loaded = toy::kit::character::LoadCharacter(*app, "Studio/Characters/Toby.json");
    if (!loaded) return nullptr;
    const auto& c = *loaded;

    /* 手動設定の場合は、上の3行を次のコードに置き換える。
    toy::kit::character::CharacterData c;
    c.id = "Toby";
    c.name = "Toby";
    c.role = toy::kit::character::CharacterRole::Player;
    c.model = "Studio/Models/Hero/hero_f.gltf";
    c.scale = 0.1f;
    c.appearance.font = "Font/rounded-mplus-1c-bold.ttf";
    c.appearance.nameHeight = 3.5f;
    c.appearance.showHpOnNameBoard = false;
    c.appearance.toon = true;
    c.appearance.contour = 1.01f;
    c.body.scale = {0.5f, 1.0f, 0.4f};
    c.sight = 40.0f;
    c.nearDistance = 20.0f;
    c.hp = 100;
    c.attack.offset = {0.0f, 0.0f, 10.8f};
    c.attack.scale = {0.6f, 1.0f, 0.9f};
    c.motions.idle = 17;
    c.motions.wander = 18;
    c.motions.returnHome = 18;
    c.motions.alert = 17;
    c.motions.flee = 11;
    c.motions.observe = 17;
    c.motions.chase = 11;
    c.motions.attack = 13;
    c.motions.retreat = 11;
    c.motions.combatObserve = 17;
    c.motions.strafe = 19;
    c.player.motions.idle = 17;
    c.player.motions.run = 11;
    c.player.motions.jump = 4;
    c.player.motions.lockOnMove = 19;
    c.player.motions.attack = 13;
    c.player.motions.hitReact = 2;
    */

    if (!c.hasCombat)
    {
        std::cerr << "Studio/Characters/Toby.json に combat が必要です。\n";
        return nullptr;
    }
    auto player = CreatePlayer(c, app, Vector3(0, 30, 0),
        [app](const toy::kit::character::PlayerControlDesc& control, toy::kit::CharacterDesc&)
        {
            return std::make_unique<PlayerControlBehavior>(app, control.motions);
        });
    player->GetBody().SetRotation(Quaternion(Vector3::UnitY, Math::ToRadians(180.0f)));
    return player;
}

} // namespace onitaiji
