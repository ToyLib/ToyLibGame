#pragma once

#include "Utils/MathUtil.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <vector>

namespace toygen {

// 0 at from, 1 at to, with zero slope at both ends. Clamps outside the range.
inline float SmoothStep(float from, float to, float x)
{
    if (!(to > from))
    {
        return x < from ? 0.0f : 1.0f;
    }
    const float t = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

inline float SmoothStep(float x) { return SmoothStep(0.0f, 1.0f, x); }

// A color ramp. Positions are usually 0..1; outside the first and last stop the end colors hold.
class Gradient
{
public:
    struct Stop
    {
        float position;
        Vector3 color;
    };

    Gradient() = default;
    Gradient(std::initializer_list<Stop> stops) : mStops(stops)
    {
        std::ranges::stable_sort(mStops, {}, &Stop::position);
    }

    // Black when there are no stops.
    Vector3 At(float position) const
    {
        if (mStops.empty() || std::isnan(position))
        {
            return Vector3::Zero;
        }
        if (position <= mStops.front().position)
        {
            return mStops.front().color;
        }
        for (std::size_t i = 1; i < mStops.size(); ++i)
        {
            if (position <= mStops[i].position)
            {
                const auto& a = mStops[i - 1];
                const auto& b = mStops[i];
                const float span = b.position - a.position;
                return span > 0.0f ? Vector3::Lerp(a.color, b.color, (position - a.position) / span)
                                   : b.color;
            }
        }
        return mStops.back().color;
    }

private:
    std::vector<Stop> mStops;
};

} // namespace toygen
