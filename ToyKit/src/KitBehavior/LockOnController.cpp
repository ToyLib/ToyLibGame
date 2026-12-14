#include "KitBehavior/LockOnController.h"
#include "KitPrefab/HumanoidDesc.h"
#include "KitPrefab/Prefab.h"
#include "Engine/Core/Application.h"
#include "Physics/ColliderComponent.h"
#include "Physics/PhysWorld.h"

#include <algorithm>
#include <utility>

namespace toy::kit {

LockOnController::LockOnController(Prefab& observer, const HumanoidDesc& desc, ProjectX project)
    : mObserver(observer), mProject(std::move(project)),
      mBreakSq(desc.lockBreakDist * desc.lockBreakDist), mGrace(desc.lockLostGraceSec),
      mNearest(desc.preferNearestLockOnTarget), mAutoRetarget(desc.autoRetargetOnDefeat)
{
}

toy::ColliderComponent* LockOnController::Body(Prefab* target)
{
    if (!target || !target->IsActive() || target->IsDefeated()) return nullptr;
    auto* col = target->mCollider;
    if (!target->GetApp()->GetPhysWorld()->HasCollider(col)) return nullptr;
    return col->GetOwner() == target->GetActor() && col->GetEnabled() ? col : nullptr;
}

const toy::ColliderComponent* LockOnController::LockedCollider() const
{
    return Body(mTarget.Resolve());
}

void LockOnController::Refresh(bool limitRange)
{
    mCandidates.clear();
    const auto* world = mObserver.GetApp()->GetPhysWorld();
    for (const auto& hit : mObserver.GetSensorHits())
    {
        if (!world->HasCollider(hit.collider) || hit.collider->GetOwner() != hit.actor) continue;
        auto* target = Prefab::FromActor(hit.actor);
        // 表示・追尾に使う本体だけを採用し、同じ個体の別部位を重複させない。
        if (Body(target) != hit.collider) continue;
        const float distSq = (target->GetPosition() - mObserver.GetPosition()).LengthSq();
        if (limitRange && distSq > mBreakSq) continue;
        if (auto x = mProject(*hit.collider))
            mCandidates.push_back({target->GetTargetHandle(), *x, distSq});
    }
    std::stable_sort(mCandidates.begin(), mCandidates.end(),
        [](const Candidate& a, const Candidate& b) { return a.screenX < b.screenX; });
}

void LockOnController::ChooseInitial()
{
    if (mCandidates.empty()) return;
    const auto& choice = mNearest
        ? *std::min_element(mCandidates.begin(), mCandidates.end(),
            [](const Candidate& a, const Candidate& b) { return a.distanceSq < b.distanceSq; })
        : mCandidates[mCandidates.size() / 2];
    Lock(choice.target);
}

bool LockOnController::TryLock(bool attacking)
{
    if (mMode == Mode::Locked) return LockedCollider() != nullptr;
    if (attacking || mMode == Mode::Retargeting) return false;
    Refresh(true);
    ChooseInitial();
    return mMode == Mode::Locked;
}

void LockOnController::Select(Direction direction, bool attacking)
{
    if (attacking || mMode == Mode::Retargeting || (mMode == Mode::Locked && !LockedCollider())) return;
    Refresh(false);
    const auto* current = mTarget.Resolve();
    auto it = std::find_if(mCandidates.begin(), mCandidates.end(),
        [current](const Candidate& c) { return c.target.Resolve() == current; });
    if (it == mCandidates.end())
    {
        ChooseInitial();
        return;
    }
    if (direction == Direction::Left && it != mCandidates.begin()) --it;
    if (direction == Direction::Right && it + 1 != mCandidates.end()) ++it;
    Lock(it->target);
}

void LockOnController::Lock(TargetHandle target)
{
    Release();
    if (auto* col = Body(target.Resolve()))
    {
        mTarget = target;
        mMode = Mode::Locked;
        col->SetTargetState(toy::TargetState::Locked);
    }
}

void LockOnController::Release()
{
    if (auto* target = mTarget.Resolve())
    {
        auto* col = target->mCollider;
        if (target->GetApp()->GetPhysWorld()->HasCollider(col) && col->GetOwner() == target->GetActor())
            col->SetTargetState(Body(target) && mObserver.CanSee(*target)
                ? toy::TargetState::Candidate : toy::TargetState::None);
    }
    mTarget = {};
    mMode = Mode::Free;
    mLostTime = 0;
}

void LockOnController::ValidateTarget()
{
    if (mMode != Mode::Locked || LockedCollider()) return;
    const auto* target = mTarget.Resolve();
    const bool retry = mAutoRetarget && target && target->IsDefeated();
    Release();
    if (retry) mMode = Mode::Retargeting;
}

void LockOnController::Update(float dt, bool attacking, bool movable)
{
    ValidateTarget();
    if (mMode == Mode::Retargeting)
    {
        if (attacking) return;
        Release();
        TryLock(false);
        return;
    }
    Refresh(false);
    auto* target = mTarget.Resolve();
    if (!target) return;
    if ((target->GetPosition() - mObserver.GetPosition()).LengthSq() > mBreakSq)
    {
        Release();
        return;
    }
    if (std::any_of(mCandidates.begin(), mCandidates.end(),
        [target](const Candidate& c) { return c.target.Resolve() == target; }))
    {
        mLostTime = 0;
        target->mCollider->SetTargetState(toy::TargetState::Locked);
    }
    else if (movable && !attacking)
    {
        mLostTime += dt;
        if (mLostTime > mGrace) Release();
    }
}

} // namespace toy::kit
