#pragma once

#include "CharacterBehavior.h"

#include <array>
#include <string>
#include <vector>
#include <filesystem>

namespace onitaiji {

struct Collider
{
    std::array<float, 3> offset = {0, 0, 0};
    std::array<float, 3> scale = {1, 1, 1};
};

struct Character
{
    std::string model;
    std::string id;
    std::string name;
    bool npc = false;
    float scale = 1;
    float yaw = 180;
    Collider body;
    Collider attack{{0, 0, 1}, {0.6f, 1, 0.6f}};
    float fov = 60;
    float sight = 15;
    int hp = 30;
    int damage = 10;
    CharacterBehavior behavior;
    CharacterMotions motions;

    bool CanAttack() const { return !npc && behavior.trigger != CombatTrigger::None; }
};

Character DefaultCharacter(const std::string& model);
bool ValidMotions(const Character& character, std::size_t clipCount);
bool ValidId(const std::string& id);
std::filesystem::path CharacterDirectory();
std::vector<std::filesystem::path> CharacterFiles(const std::filesystem::path& directory);


// ファイルには生成対象だけを記録し、カメラやガイド表示は含めない。
std::string CharacterJson(const Character& character);
void SaveCharacter(const std::filesystem::path& directory, const Character& character, bool overwrite);
Character ReadCharacter(const std::filesystem::path& file);

} // namespace onitaiji
