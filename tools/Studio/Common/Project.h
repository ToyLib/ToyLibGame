#pragma once

#include "KitStudio/StudioPaths.h"

namespace studio {
namespace fs = std::filesystem;

struct Project
{
    fs::path game;
    toy::kit::StudioPaths paths{game};
    void Mount(toy::AssetManager& assets) const { toy::kit::StudioPaths::MountProject(assets, game); }
    const toy::kit::StudioPaths& Paths() const { return paths; }
    fs::path Scenarios() const { return paths.Directory(toy::kit::StudioPaths::Scenarios); }
    fs::path Characters() const { return Paths().Directory(toy::kit::StudioPaths::Characters); }
};

inline std::string Utf8(const fs::path& path)
{
    const auto text = path.generic_u8string();
    return {reinterpret_cast<const char*>(text.data()), text.size()};
}

inline std::vector<fs::path> FindGames()
{
    std::vector<fs::path> games;
    std::error_code ec;
    for (fs::directory_iterator it("Game", ec), end; !ec && it != end; it.increment(ec))
    {
        if (Project{it->path()}.Paths().Enabled())
            games.push_back(fs::absolute(it->path()));
    }
    std::sort(games.begin(), games.end());
    return games;
}

} // namespace studio
