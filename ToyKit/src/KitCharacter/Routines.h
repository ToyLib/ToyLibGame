#pragma once

#include "KitCharacter/CombatBehavior.h"
#include "KitCharacter/Skirmisher.h"

#include <functional>
#include <vector>

namespace toy::kit::character {

// 普段の行動の部品。発見の遷移を先に登録できるよう、状態の一覧と配線を分けて持つ。
struct RoutineBlock
{
    std::vector<SkirmisherState> states; // 発見で戦闘に入れる状態
    SkirmisherState home;                // 戦闘が終わったら戻る状態
    std::function<void(CombatBehavior&)> add;
};

// 設定に合わせて待機・徘徊・逃走のいずれかを返す。
RoutineBlock SelectRoutine(const SkirmisherBehaviorDesc& desc);

} // namespace toy::kit::character
