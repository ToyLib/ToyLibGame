#pragma once

#include "CharacterFile.h"
#include <map>

namespace toy::kit::character {

// パス、ID、モデルの存在を検証する。ReadCharacter と同様に失敗時は例外を返す。
CharacterData ReadCharacterAsset(const std::filesystem::path& assets, const std::filesystem::path& relativePath);

struct CharacterEntry
{
    std::string name;
    CharacterRole role;
    std::filesystem::path path; // Assets 相対
};

// ID 順。メッシュやアニメーションの読み込みは生成時まで行わない。
using CharacterCatalog = std::map<std::string, CharacterEntry>;
CharacterCatalog ScanCharacters(const std::filesystem::path& assets);

} // namespace toy::kit::character
