#pragma once

#include "KitCharacter/CharacterFile.h"
#include "Asset/StudioPaths.h"

#include <vector>

namespace character_designer {
using toy::kit::character::Character;
using toy::kit::character::Collider;
using toy::kit::character::ValidId;

// 関数内で Character を組み立てる C++ コード。保存対象の項目を出力する。
std::string CharacterCpp(const Character& character, bool includeDefaults = false);

struct Project
{
    std::filesystem::path game;
    std::filesystem::path Assets() const { return game / "Assets"; }
    toy::StudioPaths Paths() const { return toy::StudioPaths(Assets()); }
    std::filesystem::path Work() const { return Paths().Directory(toy::StudioPaths::Characters); }
};

struct CharacterEntry
{
    std::filesystem::path file;
    std::string label;
};

// 作業ディレクトリ直下の Game/ から、Assets/Studio を持つゲームを名前順に返す。
std::vector<std::filesystem::path> FindGames();
std::vector<CharacterEntry> ListCharacters(const std::filesystem::path& directory);
std::string ModelPath(const std::filesystem::path& assets, const std::filesystem::path& file);
std::string Utf8(const std::filesystem::path& path);

// 大文字小文字を区別せず、"Armature|" のような接頭辞は省いて指定できる。無ければ -1。
int FindClip(const std::vector<std::string>& clips, const std::string& name);
}
