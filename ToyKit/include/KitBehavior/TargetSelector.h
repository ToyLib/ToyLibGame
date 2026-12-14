#pragma once

#include "KitPrefab/Prefab.h"
#include "Physics/ColliderFlags.h"

namespace toy::kit {

enum class TargetPolicy { Nearest, LowestHp };
inline constexpr const char* TargetPolicyNames[] = {"Nearest", "LowestHp"};

// センサーの検知範囲内で、指定フラグをすべて持つ本体を選ぶ。
struct TargetSelector
{
    uint32_t requiredFlags = toy::C_ENEMY_TEAM | toy::C_HURTBOX;
    float maxDistance = Math::Infinity;
    TargetPolicy policy = TargetPolicy::Nearest;

    // 現在の相手が候補に残っていれば維持し、失ったときだけ方針に従って選び直す。
    TargetHandle Select(const Prefab& observer, TargetHandle current = {}) const;
};

} // namespace toy::kit
