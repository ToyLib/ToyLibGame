#pragma once

#include "KitCharacter/NPC.h"

namespace onitaiji {

std::unique_ptr<toy::kit::character::NPC> MakeNoriko(
    toy::Application* app, const Vector3& pos, toy::kit::Prefab* target);

} // namespace onitaiji
