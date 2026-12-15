#pragma once

#include "KitCharacter/Skirmisher.h"

namespace onitaiji {

std::unique_ptr<toy::kit::Agent<toy::kit::Humanoid>> MakeDino(
    toy::Application* app, const Vector3& pos, toy::kit::Prefab* target);
std::unique_ptr<toy::kit::Agent<toy::kit::Humanoid>> MakeOrc(
    toy::Application* app, const Vector3& pos, toy::kit::Prefab* target);

} // namespace onitaiji
