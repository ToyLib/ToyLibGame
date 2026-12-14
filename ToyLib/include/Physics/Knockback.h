#pragma once

namespace toy {

// 攻撃判定が相手に与える水平移動。時間は秒。
struct Knockback
{
    bool enabled = true;
    float distance = 1.2f;
    float duration = 0.15f;
};

} // namespace toy
