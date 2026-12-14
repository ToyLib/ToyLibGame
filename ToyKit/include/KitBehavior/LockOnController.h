#pragma once

#include "KitPrefab/TargetHandle.h"
#include <functional>
#include <optional>
#include <vector>

namespace toy { class ColliderComponent; }

namespace toy::kit {
struct HumanoidDesc;

// 観測者と同じ寿命で使う。候補の投影だけを描画側に委ねる。
class LockOnController
{
public:
    using ProjectX = std::function<std::optional<float>(const toy::ColliderComponent&)>;
    enum class Mode { Free, Locked, Retargeting };
    enum class Direction { Left, Right };

    LockOnController(Prefab& observer, const HumanoidDesc& desc, ProjectX project);
    Mode GetMode() const { return mMode; }
    const toy::ColliderComponent* LockedCollider() const;
    bool TryLock(bool attacking);
    void Select(Direction direction, bool attacking);
    void Release();
    void ValidateTarget(); // ヒットストップ中も実行する
    void Update(float dt, bool attacking, bool movable);

private:
    struct Candidate
    {
        TargetHandle target;
        float screenX;
        float distanceSq;
    };
    void Refresh(bool limitRange);
    void ChooseInitial();
    void Lock(TargetHandle target);
    static toy::ColliderComponent* Body(Prefab* target);

    Prefab& mObserver;
    ProjectX mProject;
    float mBreakSq;
    float mGrace;
    bool mNearest;
    bool mAutoRetarget;
    std::vector<Candidate> mCandidates;
    TargetHandle mTarget;
    Mode mMode = Mode::Free;
    float mLostTime = 0;
};

} // namespace toy::kit
