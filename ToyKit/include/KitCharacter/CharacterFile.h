#pragma once

#include "CharacterBehavior.h"
#include "KitPrefab/HumanoidDesc.h"

#include <array>
#include <map>
#include <string>
#include <filesystem>

namespace toy::kit::character {

struct Collider
{
    std::array<float, 3> offset = {0, 0, 0};
    std::array<float, 3> scale = {1, 1, 1};
};

// 共有するゲーム側の表示設定。ユーザーのJSONから任意のアセットを指定させない。
struct Appearance
{
    std::string font;
    std::string candidateTexture;
    std::string lockedTexture;
    std::string rootBone;
    float nameHeight = 4;
    bool toon = false;
    float contour = 1;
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
    Appearance appearance;

    bool CanAttack() const { return !npc && behavior.trigger != CombatTrigger::None; }
};

// 1プロジェクトで利用できるモデルと初期値を、ゲームとStudioの双方に渡す。
// models のキーはアセットルートからの相対パス。読み込み時もこの一覧で照合する。
struct CharacterProject
{
    std::string name;
    std::string cppNamespace;
    std::string assets;
    std::string initialModel;
    std::string panelFont;
    std::map<std::string, Character> models;
    // 組み込みIDを異なる種類の個体で上書きしない。true は NPC、false は敵。
    std::map<std::string, bool> reservedNpcIds;
    HumanoidDesc target;
    int targetIdle = 0;

    const Character& Defaults(const std::string& model) const;
    Character Read(const std::filesystem::path& file) const;
    void Save(const std::filesystem::path& directory, const Character& character, bool overwrite) const;
};

bool ValidMotions(const Character& character, std::size_t clipCount);
bool ValidId(const std::string& id);
std::string CharacterJson(const Character& character);

} // namespace toy::kit::character
