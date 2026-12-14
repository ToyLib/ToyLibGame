#pragma once

#include "KitCharacter/CharacterFile.h"

#include <vector>

namespace character_designer {
using toy::kit::character::Character;
using toy::kit::character::Collider;
using toy::kit::character::ValidId;

// ゲームの識別と保存先はディレクトリから決める。
struct Project
{
    std::string name;
    std::string assets;
    std::filesystem::path directory;
};

struct CharacterEntry
{
    std::filesystem::path file;
    std::string label;
};

std::vector<CharacterEntry> ListCharacters(const std::filesystem::path& directory);
std::string ModelPath(const std::filesystem::path& assets, const std::filesystem::path& file);
std::string Utf8(const std::filesystem::path& path);

bool IsGameDirectory(const std::filesystem::path& game);
std::filesystem::path LastGameDirectory();
bool RememberGameDirectory(const std::filesystem::path& game);
void OpenProject(const std::filesystem::path& game);
const Project& CurrentProject();

// 大文字小文字を区別せず、"Armature|" のような接頭辞は省いて指定できる。無ければ -1。
int FindClip(const std::vector<std::string>& clips, const std::string& name);
}
