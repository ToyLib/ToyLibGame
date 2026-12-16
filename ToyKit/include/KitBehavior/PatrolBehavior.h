#pragma once

#include "KitBehavior/IBehavior.h"
#include "Utils/MathUtil.h"
#include <functional>
#include <string>
#include <vector>

namespace toy::kit {

struct SceneDesc;

// 同じグループの地点を Layout 順に巡回する。移動側が到着を報告するまで目的地を保持する。
class PatrolBehavior final : public IBehavior
{
public:
    using MoveTo = std::function<bool(Prefab&, const Vector3&, float)>;
    PatrolBehavior(const SceneDesc& scene, const std::string& group, MoveTo moveTo,
                   int walkClip = -1, int idleClip = -1);
    void OnUpdate(Prefab& body, float dt) override;
    const Vector3& Destination() const { return mPoints[mIndex].position; }
    bool Waiting() const { return mWait > 0; }

private:
    struct Point { Vector3 position; float wait; };
    std::vector<Point> mPoints;
    MoveTo mMoveTo;
    size_t mIndex {};
    float mWait {};
    int mWalkClip, mIdleClip, mCurrentClip { -1 };
};

} // namespace toy::kit
