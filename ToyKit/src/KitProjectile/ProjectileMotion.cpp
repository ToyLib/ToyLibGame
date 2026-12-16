#include "KitProjectile/ProjectileMotion.h"
#include "KitPrefab/Prefab.h"
#include "Physics/ColliderComponent.h"
#include <algorithm>

namespace toy::kit {

ProjectileMotion::ProjectileMotion(Vector3 direction, ProjectileMotionDesc desc, const ColliderComponent* target)
    : mDirection(direction)
    , mSpeed(std::max(0.f, desc.speed))
    , mChargeRemaining(desc.chargeSec)
    , mHomingRate(desc.homingRate)
    , mTargetId(Prefab::TargetId(target))
{
    if (mDirection.LengthSq() > Math::NearZeroEpsilon) mDirection.Normalize();
    else mDirection = Vector3::Zero;
}

Vector3 ProjectileMotion::Advance(const Vector3& position, float dt, const ColliderComponent* lockedTarget)
{
    if (dt <= 0.f) return position;
    if (mHomingRate > 0.f && mTargetId && Prefab::TargetId(lockedTarget) == mTargetId)
    {
        Vector3 desired = lockedTarget->GetCenterPosition() - position;
        if (desired.LengthSq() > Math::NearZeroEpsilon)
        {
            desired.Normalize();
            const float t = IsCharging() ? 1.f : std::min(1.f, mHomingRate * dt);
            Vector3 direction = mDirection * (1.f - t) + desired * t;
            if (direction.LengthSq() > Math::NearZeroEpsilon)
            {
                direction.Normalize();
                mDirection = direction;
            }
        }
    }
    // 待ち時間が終わるフレームは発射位置で衝突判定を開始し、次の更新から移動する。
    if (IsCharging())
    {
        mChargeRemaining -= dt;
        return position;
    }
    return position + mDirection * (mSpeed * dt);
}

} // namespace toy::kit
