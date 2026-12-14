#include "KitBehavior/TargetSelector.h"
#include "Engine/Core/Application.h"
#include "Physics/ColliderComponent.h"
#include "Physics/PhysWorld.h"
#include "KitPrefab/Humanoid.h"
#include <limits>

namespace toy::kit {

TargetHandle TargetSelector::Select(const Prefab& observer, TargetHandle current) const
{
    const auto* world = observer.GetApp()->GetPhysWorld();
    if (!world || !observer.IsActive()) return {};
    const auto* previous = current.Resolve();
    Prefab* best = nullptr;
    int bestHp = std::numeric_limits<int>::max();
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
        // HP 未設定の相手は最後に選ぶ。同じ HP なら近い方を優先する。
        int hp = std::numeric_limits<int>::max();
        if (policy == TargetPolicy::LowestHp)
        {
            const auto* body = dynamic_cast<const Humanoid*>(candidate);
            if (body && body->GetMaxHp() > 0) hp = body->GetHp();
        }
        if (!best || hp < bestHp || (hp == bestHp && hit.dist < bestDistance))
        {
            best = candidate;
            bestHp = hp;
            bestDistance = hit.dist;
        }
    }
    return best ? best->GetTargetHandle() : TargetHandle{};
}

} // namespace toy::kit
