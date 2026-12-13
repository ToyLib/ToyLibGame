#pragma once

#include "CharacterFile.h"
#include "NPC.h"
#include "Skirmisher.h"

namespace onitaiji {

std::unique_ptr<Skirmisher> CreateEnemy(const Character& c, toy::Application* app,
                                        const Vector3& pos, toy::kit::Prefab* target);
std::unique_ptr<NPC> CreateNPC(const Character& c, toy::Application* app,
                               const Vector3& pos, toy::kit::Prefab* target);

} // namespace onitaiji
