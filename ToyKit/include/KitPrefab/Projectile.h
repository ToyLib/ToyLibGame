#pragma once

#include "KitPrefab/Prefab.h"
#include "KitPrefab/ProjectileDesc.h"
#include "ToyLib.h"

namespace toy::kit {

//=============================================================================
// Projectile
//  弾・魔法・飛翔物・一時エフェクトに使う基本 Prefab（設計方針 4）。
//  パーティクル+ポイントライトの表示/非表示、寿命、任意の当たり判定を持つ。
//  飛び方（直進・追尾・螺旋等）や、寿命切れの回収は Game Logic / Scene 側が
//  Interface（SetPosition 等）と IsExpired() 越しに行う（設計方針 8）。
//=============================================================================
class Projectile : public Prefab
{
public:
    Projectile(toy::Application* app, const ProjectileDesc& desc);
    ~Projectile() override = default;

    void SetShooter(const Prefab& shooter) { mShooter = shooter.GetTargetHandle(); }
    TargetHandle GetDamageSource() const override { return mShooter; }

    //-------------------------------------------------------------------
    // Interface（設計方針 6）
    //-------------------------------------------------------------------
    // true: パーティクル再生 + ライト点灯 / false: 停止 + 消灯
    void SetVisible(bool visible) override;

    // 当たり判定を持たない（colliderHalfSize が 0）場合は何もしない
    void SetCollisionEnabled(bool enabled) override;

    // 相手チームのキャラ（撃破済みは除く）か、壁に当たったか。
    // 当たった時点で当たり判定は無効になる。回収は Game Logic が行う。
    bool HasHit()          const { return mHit; }
    bool HasHitCharacter() const { return mHitCharacter; }

    // クリップアニメーションを持たないため何もしない
    void PlayAnimation(int /*clipIndex*/, toy::AnimFlags /*flags*/ = toy::AnimFlags::None) override {}
    void PlayAnimationBlend(int /*clipIndex*/, float /*blendDuration*/,
                            toy::AnimFlags /*flags*/ = toy::AnimFlags::None) override {}

    //-------------------------------------------------------------------
    // 寿命
    //-------------------------------------------------------------------
    float GetElapsed() const { return mElapsed; }
    bool  IsExpired()  const { return mElapsed >= mLifeTime; }

protected:
    void OnUpdate(float deltaTime) override;

private:
    TargetHandle mShooter;
    void HandleCollision(const CollisionEvent& event);

    toy::ParticleComponent*   mParticle = nullptr;
    toy::PointLightComponent* mLight    = nullptr;
    toy::ColliderComponent*   mHitbox   = nullptr;

    // 生成直後はワールド変換が未確定のため、最初の更新で当たり判定を有効にする
    bool mCollisionRequested = true;
    bool mHit                = false;
    bool mHitCharacter       = false;

    Vector3 mLightColor = Vector3::One;
    float   mLifeTime   = 1.0f;
    float   mElapsed    = 0.0f;
};

} // namespace toy::kit
