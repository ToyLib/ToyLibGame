#include "FireBall.h"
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

// TestRPG の MagicParticle.json が基準。ただし飛びながら出すので、出始めから粒が
// 揃うように spawnRampSec を 0 にし、粒数と発生率を増やしている。
toy::ParticleDesc MakeFireBallParticleDesc()
{
    toy::ParticleDesc desc;
    desc.mode            = toy::ParticleMode::Spark;
    desc.maxParticles    = 200;
    desc.componentLife   = 0.0f; // 寿命は ProjectileDesc::lifeTime で管理する
    desc.particleLife    = 0.8f;
    desc.size            = 2.5f;
    desc.spawnRatePerSec = 4.0f;
    desc.spawnRampSec    = 0.0f;
    desc.spread          = 1.4f;
    desc.gravity         = 0.0f;
    desc.lift            = 2.0f;
    desc.additiveBlend   = true;
    desc.warmStart       = true;
    desc.emitterOffset   = Vector3::Zero;
    return desc;
}

toy::kit::ProjectileDesc MakeFireBallDesc(toy::Knockback knockback)
{
    toy::kit::ProjectileDesc desc;
    desc.particleTexture    = "Studio/Textures/Magic/fire.png";
    desc.particle           = MakeFireBallParticleDesc();
    desc.lightColor         = Vector3(1.0f, 0.8f, 0.1f);
    desc.lifeTime           = kChargeSec + kFlightSec;

    desc.colliderHalfSize = 0.5f;
    desc.colliderFlags    = toy::C_PLAYER_TEAM | toy::C_HITBOX;
    desc.knockback = knockback;
    desc.damage           = 6; // 近接攻撃は10
    return desc;
}

// 一度だけ全方向に弾ける爆発。componentLife と particleLife を揃え、
// 粒が再発生する前にパーティクル全体を止める。
toy::kit::ProjectileDesc MakeExplosionDesc()
{
    toy::ParticleDesc particle;
    particle.mode            = toy::ParticleMode::Spark;
    particle.maxParticles    = 80;
    particle.componentLife   = kExplodeSec;
    particle.particleLife    = kExplodeSec;
    particle.size            = 1.8f;
    particle.spawnRatePerSec = 1000.0f; // 最初の1フレームでほぼ全部を出す
    particle.spawnRampSec    = 0.0f;
    particle.spread          = 6.0f;    // 広がる速さ。半径は約2m
    particle.additiveBlend   = true;

    toy::kit::ProjectileDesc desc;
    desc.particleTexture = "Studio/Textures/Magic/fire.png";
    desc.particle        = particle;
    desc.lightColor      = Vector3(1.0f, 0.5f, 0.1f);
    desc.lifeTime        = kExplodeSec;
    return desc;
}

} // namespace

//-----------------------------------------------------------------------------
FireBall::FireBall(toy::Application* app, const Vector3& position, const Vector3& direction,
                   const toy::ColliderComponent* homingTarget, const toy::kit::Humanoid& shooter)
    : mApp(app)
    , mBody(app, MakeFireBallDesc(shooter.GetAttackKnockback()))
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
    mExplosion = std::make_unique<toy::kit::Projectile>(mApp, MakeExplosionDesc());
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
