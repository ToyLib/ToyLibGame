#pragma once

#include "KitCharacter/CharacterFile.h"
#include "KitCharacter/Skirmisher.h"

namespace toy::kit::character {

using Companion = Agent<Humanoid>;

std::unique_ptr<Companion> CreateCompanion(const Character& character, toy::Application* app,
                                           const Vector3& position, Prefab& leader);

} // namespace toy::kit::character
