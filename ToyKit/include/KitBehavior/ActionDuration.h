#pragma once

#include <algorithm>
#include <cstdlib>

namespace toy::kit {

inline float RandomDuration(float minimum, float maximum)
{
    const float upper = std::max(0.0f, maximum);
    const float lower = std::clamp(minimum, 0.0f, upper);
    const float fraction = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
    return lower + (upper - lower) * fraction;
}
} // namespace toy::kit

