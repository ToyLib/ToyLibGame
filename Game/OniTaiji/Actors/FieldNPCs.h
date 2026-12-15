#pragma once

#include "KitBehavior/IAgent.h"
#include <memory>

namespace onitaiji {

std::unique_ptr<toy::kit::IAgent> MakeNoriko(
    toy::Application* app, const Vector3& pos, toy::kit::Prefab* target);

} // namespace onitaiji
