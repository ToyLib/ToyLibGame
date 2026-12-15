#pragma once

#include "KitCharacter/CharacterFile.h"
#include "Studio/Project.h"

#include <vector>

namespace character_designer {
using toy::kit::character::CharacterData;
using toy::kit::character::Collider;
using toy::kit::character::ValidId;

// 関数内で CharacterData を組み立てる C++ コード。保存対象の項目を出力する。
std::string CharacterCpp(const CharacterData& character, bool includeDefaults = false);

using studio::Project;
using studio::Utf8;
using studio::FindGames;

struct CharacterEntry
{
    std::filesystem::path file;
    std::string label;
};

std::vector<CharacterEntry> ListCharacters(const std::filesystem::path& directory);
std::string ModelPath(const std::filesystem::path& assets, const std::filesystem::path& file);

// 大文字小文字を区別せず、"Armature|" のような接頭辞は省いて指定できる。無ければ -1。
int FindClip(const std::vector<std::string>& clips, const std::string& name);
}
