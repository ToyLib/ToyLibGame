#include "HealEffect.h"

#include <cmath>

namespace onitaiji {

namespace {

constexpr float kDurationSec = 2.0f;
constexpr float kStartHeight = 5.0f;
constexpr float kFallSpeed   = 2.5f;   // m/s。2秒で足元まで降りる
constexpr float kRadius      = 2.0f;
constexpr float kTurnDegSec  = 480.0f; // 1秒あたりの回転角

// 値は TestRPG の HealMagicParticle.json と同じ。
toy::ParticleDesc MakeHealParticleDesc()
{
    toy::ParticleDesc desc;
    desc.mode            = toy::ParticleMode::Smoke;
    desc.maxParticles    = 50;
    desc.componentLife   = 0.0f; // 寿命は ProjectileDesc::lifeTime で管理する
    desc.particleLife    = 0.8f;
    desc.size            = 1.5f;
    desc.spawnRatePerSec = 2.0f;
    desc.spawnRampSec    = 1.0f;
    desc.spread          = 2.4f;
    desc.gravity         = 0.0f;
    desc.lift            = 2.0f;
    desc.additiveBlend   = true;
    desc.warmStart       = true;
    return desc;
}

toy::kit::ProjectileDesc MakeHealDesc()
{
    toy::kit::ProjectileDesc desc;
    desc.particleTexture = "Studio/Textures/Magic/parts.jpg";
    desc.particle        = MakeHealParticleDesc();
    desc.lightColor      = Vector3(0.3f, 0.8f, 0.4f);
    desc.lifeTime        = kDurationSec;
    return desc;
}

} // namespace

//-----------------------------------------------------------------------------
HealEffect::HealEffect(toy::Application* app, const Vector3& center)
    : mBody(app, MakeHealDesc())
{
    Place(center);
    mBody.SetVisible(true);
}

//-----------------------------------------------------------------------------
void HealEffect::Update(const Vector3& center)
{
    Place(center);
}

//-----------------------------------------------------------------------------
void HealEffect::Place(const Vector3& center)
{
    const float elapsed = mBody.GetElapsed();
    const float angle   = Math::ToRadians(kTurnDegSec * elapsed);
    mBody.SetPosition(center + Vector3(std::sin(angle) * kRadius,
                                       kStartHeight - kFallSpeed * elapsed,
                                       std::cos(angle) * kRadius));
}

} // namespace onitaiji
