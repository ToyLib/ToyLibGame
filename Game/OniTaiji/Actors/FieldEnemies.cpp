#include "FieldEnemies.h"
#include "KitCharacter/CharacterFactory.h"

namespace onitaiji {

std::unique_ptr<toy::kit::character::Skirmisher> MakeNinja(
    toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)
{
    const auto loaded = toy::kit::character::LoadCharacter(*app, "Characters/Ninja.json");
    if (!loaded) return nullptr;
    const auto& c = *loaded;

    /* 手動設定の場合は、上の3行を次のコードに置き換える。
    toy::kit::character::Character c;
    c.model = "Monsters/Big/Ninja.gltf";
    c.id = "Ninja";
    c.appearance.font = "Font/rounded-mplus-1c-bold.ttf";
    c.appearance.candidateTexture = "UI/candidate.png";
    c.appearance.lockedTexture = "UI/lockon.png";
    c.name = "忍者";
    c.body.offset = {0, 0, .83f};
    c.body.scale = {.44f, 1, .39f};
    c.behavior.standard = {toy::kit::character::Routine::Wander, toy::kit::character::CombatTrigger::OnSight};
    */

    return CreateEnemy(c, app, pos, target);
}

std::unique_ptr<toy::kit::character::Skirmisher> MakeBunny(
    toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)
{
    const auto loaded = toy::kit::character::LoadCharacter(*app, "Characters/Bunny.json");
    if (!loaded) return nullptr;
    const auto& c = *loaded;

    /* 手動設定の場合は、上の3行を次のコードに置き換える。
    toy::kit::character::Character c;
    c.model = "Monsters/Big/Bunny.gltf";
    c.id = "Bunny";
    c.appearance.font = "Font/rounded-mplus-1c-bold.ttf";
    c.appearance.candidateTexture = "UI/candidate.png";
    c.appearance.lockedTexture = "UI/lockon.png";
    c.appearance.toon = true;
    c.appearance.contour = 1.001f;
    c.name = "ウサギ団";
    c.behavior.wander = 3;
    c.behavior.disengage = 30;
    c.behavior.standard = {toy::kit::character::Routine::Flee, toy::kit::character::CombatTrigger::OnDamage};
    */

    return CreateEnemy(c, app, pos, target);
}

} // namespace onitaiji
