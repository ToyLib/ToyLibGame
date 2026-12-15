#pragma once

#include "Physics/Knockback.h"
#include "BehaviorData.h"
#include "PlayerControlDesc.h"

#include <array>
#include <map>
#include <string>
#include <filesystem>

namespace toy::kit::character {

// offset は元モデルの単位で、キャラクターの scale に追従する。scale の倍率は掛からない。
struct Collider
{
    std::array<float, 3> offset = {0, 0, 0};
    std::array<float, 3> scale = {1, 1, 1};
};

// 表示設定。パスはアセットルートからの相対指定だけを受け付ける。
struct Appearance
{
    std::string font;
    std::string candidateTexture;
    std::string lockedTexture;
    std::string rootBone;
    float nameHeight = 4;
    bool useSceneNameBoard = true;
    float nameMaxDistance = 0.0f; // 0: 常時表示
    float nameFadeDistance = 0.0f; // 最大距離の手前でフェードする幅
    bool toon = false;
    float contour = 1;
    int fontSize = 40;
    std::array<float, 3> nameColor = {1, 0, 0};
    bool showHpOnNameBoard = true;
};

enum class CharacterRole { None, Player, NPC, Enemy, Companion };
inline constexpr const char* RoleNames[] = {"None", "Player", "NPC", "Enemy", "Companion"};

struct CompanionDesc
{
    float followDistance = 4.f;
    float stopDistance = 2.f;
    float maxLeaderDistance = 20.f;
    float returnDistance = 4.f;

    bool IsValid() const
    {
        return stopDistance >= 0 && stopDistance < followDistance && followDistance < maxLeaderDistance
            && returnDistance >= followDistance && returnDistance < maxLeaderDistance && maxLeaderDistance <= 100.f;
    }
};

struct CharacterData
{
    std::string model;
    std::string footstepSound;
    float footstepVolume = 1.0f;
    bool enableGroundPose = false;
    std::string id;
    std::string name;
    // 戦闘の数値（HP、攻撃力、攻撃判定、戦闘の性格）を持つか。敵か NPC かの扱いは生成するコードが決める。
    bool hasCombat = true;
    float scale = 1;
    float yaw = 180;
    Collider body;
    Collider attack{{0, 0, 0.6f}, {0.6f, 1, 0.6f}};
    float fov = 60;
    float sight = 15;
    float nearDistance = 4;
    bool requireLOS = false;
    int hp = 30;
    bool despawnOnDeath = true;
    toy::Knockback knockback;
    int damage = 10;
    BehaviorData behavior;
    CharacterMotions motions;
    Appearance appearance;
    CharacterRole role = CharacterRole::None;
    PlayerControlDesc player;
    CompanionDesc companion;

    bool UsesMotion(const MotionBinding& binding) const
    {
        return binding.AppliesTo(hasCombat) || (role == CharacterRole::NPC &&
            (binding.member == &CharacterMotions::wander || binding.member == &CharacterMotions::chase));
    }
};

// モデルの相対パスごとの初期値。version 3 以前のJSONに無い設定を補うために使う。
using CharacterPresets = std::map<std::string, CharacterData>;

// キャラクターJSONの読み書き。version 4 以降は1ファイルで完結するので presets は不要。
// 失敗した場合は例外を投げる。
CharacterData ParseCharacter(const std::string& json, const CharacterPresets& presets = {});
CharacterData ReadCharacter(const std::filesystem::path& file, const CharacterPresets& presets = {});
void SaveCharacter(const std::filesystem::path& directory, const CharacterData& character, bool overwrite);

bool ValidMotions(const CharacterData& character, std::size_t clipCount);
bool ValidId(const std::string& id);
std::string CharacterJson(const CharacterData& character);

} // namespace toy::kit::character
