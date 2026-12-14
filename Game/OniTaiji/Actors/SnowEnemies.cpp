#include "SnowEnemies.h"
#include "CharacterModels.h"
#include "KitCharacter/CharacterFactory.h"

namespace onitaiji {

std::unique_ptr<Skirmisher> MakeDino(toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)
{
    const auto c = toy::kit::character::LoadCharacter(*app, "Characters/Dino.json").value_or(DefaultDino());

    /* 手動設定の場合は、上の読み込み行を次のコードに置き換える。
    auto c = DefaultDino();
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
    */

    // 立ち止まって見張り、見つけると追いかける。
    return CreateEnemy(c, {Routine::Idle, CombatTrigger::OnSight}, app, pos, target);
}

std::unique_ptr<Skirmisher> MakeOrc(toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)
{
    const auto c = toy::kit::character::LoadCharacter(*app, "Characters/Orc.json").value_or(DefaultOrc());

    /* 手動設定の場合は、上の読み込み行を次のコードに置き換える。
    auto c = DefaultOrc();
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
    */

    // 立ち止まって見張り、見つけると追いかける。
    return CreateEnemy(c, {Routine::Idle, CombatTrigger::OnSight}, app, pos, target);
}

} // namespace onitaiji
