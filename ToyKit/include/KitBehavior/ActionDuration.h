#pragma once

#include <algorithm>
#include <cstdlib>

namespace toy::kit {

// 行動時間（秒）を抽選する。上限は 0 秒以上とし、下限が上限を超えたら上限に揃える。
// 固定時間にしたいときは上下限に同じ秒数を渡す。上限が負なら常に 0 秒になる。
inline float RandomDuration(float minimum, float maximum)
{
    const float upper = std::max(0.0f, maximum);
    const float lower = std::clamp(minimum, 0.0f, upper);
    const float fraction = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
    return lower + (upper - lower) * fraction;
}
} // namespace toy::kit

