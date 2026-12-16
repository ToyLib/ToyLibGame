#include "KitCore/StudioPaths.h"
#include "Utils/JsonHelper.h"
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace toy::kit {
namespace fs = std::filesystem;

StudioPaths::StudioPaths(const Path& assets)
    : mAssets(assets), mStudio{assets / Root, {}}
{
    std::error_code ec;
    mEnabled = !assets.empty() && fs::is_directory(mStudio.root, ec);
    if (!mEnabled) return;
    const auto file = mStudio.root / "Settings.json";
    if (!fs::exists(file, ec)) return;

    try
    {
        std::ifstream input(file);
        const auto settings = nlohmann::json::parse(input);
        if (!settings.is_object()) throw std::invalid_argument("Expected a JSON object");
        if (!settings.contains("directories")) return;
        const auto& dirs = settings.at("directories");
        if (!dirs.is_object()) throw std::invalid_argument("Expected a directories object");

        for (auto name : {Characters, Models, Terrain, Particles, Objects, Textures, BGM, SE, Scenes, HUDs, Scenarios})
        {
            std::string key(name);
            for (auto& c : key) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (!dirs.contains(key)) continue;
            const auto value = dirs.at(key).get<std::string>();
            const Path path(std::u8string(value.begin(), value.end()));
            if (!path.has_filename() || path.has_root_path() || value.find_first_of("\\:") != std::string::npos ||
                value.find('\0') != std::string::npos || std::find(path.begin(), path.end(), "..") != path.end() ||
                std::find(path.begin(), path.end(), ".") != path.end())
                throw std::invalid_argument("Invalid directory: " + key);
            auto target = mStudio.root;
            for (const auto& part : path)
            {
                target /= part;
                if (fs::is_symlink(target)) throw std::invalid_argument("Symlink in directory: " + key);
            }
            mStudio.directories.emplace(name, path);
        }
    }
    catch (const std::exception& e)
    {
        mStudio.directories.clear();
        std::cerr << file << ": " << e.what() << " (using default directories)\n";
    }
}
} // namespace toy::kit
