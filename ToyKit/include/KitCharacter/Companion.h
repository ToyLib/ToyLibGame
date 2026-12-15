#pragma once

#include "KitCharacter/CharacterFile.h"
#include "KitBehavior/Agent.h"
#include "KitPrefab/Character.h"

namespace toy::kit::character {

std::unique_ptr<Agent<Character>> CreateCompanion(const CharacterData& character, toy::Application* app,
                                           const Vector3& position, Prefab& leader);

} // namespace toy::kit::character
