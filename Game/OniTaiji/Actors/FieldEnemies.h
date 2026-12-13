#pragma once

#include "Skirmisher.h"

namespace onitaiji {

std::unique_ptr<Skirmisher> MakeNinja(toy::Application* app, const Vector3& pos, toy::kit::Prefab* target);
std::unique_ptr<Skirmisher> MakeBunny(toy::Application* app, const Vector3& pos, toy::kit::Prefab* target);

} // namespace onitaiji
