#pragma once

#include "ToyKit.h"
#include "KitCharacter/CharacterFactory.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace onitaiji {

class FireBall;
class HealEffect;
class PlayerHud;

using OnitaijiPlayer = toy::kit::character::Player;

//=============================================================================
// PlayerControlBehavior
//  プレイヤーの入力（IBehavior::OnInput）を受けて、どのアニメーションを
//  再生するか（ゲーム固有の意味づけ）だけを担当する。
//  移動/ロックオンの選択・解除ロジックそのものは Humanoid が持つ
//  （Humanoid::OnUpdate 経由で自動的に処理される）。
//  OnUpdate では魔法（飛び道具の FireBall と回復）の発動と回収、
//  および HP が0になった後の起き上がり、MP の管理と HUD の更新を扱う。
//
//  カメラの切り替えは CreatePlayer が登録する。
//
//  Humanoid 固有のメソッド（SelectNextTarget 等）を使うため、Prefab& を
//  Humanoid& へ static_cast する。ChaseBehavior のような「どの Prefab でも
//  動く」汎用性は無いが、そもそも OnitaijiPlayer 用の振る舞いは Humanoid 専用でよい。
//=============================================================================
class PlayerControlBehavior : public toy::kit::IBehavior
{
public:
    PlayerControlBehavior(toy::Application* app, const toy::kit::character::PlayerMotions& motions);
    ~PlayerControlBehavior() override;

    void OnStart(toy::kit::Prefab& body) override;
    void OnUpdate(toy::kit::Prefab& body, float deltaTime) override;
    void OnInput(toy::kit::Prefab& body, const toy::InputState& state) override;

private:
    // Toby 固有の魔法。通常攻撃とクリップを共有しても魔法を誤発動させない。
    enum class Spell { None, Heal, Fire };

    static constexpr int H_Spin = 14;
    static constexpr int H_Stab = 15;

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

    void HandleAttackHit(const toy::kit::AttackHitEvent& hit);
    static void HandleAttackReceived(const toy::kit::AttackReceivedEvent& hit);

    void SelectTarget(const toy::InputState& state);
    void InputAttack(const toy::InputState& state);
    void FallDown();
    void Revive();
    void CastHealNow(int amount);
    // 待ち時間は全魔法で共通。長さは直前に使った魔法で決まる。
    bool TryUseMagic(float mpCost, float cooldownSec);
    void CastHeal();
    void ShootFireBall();
    // 現在の移動/接地状態からアニメーションだけを選ぶ。
    void UpdateMovementAnimation(const toy::InputState& state, int moveMotion);

    toy::kit::Humanoid* mBody = nullptr;
    toy::Application*   mApp  = nullptr;

    toy::kit::character::PlayerMotions mMotions;

    Spell mSpell = Spell::None;

    std::vector<std::unique_ptr<FireBall>> mFireBalls;
    uint64_t mCastTargetId  = 0;
    bool     mFireRequested = false;

    std::unique_ptr<HealEffect> mHealEffect;
    bool                        mHealRequested = false;

    float mReviveRemaining = 0.0f; // 0より大きい間は倒れている

    float mMp = kMaxMp;
    float mMagicCooldown         = 0.0f;
    float mMagicCooldownDuration = kFireCooldownSec;
    std::unique_ptr<PlayerHud> mHud;
};

std::unique_ptr<OnitaijiPlayer> MakeOnitaijiPlayer(toy::Application* app);

} // namespace onitaiji
