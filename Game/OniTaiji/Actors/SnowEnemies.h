#pragma once

#include "KitCharacter/Skirmisher.h"

namespace onitaiji {

std::unique_ptr<toy::kit::character::Skirmisher> MakeDino(
    toy::Application* app, const Vector3& pos, toy::kit::Prefab* target);
std::unique_ptr<toy::kit::character::Skirmisher> MakeOrc(
    toy::Application* app, const Vector3& pos, toy::kit::Prefab* target);

} // namespace onitaiji
