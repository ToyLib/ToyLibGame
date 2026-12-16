#pragma once

#include <algorithm>
#include <cmath>

namespace toy::kit {

// 秒単位。未使用時と待ち時間ゼロでは即座に使用可能。
class Cooldown
{
public:
    void Start(float seconds)
    {
        mDuration = mRemaining = std::isfinite(seconds) && seconds > 0.f ? seconds : 0.f;
    }
    void Update(float dt)
    {
        if (dt > 0.f) mRemaining = std::max(0.f, mRemaining - dt);
    }
    bool IsReady() const { return mRemaining == 0.f; }
    float Progress() const { return IsReady() ? 1.f : 1.f - mRemaining / mDuration; }

private:
    float mDuration = 0.f;
    float mRemaining = 0.f;
};

} // namespace toy::kit
