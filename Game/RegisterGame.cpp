#include "Engine/Launcher/Launcher.h"
#include "KitStudio/StudioPaths.h"
#include "GameFactories.h" // ビルド時に Game/*/Entry.h と tools/Studio/*/Entry.h から生成する一覧

namespace {
const char* StudioBadge(std::string_view id)
{
    std::error_code ec;
    const auto root = std::filesystem::path("Game") / id / toy::kit::StudioPaths::Root;
    return std::filesystem::is_directory(root, ec) ? "Studio" : nullptr;
}
}

TOYLIB_REGISTER_LAUNCHER(games, "ToyLib Game Launcher", StudioBadge)
