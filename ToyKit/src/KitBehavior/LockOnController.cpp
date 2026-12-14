#include "KitBehavior/LockOnController.h"
#include "KitPrefab/HumanoidDesc.h"
#include "KitPrefab/Prefab.h"
#include "Engine/Core/Application.h"
#include "Physics/ColliderComponent.h"
#include "Physics/PhysWorld.h"

#include <algorithm>
#include <utility>

namespace toy::kit {

using Marker = Prefab::TargetMarker;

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

LockOnController::~LockOnController()
{
    Reset();
}

void LockOnController::Reset()
{
    for (const auto& candidate : mCandidates)
        if (auto* target = candidate.target.Resolve())
            target->SetTargetMarker(mObserver, Marker::None);
    mCandidates.clear();
    mPrevious.clear();
    mTarget = {};
    mMode = Mode::Free;
    mLostTime = 0;
}

bool LockOnController::Contains(const Prefab* target) const
{
    return std::any_of(mCandidates.begin(), mCandidates.end(),
        [target](const Candidate& c) { return c.target.Resolve() == target; });
}

void LockOnController::Refresh(bool limitRange)
{
    if (!mObserver.IsActive() || mObserver.IsDefeated())
    {
        Reset();
        return;
    }
    mPrevious.swap(mCandidates);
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
    for (const auto& old : mPrevious)
    {
        auto* target = old.target.Resolve();
        if (target && !Contains(target)) target->SetTargetMarker(mObserver, Marker::None);
    }
    mPrevious.clear();
    const auto* locked = mTarget.Resolve();
    for (const auto& candidate : mCandidates)
        if (auto* target = candidate.target.Resolve())
            target->SetTargetMarker(mObserver, target == locked ? Marker::Locked : Marker::Candidate);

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
    auto* next = target.Resolve();
    if (!Body(next)) return;
    if (next != mTarget.Resolve()) Release();
    mTarget = target;
    mMode = Mode::Locked;
    mLostTime = 0;
    next->SetTargetMarker(mObserver, Marker::Locked);
}

void LockOnController::Release()
{
    auto* target = mTarget.Resolve();
    if (target && target->mMarkerOwner.Resolve() == &mObserver)
        target->SetTargetMarker(mObserver, Body(target) && Contains(target) ? Marker::Candidate : Marker::None);
    mTarget = {};
    mMode = Mode::Free;
    mLostTime = 0;
}

void LockOnController::ValidateTarget()
{
    if (!mObserver.IsActive() || mObserver.IsDefeated())
    {
        Reset();
        return;
    }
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
    if (Contains(target))
    {
        mLostTime = 0;
    }
    else if (movable && !attacking)
    {
        mLostTime += dt;
        if (mLostTime > mGrace) Release();
    }
}

} // namespace toy::kit
