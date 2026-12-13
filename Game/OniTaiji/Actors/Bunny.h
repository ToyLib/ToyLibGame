#pragma once

#include "FieldEnemies.h"

namespace onitaiji {

// 行動を明示指定する従来の呼び出し用。標準の生成関数は FieldEnemies.h に定義する。
enum class BunnyBehaviorType
{
    Flee,  // Noriko と同じ FleeBehavior（見つかったら逃げる）
    Chase, // Wolf/Shiro と同じ ChaseBehavior（見つかったら追いかける）
};

std::unique_ptr<Skirmisher> MakeBunny(toy::Application* app, const Vector3& position, toy::kit::Prefab* target,
                                       BunnyBehaviorType behaviorType);

} // namespace onitaiji
