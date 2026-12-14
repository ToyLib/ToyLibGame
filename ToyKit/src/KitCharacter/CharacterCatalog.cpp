#include "KitCharacter/CharacterCatalog.h"
#include <iostream>

namespace toy::kit::character {

namespace fs = std::filesystem;

Character ReadCharacterAsset(const fs::path& root, const fs::path& relativePath)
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
    const auto dir = assets / "Characters";
    std::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
    {
        const auto& file = it->path();
        if (file.extension() != ".json") continue;
        try
        {
            if (!it->is_regular_file()) continue;
            // 直下のファイル名と ID の一致を検証するので、同じ ID は重複しない。
            const auto path = fs::path("Characters") / file.filename();
            const auto c = ReadCharacterAsset(assets, path);
            result.emplace(c.id, CharacterEntry{c.name, c.role, path});
        }
        catch (const std::exception& e)
        {
            std::cerr << file << " : " << e.what() << '\n';
        }
    }
    if (ec) std::cerr << dir << " : " << ec.message() << '\n';
    return result;
}

} // namespace toy::kit::character
