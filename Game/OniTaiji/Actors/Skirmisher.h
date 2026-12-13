#pragma once

#include "KitCharacter/Skirmisher.h"

namespace onitaiji {
// 移行前にStudioから出力した生成関数でも同じ型を参照できるようにする。
using toy::kit::character::Skirmisher;
using toy::kit::character::SkirmisherBehaviorDesc;
using toy::kit::character::CombatTrigger;
using toy::kit::character::MakeSkirmisher;
} // namespace onitaiji
