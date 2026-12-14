#pragma once

#include "KitCharacter/CharacterFile.h"

#include <vector>

namespace character_designer {
using toy::kit::character::Character;
using toy::kit::character::Collider;
using toy::kit::character::ValidId;

struct Project
{
    std::filesystem::path game;
    std::filesystem::path work;
    std::filesystem::path Assets() const { return game / "Assets"; }
    bool HasGame() const;
    bool Ready() const;
};

struct CharacterEntry
{
    std::filesystem::path file;
    std::string label;
};

std::vector<CharacterEntry> ListCharacters(const std::filesystem::path& directory);
std::string ModelPath(const std::filesystem::path& assets, const std::filesystem::path& file);
std::string Utf8(const std::filesystem::path& path);

Project LastProject();
bool RememberProject(const Project& project);

// 大文字小文字を区別せず、"Armature|" のような接頭辞は省いて指定できる。無ければ -1。
int FindClip(const std::vector<std::string>& clips, const std::string& name);
}
