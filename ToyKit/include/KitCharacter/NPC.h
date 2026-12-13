#pragma once

#include "KitBehavior/Agent.h"
#include "KitPrefab/Creature.h"
#include <memory>
#include <functional>

namespace toy::kit::character {

// 非戦闘 NPC の共通型。行動は生成関数で組み合わせ、シーンは種類を区別せず更新する。
using NPC = toy::kit::Agent<toy::kit::Creature>;
using NPCFactory = std::function<std::unique_ptr<NPC>(toy::Application*, const Vector3&, toy::kit::Prefab*)>;

} // namespace toy::kit::character
