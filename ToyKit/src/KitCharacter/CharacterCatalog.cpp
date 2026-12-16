#include "KitStudio/StudioPaths.h"
#include "KitCharacter/CharacterCatalog.h"
#include <iostream>

namespace toy::kit::character {

namespace fs = std::filesystem;

CharacterData ReadCharacterAsset(const fs::path& root, const fs::path& relativePath)
{
    if (relativePath.has_root_path() || relativePath.extension() != ".json" ||
        *relativePath.lexically_normal().begin() == "..")
    {
        throw std::runtime_error("Expected a relative character JSON path");
    }
    const StudioPaths paths(root);
    auto c = ReadCharacter(paths.Resolve(relativePath));
    if (relativePath.stem() != c.id || !fs::is_regular_file(paths.Resolve(c.model)))
    {
        throw std::runtime_error("Invalid character ID or model");
    }
    return c;
}

CharacterCatalog ScanCharacters(const std::filesystem::path& assets)
{
    CharacterCatalog result;
    const StudioPaths paths(assets);
    // 不正な定義はファイル単位で報告して走査を続ける。ID が重複した場合は先に登録した定義を残す。
    for (const auto& file : paths.Files(StudioPaths::Characters, {".json"}))
    {
        try
        {
            const fs::path path(std::u8string(file.begin(), file.end()));
            const auto c = ReadCharacterAsset(assets, path);
            if (!result.emplace(c.id, CharacterEntry{c.name, c.role, path, c.hasCombat}).second)
            {
                std::cerr << file << " : duplicate character ID " << c.id << '\n';
            }
        }
        catch (const std::exception& e)
        {
            std::cerr << file << " : " << e.what() << '\n';
        }
    }
    return result;
}

} // namespace toy::kit::character
