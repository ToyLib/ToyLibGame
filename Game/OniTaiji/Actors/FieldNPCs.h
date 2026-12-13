#pragma once

#include "NPC.h"

namespace onitaiji {

std::unique_ptr<NPC> MakeNoriko(toy::Application* app, const Vector3& pos, toy::kit::Prefab* target);

} // namespace onitaiji
