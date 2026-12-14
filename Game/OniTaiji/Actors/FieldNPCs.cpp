#include "FieldNPCs.h"
#include "KitCharacter/CharacterFactory.h"

namespace onitaiji {

std::unique_ptr<toy::kit::character::NPC> MakeNoriko(
    toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)
{
    const auto loaded = toy::kit::character::LoadCharacter(*app, "Characters/Noriko.json");
    if (!loaded) return nullptr;
    const auto& c = *loaded;

    /* 手動設定の場合は、上の3行を次のコードに置き換える。
    toy::kit::character::Character c;
    c.model = "Field/noriko.glb";
    c.id = "Noriko";
    c.name = "海苔子";
    c.hasCombat = false;
    c.appearance.font = "Font/rounded-mplus-1c-bold.ttf";
    c.appearance.rootBone = "Hip";
    c.appearance.nameHeight = 3;
    c.scale = 3;
    c.body.scale = {0.7f, 1, 0.7f};
    c.sight = 10;
    c.behavior.flee = {};
    c.behavior.flee.fleeDurationMax = 2.5f;
    c.motions.idle = 0;
    c.motions.flee = 1;
    c.behavior.flee.loseDistance = 22;
    c.behavior.standard.routine = toy::kit::character::Routine::Flee;
    */

    return CreateNPC(c, app, pos, target);
}

} // namespace onitaiji
