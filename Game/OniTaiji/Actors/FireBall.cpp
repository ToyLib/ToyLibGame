#include "FireBall.h"
#include "KitParticle/ParticleDefinition.h"
#include "Physics/ColliderComponent.h"

#include <algorithm>

namespace onitaiji {

namespace {

constexpr float kSpeed      = 25.0f; // m/s
constexpr float kHomingRate = 3.0f;  // 大きいほど強く曲がる
constexpr float kChargeSec  = 0.3f;  // 発射前のタメ
constexpr float kFlightSec  = 1.5f;  // 飛ぶ時間。射程は約37m（ロック解除距離35m）
constexpr float kBurnSec    = 0.6f;  // 命中後に燃え続ける時間
constexpr float kExplodeSec = 0.35f; // 爆発の長さ（kBurnSec より短くする）

toy::kit::ProjectileDesc MakeFireBallDesc(toy::Application* app, toy::Knockback knockback)
{
    toy::kit::ProjectileDesc desc;
    const auto p = toy::kit::LoadParticle(*app, "FireBall");
    desc.particleTexture = p.texture;
    if (!p.id.empty()) desc.particle = p.desc;
    desc.lightColor         = Vector3(1.0f, 0.8f, 0.1f);
    desc.lifeTime           = kChargeSec + kFlightSec;

    desc.colliderHalfSize = 0.5f;
    desc.colliderFlags    = toy::C_PLAYER_TEAM | toy::C_HITBOX;
    desc.knockback = knockback;
    desc.damage           = 6; // 近接攻撃は10
    return desc;
}

toy::kit::ProjectileDesc MakeExplosionDesc(toy::Application* app)
{
    toy::kit::ProjectileDesc desc;
    const auto p = toy::kit::LoadParticle(*app, "Explosion");
    desc.particleTexture = p.texture;
    if (!p.id.empty()) desc.particle = p.desc;
    desc.lightColor      = Vector3(1.0f, 0.5f, 0.1f);
    desc.lifeTime = p.desc.componentLife > 0 ? p.desc.componentLife : kExplodeSec;
    return desc;
}

} // namespace

//-----------------------------------------------------------------------------
FireBall::FireBall(toy::Application* app, const Vector3& position, const Vector3& direction,
                   const toy::ColliderComponent* homingTarget, const toy::kit::Character& shooter)
    : mApp(app)
    , mBody(app, MakeFireBallDesc(app, shooter.GetAttackKnockback()))
    , mDirection(direction)
    , mHomingTargetId(toy::kit::Prefab::TargetId(homingTarget))
    , mChargeRemaining(kChargeSec)
{
    mBody.SetShooter(shooter);
    mBody.SetPosition(position);
    mBody.SetVisible(true);
    mBody.SetCollisionEnabled(false); // タメの間は当たらない
}

//-----------------------------------------------------------------------------
bool FireBall::Update(float deltaTime, const toy::ColliderComponent* lockedTarget)
{
    if (mBurning)
    {
        mBurnRemaining -= deltaTime;
        if (mExplosion && mExplosion->IsExpired()) mExplosion.reset();
        return false;
    }
    if (mBody.HasHit())
    {
        mBurning = true;
        mBurnRemaining = kBurnSec;
        Explode();
        return mBody.HasHitCharacter();
    }

    if (mHomingTargetId && toy::kit::Prefab::TargetId(lockedTarget) == mHomingTargetId)
    {
        Vector3 desired = lockedTarget->GetCenterPosition() - mBody.GetPosition();
        if (desired.LengthSq() > Math::NearZeroEpsilon)
        {
            desired.Normalize();
            // タメの間は相手をまっすぐ狙い直し、飛び始めたらゆるく追う。
            const float t = mChargeRemaining > 0.0f ? 1.0f : std::min(1.0f, kHomingRate * deltaTime);
            Vector3 direction = mDirection * (1.0f - t) + desired * t;
            if (direction.LengthSq() > Math::NearZeroEpsilon)
            {
                direction.Normalize();
                mDirection = direction;
            }
        }
    }

    if (mChargeRemaining > 0.0f)
    {
        mChargeRemaining -= deltaTime;
        if (mChargeRemaining <= 0.0f) mBody.SetCollisionEnabled(true);
        return false;
    }
    mBody.SetPosition(mBody.GetPosition() + mDirection * (kSpeed * deltaTime));
    return false;
}

//-----------------------------------------------------------------------------
void FireBall::Explode()
{
    mExplosion = std::make_unique<toy::kit::Projectile>(mApp, MakeExplosionDesc(mApp));
    mExplosion->SetPosition(mBody.GetPosition());
    mExplosion->SetVisible(true);
}

//-----------------------------------------------------------------------------
bool FireBall::IsFinished() const
{
    if (mBurning) return mBurnRemaining <= 0.0f;
    return !mBody.HasHit() && mBody.IsExpired();
}

} // namespace onitaiji
