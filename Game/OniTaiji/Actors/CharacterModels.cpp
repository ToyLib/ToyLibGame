#include "CharacterModels.h"

namespace onitaiji {
using namespace toy::kit::character;

// 敵に共通の表示設定
Character DefaultEnemy(const std::string& model)
{
    Character c;
    c.model = model;
    c.id = std::filesystem::path(model).stem().string();
    c.name = c.id;
    c.appearance.font = "Font/rounded-mplus-1c-bold.ttf";
    c.appearance.candidateTexture = "UI/candidate.png";
    c.appearance.lockedTexture = "UI/lockon.png";
    return c;
}

Character DefaultBunny()
{
    auto c = DefaultEnemy("Monsters/Big/Bunny.gltf");
    c.appearance.toon = true;
    c.appearance.contour = 1.001f;
    return c;
}

Character DefaultDino()
{
    auto c = DefaultEnemy("Monsters/Big/Dino.gltf");
    c.appearance.nameHeight = 4.2f;
    return c;
}

Character DefaultOrc()
{
    auto c = DefaultEnemy("Monsters/Big/Orc.gltf");
    c.appearance.nameHeight = 4.2f;
    return c;
}

// NPCはこの1体だけなので、初期値をまとめて持つ。
Character DefaultNoriko()
{
    Character c;
    c.model = "Field/noriko.glb";
    c.id = "Noriko";
    c.name = "海苔子";
    c.npc = true;
    c.appearance.font = "Font/rounded-mplus-1c-bold.ttf";
    c.appearance.rootBone = "Hip";
    c.appearance.nameHeight = 3;
    c.scale = 3;
    c.body.scale = {0.7f, 1, 0.7f};
    c.sight = 10;
    c.behavior.routine = Routine::Flee;
    c.behavior.trigger = CombatTrigger::None;
    c.behavior.flee = {};
    c.behavior.flee.fleeDurationMax = 2.5f;
    c.motions.idle = 0;
    c.motions.flee = 1;
    return c;
}
} // namespace onitaiji
