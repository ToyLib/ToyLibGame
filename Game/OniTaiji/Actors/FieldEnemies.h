#pragma once

#include "KitCharacter/Skirmisher.h"

namespace onitaiji {

std::unique_ptr<toy::kit::Agent<toy::kit::Humanoid>> MakeCactoro(
    toy::Application* app, const Vector3& pos, toy::kit::Prefab* target);
std::unique_ptr<toy::kit::Agent<toy::kit::Humanoid>> MakeBunny(
    toy::Application* app, const Vector3& pos, toy::kit::Prefab* target);

} // namespace onitaiji
