#include "Asset/StudioPaths.h"
#include "KitCharacter/CharacterCatalog.h"
#include <iostream>

namespace toy::kit::character {

namespace fs = std::filesystem;

CharacterData ReadCharacterAsset(const fs::path& root, const fs::path& relativePath)
{
    if (relativePath.has_root_path() || relativePath.extension() != ".json" ||
        *relativePath.lexically_normal().begin() == "..")
        throw std::runtime_error("Expected a JSON path relative to Assets");
    auto c = ReadCharacter(root / relativePath);
    if (relativePath.stem() != c.id || !fs::is_regular_file(root / c.model))
        throw std::runtime_error("Invalid character ID or model");
    return c;
}

CharacterCatalog ScanCharacters(const std::filesystem::path& assets)
{
    CharacterCatalog result;
    const StudioPaths paths(assets);
    for (const auto& file : paths.Files(StudioPaths::Characters, {".json"}))
    {
        try
        {
            const fs::path path(std::u8string(file.begin(), file.end()));
            const auto c = ReadCharacterAsset(assets, path);
            if (!result.emplace(c.id, CharacterEntry{c.name, c.role, path}).second)
                std::cerr << file << " : duplicate character ID " << c.id << '\n';
        }
        catch (const std::exception& e)
        {
            std::cerr << file << " : " << e.what() << '\n';
        }
    }
    return result;
}

} // namespace toy::kit::character
