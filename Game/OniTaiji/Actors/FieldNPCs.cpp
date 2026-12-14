#include "FieldNPCs.h"
#include "CharacterModels.h"
#include "KitCharacter/CharacterFactory.h"

namespace onitaiji {

std::unique_ptr<NPC> MakeNoriko(toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)
{
    const auto c = toy::kit::character::LoadCharacter(*app, "Characters/Noriko.json").value_or(DefaultNoriko());

    /* 手動設定の場合は、上の読み込み行を次のコードに置き換える。
    auto c = DefaultNoriko();
    c.behavior.flee.loseDistance = 22;
    */

    return CreateNPC(c, toy::kit::character::Routine::Flee, app, pos, target);
}

} // namespace onitaiji
