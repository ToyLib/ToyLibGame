#include "SnowEnemies.h"
#include "KitCharacter/CharacterFactory.h"

namespace onitaiji {

std::unique_ptr<toy::kit::character::Skirmisher> MakeDino(
    toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)
{
    const auto loaded = toy::kit::character::LoadCharacter(*app, "Characters/Dino.json");
    if (!loaded) return nullptr;
    const auto& c = *loaded;

    /* 手動設定の場合は、上の3行を次のコードに置き換える。
    toy::kit::character::Character c;
    c.model = "Monsters/Big/Dino.gltf";
    c.id = "Dino";
    c.appearance.font = "Font/rounded-mplus-1c-bold.ttf";
    c.appearance.candidateTexture = "UI/candidate.png";
    c.appearance.lockedTexture = "UI/lockon.png";
    c.appearance.nameHeight = 4.2f;
    c.name = "ディノ";
    c.hp = 30;
    c.damage = 10;
    c.fov = 90;
    c.sight = 20;
    c.behavior.disengage = 40;

    // 素早く踏み込み、攻撃後はすぐ離れることが多い。
    auto& style = c.behavior.personality;
    style.moveSpeed = 9;
    style.retreatChance = .75f;
    style.retreatSec = 1;
    c.behavior.standard = {toy::kit::character::Routine::Idle, toy::kit::character::CombatTrigger::OnSight};
    */

    return CreateEnemy(c, app, pos, target);
}

std::unique_ptr<toy::kit::character::Skirmisher> MakeOrc(
    toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)
{
    const auto loaded = toy::kit::character::LoadCharacter(*app, "Characters/Orc.json");
    if (!loaded) return nullptr;
    const auto& c = *loaded;

    /* 手動設定の場合は、上の3行を次のコードに置き換える。
    toy::kit::character::Character c;
    c.model = "Monsters/Big/Orc.gltf";
    c.id = "Orc";
    c.appearance.font = "Font/rounded-mplus-1c-bold.ttf";
    c.appearance.candidateTexture = "UI/candidate.png";
    c.appearance.lockedTexture = "UI/lockon.png";
    c.appearance.nameHeight = 4.2f;
    c.name = "オーク";
    c.hp = 50;
    c.damage = 15;
    c.fov = 90;
    c.sight = 15;
    c.behavior.disengage = 30;

    // 遅いが退きにくく、踏みとどまって戦う。
    auto& style = c.behavior.personality;
    style.moveSpeed = 5;
    style.attackCooldownSec = 1.6f;
    style.retreatChance = .15f;
    style.lowHpRetreatChance = .3f;
    style.strafeSpeed = 2;
    c.behavior.standard = {toy::kit::character::Routine::Idle, toy::kit::character::CombatTrigger::OnSight};
    */

    return CreateEnemy(c, app, pos, target);
}

} // namespace onitaiji
