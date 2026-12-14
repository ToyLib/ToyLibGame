#pragma once

#include "KitPrefab/Prefab.h"
#include "Physics/ColliderFlags.h"

namespace toy::kit {

// センサーの検知範囲内で、指定フラグをすべて持つ本体を選ぶ。
struct TargetSelector
{
    uint32_t requiredFlags = toy::C_ENEMY_TEAM | toy::C_HURTBOX;
    float maxDistance = Math::Infinity;

    // 現在の相手が候補に残っていれば維持し、失ったときだけ最寄りに切り替える。
    TargetHandle Select(const Prefab& observer, TargetHandle current = {}) const;
};

} // namespace toy::kit
