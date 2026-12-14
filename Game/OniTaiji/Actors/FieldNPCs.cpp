#include "FieldNPCs.h"
#include "CharacterModels.h"
#include "KitCharacter/CharacterFactory.h"

namespace onitaiji {

std::unique_ptr<NPC> MakeNoriko(toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)
{
    const auto c = toy::kit::character::LoadCharacter(*app, "Characters/Noriko.json").value_or(DefaultNoriko());
    return CreateNPC(c, toy::kit::character::Routine::Flee, app, pos, target);
}

} // namespace onitaiji
