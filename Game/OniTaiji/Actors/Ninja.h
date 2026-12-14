#pragma once

#include "KitCharacter/Skirmisher.h"
#include <filesystem>

namespace onitaiji {

std::unique_ptr<toy::kit::character::Skirmisher> MakeNinja(
    toy::Application* app, const std::filesystem::path& path, const Vector3& pos, toy::kit::Prefab& leader);

} // namespace onitaiji
