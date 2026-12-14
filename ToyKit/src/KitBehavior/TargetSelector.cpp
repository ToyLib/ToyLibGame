#include "KitBehavior/TargetSelector.h"
#include "Engine/Core/Application.h"
#include "Physics/ColliderComponent.h"
#include "Physics/PhysWorld.h"

namespace toy::kit {

TargetHandle TargetSelector::Select(const Prefab& observer, TargetHandle current) const
{
    const auto* world = observer.GetApp()->GetPhysWorld();
    if (!world || !observer.IsActive()) return {};
    const auto* previous = current.Resolve();
    Prefab* nearest = nullptr;
    float bestDistance = maxDistance;
    for (const auto& hit : observer.GetSensorHits())
    {
        if (!hit.actor || !hit.collider || hit.dist > maxDistance) continue;
        // 前回の検知後に回収された相手を参照しない。
        const auto* targetCollider = hit.collider;
        if (!world->HasCollider(targetCollider) || targetCollider->GetOwner() != hit.actor) continue;
        if (!targetCollider->GetEnabled() || (targetCollider->GetFlags() & requiredFlags) != requiredFlags)
            continue;

        auto* candidate = Prefab::FromActor(hit.actor);
        if (!candidate || candidate == &observer || !candidate->IsActive() || candidate->IsDefeated())
            continue;
        if (candidate == previous) return current;
        if (!nearest || hit.dist < bestDistance)
        {
            nearest = candidate;
            bestDistance = hit.dist;
        }
    }
    return nearest ? nearest->GetTargetHandle() : TargetHandle{};
}

} // namespace toy::kit
