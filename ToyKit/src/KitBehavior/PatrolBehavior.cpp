#include "KitBehavior/PatrolBehavior.h"
#include "KitCore/SceneDesc.h"
#include "KitPrefab/Prefab.h"
#include <cmath>
#include <stdexcept>
#include <utility>

namespace toy::kit {

PatrolBehavior::PatrolBehavior(const SceneDesc& scene, const std::string& group, MoveTo moveTo,
                               int walkClip, int idleClip)
    : mMoveTo(std::move(moveTo)), mWalkClip(walkClip), mIdleClip(idleClip)
{
    for (const auto& marker : scene.markers)
        if (marker.group == group) mPoints.push_back({marker.position, marker.wait});
    if (group.empty() || mPoints.size() < 2 || !mMoveTo)
        throw std::invalid_argument("invalid patrol group or movement: " + group);
}

void PatrolBehavior::OnUpdate(Prefab& body, float dt)
{
    if (!std::isfinite(dt) || dt <= 0) return;
    if (Waiting())
    {
        const float spent = std::min(dt, mWait);
        mWait -= spent;
        dt -= spent;
        if (dt <= 0) return;
    }
    if (mMoveTo(body, Destination(), dt))
    {
        mWait = mPoints[mIndex].wait;
        mIndex = (mIndex + 1) % mPoints.size();
    }
    const int clip = Waiting() ? mIdleClip : mWalkClip;
    if (clip >= 0 && clip != mCurrentClip)
    {
        body.PlayAnimationBlend(clip, .15f);
        mCurrentClip = clip;
    }
}

} // namespace toy::kit
