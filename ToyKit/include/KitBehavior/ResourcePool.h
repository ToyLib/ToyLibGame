#pragma once

#include <algorithm>
#include <cmath>

namespace toy::kit {

// MP やスタミナ。初期値は満タン。回復する条件や速度はゲーム側が指定する。
class ResourcePool
{
public:
    explicit ResourcePool(float maximum)
        : mMax(std::isfinite(maximum) && maximum > 0.f ? maximum : 0.f), mValue(mMax) {}

    float Value() const { return mValue; }
    float Max() const { return mMax; }
    bool TryConsume(float amount)
    {
        if (!(amount >= 0.f && amount <= mValue)) return false;
        mValue -= amount;
        return true;
    }
    void Restore(float amount)
    {
        if (amount > 0.f) mValue = std::min(mMax, mValue + amount);
    }

private:
    float mMax;
    float mValue;
};

} // namespace toy::kit
