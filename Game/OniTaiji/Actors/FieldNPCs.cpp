#include "FieldNPCs.h"
#include "CharacterProject.h"
#include "KitCharacter/CharacterFactory.h"

namespace onitaiji {

std::unique_ptr<NPC> MakeNoriko(toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)
{
    return CreateNPC(Characters().Defaults("Field/noriko.glb"), app, pos, target);
}

} // namespace onitaiji
