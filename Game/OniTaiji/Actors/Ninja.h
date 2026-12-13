#pragma once

#include "FieldEnemies.h"

namespace onitaiji {

// 行動を明示指定する従来の呼び出し用。標準の生成関数は FieldEnemies.h に定義する。
enum class NinjaBehaviorType
{
    Flee,       // 徘徊・逃走・観察・帰還
    Chase,      // Wolf/Shiro と同じ ChaseBehavior（見つかったら追いかける。攻撃はしない）
    ChaseAttack // CombatBehavior（見つかったら追いかけ、近づいたら攻撃してくる）
};

std::unique_ptr<Skirmisher> MakeNinja(toy::Application* app, const Vector3& position, toy::kit::Prefab* target,
                                       NinjaBehaviorType behaviorType);

} // namespace onitaiji
